/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_WORLDPVPODDS_H
#define PLAYERBOTS_WORLDPVPODDS_H

#include <algorithm>
#include <cmath>
#include <list>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "CellImpl.h"
#include "Creature.h"
#include "GameTime.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "Log.h"
#include "Map.h"
#include "Pet.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "Random.h"
#include "RandomPlayerbotMgr.h"
#include "SafeHub.h"

// Local change (owner request 2026-11-09): open-world PvP odds for random bots against enemy-faction players.
//
// Engage: before a random bot STARTS a fight with an enemy player (EnemyPlayerValue step 2, GrindTargetValue), it
// weighs the enemies within Radius yd of the target (players by level / max health / health / control, pets at
// PetWeight) against its own side within Radius yd of itself (itself included) and rolls once per target per
// RollCacheSec: even odds or better -> EngageChanceEven, outnumbered by 1 / 2 / 3+ -> EngageChanceDown1/2/3.
// A player already hitting the bot or its group is always fought (or fled from, see below).
//
// Flee: a random bot in PvP combat with FleeCount+ enemy players within FleeRadius yd hitting it or its group
// (FleeCountLowHealth+ below FleeLowHealthPct health) rolls FleeChance once per FleeRerollSec; on success it drops
// its target, uses its class escape (WorldPvpEscapeAction), and runs (WorldPvpFleeAction) towards a friendly guard
// or away from the enemies, until it is FleeSafeDistance yd away and out of combat, or FleeMaxSec pass, or it is
// cornered (then it fights).
//
// Neither applies to bots grouped with a real player or led by one, war-band members (PlayerbotAI::forceActiveHook,
// mod-bot-tactics), duels, battlegrounds, arenas and instances: those keep their own logic.
//
// Threading: everything runs on the bot's map thread; the two caches are shared between map threads under a mutex.
// FleeState entries are only read / written by their own bot (node-based map: references survive rehashing; an
// entry is never erased).
namespace ai::pvp::worldodds
{
struct Config
{
    bool oddsEnable = true;
    float radius = 30.0f;
    uint32 chanceEven = 100;
    uint32 chanceDown1 = 35;
    uint32 chanceDown2 = 10;
    uint32 chanceDown3 = 2;
    uint32 rollCacheMs = 60000;
    float petWeight = 0.5f;

    bool fleeEnable = true;
    uint32 fleeChance = 70;
    float fleeRadius = 20.0f;
    uint32 fleeCount = 3;
    uint32 fleeCountLowHealth = 2;
    float fleeLowHealthPct = 50.0f;
    float fleeSafeDistance = 50.0f;
    uint32 fleeMaxMs = 25000;
    uint32 fleeRerollMs = 15000;
    bool fleeUseEscapes = true;
    bool fleeMount = true;

    bool debug = false;
};

inline Config& Cfg()
{
    static Config config;
    return config;
}

static constexpr float FLEE_SCAN_RANGE = 60.0f;       // enemy players the flee logic looks at
static constexpr float FLEE_GUARD_RANGE = 150.0f;     // friendly guard to run to
static constexpr float FLEE_STEP = 14.0f;             // one validated retreat step
static constexpr uint32 FLEE_EVAL_MS = 400;           // flee trigger re-evaluation
static constexpr uint8 FLEE_CORNERED_FAILS = 3;       // failed retreat steps in a row -> fight
static constexpr float FLEE_MOUNT_CLEARANCE = 20.0f;  // no enemy this close when mounting
static constexpr float FLEE_CLOSE_RANGE = 8.0f;       // point-blank escapes (Frost Nova, Psychic Scream, ...)

inline uint64 NowMs() { return uint64(GameTime::GetGameTimeMS().count()); }

// The bot is a free random bot in the open world: the odds / flee logic applies to it.
inline bool AppliesTo(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || !bot->IsInWorld() || !bot->IsAlive())
        return false;
    if (bot->InBattleground() || bot->InArena() || !bot->GetMap() || bot->GetMap()->Instanceable() || bot->duel)
        return false;
    if (!sRandomPlayerbotMgr.IsRandomBot(bot) || botAI->HasGameClientMaster())
        return false;
    if (PlayerbotAI::forceActiveHook && PlayerbotAI::forceActiveHook(bot))  // war-band member
        return false;
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member != bot && !GET_PLAYERBOT_AI(member))  // a real player's companion
                    return false;
    return true;
}

// How much `player` counts in a fight, relative to `bot` (1 = a peer at full health).
inline float PlayerWeight(Player* bot, Player* player)
{
    int32 const levelDiff = int32(player->GetLevel()) - int32(bot->GetLevel());
    float weight = std::clamp(1.0f + 0.12f * levelDiff, 0.3f, 2.0f);
    if (bot->GetMaxHealth() && levelDiff > -3 && levelDiff < 3)  // gear, at about the same level
        weight *= std::clamp(std::sqrt(float(player->GetMaxHealth()) / float(bot->GetMaxHealth())), 0.85f, 1.25f);
    float const health = player->GetHealthPct();
    weight *= health < 35.0f ? 0.5f : 0.6f + 0.4f * health / 100.0f;
    if (player->HasUnitState(UNIT_STATE_CONTROLLED))
        weight *= 0.5f;
    return weight;
}

// Weighted count of `bot`'s enemies (players of the other team and their pets) or friends within `radius` of
// `center`. Map thread of `bot` (= of `center`).
inline float SideWeight(Player* bot, WorldObject* center, float radius, bool enemies, uint32* count = nullptr)
{
    std::list<Player*> players;
    Acore::AnyPlayerInObjectRangeCheck check(center, radius, true, true);
    Acore::PlayerListSearcher<Acore::AnyPlayerInObjectRangeCheck> searcher(center, players, check);
    Cell::VisitObjects(center, searcher, radius);

    float total = 0.0f;
    for (Player* player : players)
    {
        if ((player->GetTeamId() != bot->GetTeamId()) != enemies)
            continue;
        if (count && player->IsAlive())
            ++*count;
        total += PlayerWeight(bot, player);
        if (Pet* pet = player->GetPet())
            if (pet->IsAlive() && pet->IsInMap(center) && center->IsWithinDist(pet, radius))
                total += Cfg().petWeight;
    }
    return total;
}

namespace detail
{
struct Decision
{
    uint64 expiresMs;
    bool engage;
};

inline std::mutex& DecisionLock()
{
    static std::mutex lock;
    return lock;
}

inline std::unordered_map<uint64, Decision>& Decisions()
{
    static std::unordered_map<uint64, Decision> decisions;
    return decisions;
}

inline uint64 PairKey(Player* bot, Unit* target)
{
    return bot->GetGUID().GetRawValue() * 0x9E3779B97F4A7C15ULL ^ target->GetGUID().GetRawValue();
}

inline void Store(uint64 key, uint64 now, uint32 forMs, bool engage)
{
    std::lock_guard<std::mutex> guard(DecisionLock());
    auto& decisions = Decisions();
    if (decisions.size() > 8192)
        for (auto it = decisions.begin(); it != decisions.end();)
            it = it->second.expiresMs <= now ? decisions.erase(it) : std::next(it);
    decisions[key] = {now + forMs, engage};
}
}  // namespace detail

// From now on (for `forMs`), `bot` leaves `target` alone unless he attacks it or its group.
inline void ForceIgnore(Player* bot, Unit* target, uint32 forMs)
{
    if (bot && target)
        detail::Store(detail::PairKey(bot, target), NowMs(), forMs, false);
}

// May `bot` start a fight with the enemy player `target`? Rolled once per pair per RollCacheSec. Map thread.
inline bool ShouldEngage(PlayerbotAI* botAI, Player* bot, Unit* target)
{
    Config const& config = Cfg();
    Player* player = target ? target->ToPlayer() : nullptr;
    if (!config.oddsEnable || !player || !AppliesTo(botAI, bot))
        return true;
    if (bot->GetVictim() == player || safehub::IsAttackingBotOrGroup(player, bot))
        return true;  // already fighting / self-defence: fight or flee, not ignore

    uint64 const key = detail::PairKey(bot, player);
    uint64 const now = NowMs();
    {
        std::lock_guard<std::mutex> guard(detail::DecisionLock());
        auto it = detail::Decisions().find(key);
        if (it != detail::Decisions().end() && it->second.expiresMs > now)
            return it->second.engage;
    }

    uint32 enemyCount = 0, allyCount = 0;
    float const enemies = SideWeight(bot, player, config.radius, true, &enemyCount);
    float const allies = SideWeight(bot, bot, config.radius, false, &allyCount);
    float const deficit = enemies - allies;
    uint32 chance = deficit < 0.5f   ? config.chanceEven
                    : deficit < 1.5f ? config.chanceDown1
                    : deficit < 2.5f ? config.chanceDown2
                                     : config.chanceDown3;
    // (2026-11-16) No fight it would run from at once: the weights make a bot 5 levels over a group of 5 count them
    // as 2 (Down1, 35%), but the flee rule counts heads - FleeCount+ of them on it -> it ran (live: a level 79 mage
    // jumped a level 74 player and his 4 companions, then fled with its escapes).
    if (config.fleeEnable && config.fleeCount && enemyCount >= config.fleeCount && enemyCount > allyCount)
        chance = std::min(chance, config.chanceDown3);
    bool const engage = chance >= 100 || urand(1, 100) <= chance;
    detail::Store(key, now, config.rollCacheMs, engage);

    if (config.debug)
        LOG_INFO("playerbots", "WorldPvpOdds: {} (lvl {}) vs {} (lvl {}): enemies {:.2f} allies {:.2f} -> {}% {}",
                 bot->GetName(), bot->GetLevel(), player->GetName(), player->GetLevel(), enemies, allies, chance,
                 engage ? "ENGAGE" : "ignore");
    return engage;
}

struct FleeState
{
    bool active = false;
    bool targetDropped = false;
    uint8 fails = 0;
    uint64 sinceMs = 0;
    uint64 nextEvalMs = 0;
    uint64 nextRollMs = 0;
    uint64 nextStepMs = 0;
    uint64 nextEscapeMs = 0;
    float startX = 0.0f;
    float startY = 0.0f;
    uint32 threats = 0;            // enemy players within FleeRadius hitting the bot or its group (last evaluation)
    uint32 closeEnemies = 0;       // enemy players within FLEE_CLOSE_RANGE (fear / nova escapes)
    float nearestDistance = 0.0f;  // nearest enemy player within FLEE_SCAN_RANGE (FLEE_SCAN_RANGE + 1 when none)
    ObjectGuid nearest;
    ObjectGuid guard;  // friendly guard to run to (empty: just away)
};

inline FleeState& StateOf(Player* bot)
{
    static std::mutex lock;
    static std::unordered_map<uint64, FleeState> states;
    std::lock_guard<std::mutex> guard(lock);
    return states[bot->GetGUID().GetRawValue()];
}

namespace detail
{
// The nearest friendly guard within range (CreatureLastSearcher keeps the last accepted = the nearest).
class NearestFriendlyGuardCheck
{
public:
    NearestFriendlyGuardCheck(Player* bot, float range) : _bot(bot), _range(range) {}

    bool operator()(Creature* creature)
    {
        if (!creature->IsAlive() || !creature->IsGuard() || !creature->IsFriendlyTo(_bot) ||
            !_bot->IsWithinDist(creature, _range))
            return false;
        _range = _bot->GetDistance(creature);
        return true;
    }

private:
    Player* _bot;
    float _range;
};

inline Creature* FindFriendlyGuard(Player* bot)
{
    Creature* found = nullptr;
    NearestFriendlyGuardCheck check(bot, FLEE_GUARD_RANGE);
    Acore::CreatureLastSearcher<NearestFriendlyGuardCheck> searcher(bot, found, check);
    Cell::VisitObjects(bot, searcher, FLEE_GUARD_RANGE);
    return found;
}

inline void EndFlee(Player* bot, FleeState& state, char const* why, uint64 now, uint32 holdMs)
{
    state.active = false;
    state.nextRollMs = now + holdMs;
    if (Cfg().debug)
        LOG_INFO("playerbots", "WorldPvpOdds: {} stops fleeing ({}) after {} ms", bot->GetName(), why,
                 now - state.sinceMs);
}
}  // namespace detail

// Flee decision, re-evaluated at most every FLEE_EVAL_MS (the trigger reads the cached state otherwise).
// Map thread of `bot`.
inline bool UpdateFlee(PlayerbotAI* botAI, Player* bot)
{
    FleeState& state = StateOf(bot);
    uint64 const now = NowMs();
    if (now < state.nextEvalMs)
        return state.active;
    state.nextEvalMs = now + FLEE_EVAL_MS;

    Config const& config = Cfg();
    if (!config.fleeEnable || !AppliesTo(botAI, bot))
    {
        state.active = false;
        return false;
    }

    // One scan: enemy players around the bot.
    std::list<Player*> players;
    Acore::AnyPlayerInObjectRangeCheck check(bot, FLEE_SCAN_RANGE, true, true);
    Acore::PlayerListSearcher<Acore::AnyPlayerInObjectRangeCheck> searcher(bot, players, check);
    Cell::VisitObjects(bot, searcher, FLEE_SCAN_RANGE);

    std::vector<Player*> enemies;
    state.threats = 0;
    state.closeEnemies = 0;
    state.nearest.Clear();
    state.nearestDistance = FLEE_SCAN_RANGE + 1.0f;
    for (Player* player : players)
    {
        if (player->GetTeamId() == bot->GetTeamId())
            continue;
        enemies.push_back(player);
        float const distance = bot->GetDistance(player);
        if (distance < state.nearestDistance)
        {
            state.nearestDistance = distance;
            state.nearest = player->GetGUID();
        }
        if (distance <= FLEE_CLOSE_RANGE)
            ++state.closeEnemies;
        if (distance <= config.fleeRadius && safehub::IsAttackingBotOrGroup(player, bot))
            ++state.threats;
    }

    if (state.active)
    {
        float const run = bot->GetExactDist2d(state.startX, state.startY);
        bool const clear = state.nearestDistance > FLEE_SCAN_RANGE ||
                           (!bot->IsInCombat() &&
                            (run >= config.fleeSafeDistance || state.nearestDistance >= config.fleeSafeDistance));
        if (clear)
        {
            // Got away: leave this group alone for a while (the "pvp" strategy must not send it straight back).
            for (Player* enemy : enemies)
                ForceIgnore(bot, enemy, config.rollCacheMs);
            detail::EndFlee(bot, state, "safe", now, config.fleeRerollMs);
        }
        else if (state.fails >= FLEE_CORNERED_FAILS)
            detail::EndFlee(bot, state, "cornered, fights", now, 2 * config.fleeRerollMs);
        else if (now - state.sinceMs > config.fleeMaxMs)
            detail::EndFlee(bot, state, "timeout, fights", now, 2 * config.fleeRerollMs);
        return state.active;
    }

    if (!ai::pvp::IsInPvpCombat(bot) || now < state.nextRollMs)
        return false;

    uint32 const need = bot->GetHealthPct() < config.fleeLowHealthPct ? config.fleeCountLowHealth : config.fleeCount;
    if (!need || state.threats < need)
        return false;

    state.nextRollMs = now + config.fleeRerollMs;
    bool const flee = urand(1, 100) <= config.fleeChance;
    if (config.debug)
        LOG_INFO("playerbots", "WorldPvpOdds: {} outnumbered ({} on it, {:.0f}% hp): {}", bot->GetName(), state.threats,
                 bot->GetHealthPct(), flee ? "FLEES" : "stands");
    if (!flee)
        return false;

    state.active = true;
    state.targetDropped = false;
    state.fails = 0;
    state.sinceMs = now;
    state.nextStepMs = 0;
    state.nextEscapeMs = 0;
    state.startX = bot->GetPositionX();
    state.startY = bot->GetPositionY();
    Creature* guard = detail::FindFriendlyGuard(bot);
    state.guard = guard ? guard->GetGUID() : ObjectGuid::Empty;
    return true;
}
}  // namespace ai::pvp::worldodds

#endif

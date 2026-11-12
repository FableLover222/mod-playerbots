/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "EnemyPlayerValue.h"

#include <tuple>

#include "CombatManager.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "PvpValues.h"
#include "SafeHub.h"
#include "ServerFacade.h"
#include "Vehicle.h"
#include "WorldPvpOdds.h"

bool NearestEnemyPlayersValue::AcceptUnit(Unit* unit)
{
    // Apply parent's filtering first (includes level difference checks)
    if (!PossibleTargetsValue::AcceptUnit(unit))
        return false;

    bool inCannon = botAI->IsInVehicle(false, true);
    Player* enemy = dynamic_cast<Player*>(unit);
    // FFA PvP (both FFA-flagged, e.g. Gurubashi arena or a bench world fight): the core makes them hostile whatever
    // their faction, so a same-faction FFA player is an enemy too (v101: same-faction FFA rounds idled 150 s).
    bool const ffa = enemy && enemy->IsFFAPvP() && bot->IsFFAPvP();
    if (enemy && (ffa || (botAI->IsOpposing(enemy) && enemy->IsPvP())) &&
        !sPlayerbotAIConfig.IsPvpProhibited(enemy->GetZoneId(), enemy->GetAreaId()) &&
        !enemy->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NON_ATTACKABLE_2) &&
        ((inCannon || !enemy->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NOT_SELECTABLE))) &&
        /*!enemy->HasStealthAura() && !enemy->HasInvisibilityAura()*/ (bot->InBattleground() ? bot->CanSeeOrDetect(enemy) : enemy->CanSeeOrDetect(bot)) &&
        !(enemy->HasSpiritOfRedemptionAura()))
    {
        // If with master, only attack if master is PvP flagged
        Player* master = botAI->GetMaster();
        if (master && !master->IsPvP() && !master->IsFFAPvP())
            return false;

        return true;
    }

    return false;
}

Unit* EnemyPlayerValue::Calculate()
{
    // A running duel: the opponent is always the enemy player target, at any range and regardless of the "weaker /
    // targeting us" rules below (coordinator 2026-11-12: duel standoffs at 20+ yd ended as 150 s draws).
    if (bot->duel && bot->duel->State == DUEL_STATE_IN_PROGRESS)
        if (Player* opponent = bot->duel->Opponent)
            if (opponent->IsAlive() && opponent->IsInWorld() && opponent->IsInMap(bot))
                return opponent;

    bool controllingCannon = false;
    bool controllingVehicle = false;
    bool passenger = false;
    if (Vehicle* vehicle = bot->GetVehicle())
    {
        VehicleSeatEntry const* seat = vehicle->GetSeatForPassenger(bot);
        if (!seat || (!seat->CanControl() && !(seat->m_flags & VEHICLE_SEAT_FLAG_CAN_ATTACK)))
            return nullptr;  // a passenger seat that can't attack
        if (!seat->CanControl())
            passenger = true;  // fights from its seat: it can't close in
        else if (botAI->IsInVehicle(false, false, false, false, true))
            controllingCannon = true;
        else
            controllingVehicle = true;
    }

    // PvP (not legacy): an enemy held in our own team's breakable CC or immune to the bot's damage (Divine Shield, Ice
    // Block, Cyclone, Deterrence, Hand of Protection vs physical; Anti-Magic Shell / Cloak of Shadows vs casters) is
    // only the fallback when no other enemy qualifies.
    bool const avoidPoor = !botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot);
    bool const spellDamage = PlayerbotAI::IsCaster(bot);
    Unit* poorFallback = nullptr;
    auto const isPoor = [&](Unit* unit)
    {
        if (!avoidPoor || !ai::pvp::IsPoorPvpTargetFor(bot, unit, spellDamage))
            return false;
        if (!poorFallback)
            poorFallback = unit;
        return true;
    };

    // Local change (owner request 2026-11-08): open-world PvP never picks a player standing in a safe hub (resting,
    // sanctuary, or a guard / flight master / innkeeper / spirit healer nearby; see SafeHub.h) unless he is attacking
    // the bot or its group. Battlegrounds, arenas and duels keep the stock behaviour.
    // Also vetoed (hook, mod-bot-tactics): the player a war-band this bot belonged to has just finished hunting.
    bool const worldPvp = !bot->InBattleground() && !bot->InArena();
    auto const sheltered = [&](Unit* unit)
    {
        Player* player = worldPvp ? unit->ToPlayer() : nullptr;
        if (!player || (bot->duel && bot->duel->Opponent == player))
            return false;
        return (ai::pvp::safehub::IsInSafeHub(player, bot) || ai::pvp::safehub::TargetVetoed(bot, player)) &&
               !ai::pvp::safehub::IsAttackingBotOrGroup(player, bot);
    };

    // 1. Check units we are currently in PvP combat with.
    std::vector<Unit*> targets;
    Unit* pVictim = bot->GetVictim();
    for (auto const& [guid, combatRef] : bot->GetCombatManager().GetPvPCombatRefs())
    {
        Unit* pTarget = combatRef->GetOther(bot);
        if (IsUnavailableCombatTarget(bot, pTarget))
            continue;
        if (pTarget == pVictim || !pTarget->IsPlayer() ||
            !(bot->InBattleground() ? bot->CanSeeOrDetect(pTarget) : pTarget->CanSeeOrDetect(bot)) ||
            !bot->IsWithinDist(pTarget, VISIBILITY_DISTANCE_NORMAL) || sheltered(pTarget))
            continue;

        if ((bot->GetTeamId() == TEAM_HORDE && pTarget->HasAura(23333)) ||
            (bot->GetTeamId() == TEAM_ALLIANCE && pTarget->HasAura(23335)))
            return pTarget;

        targets.push_back(pTarget);
    }

    // Closest first; poor targets only as the fallback.
    // v55 (hunter PvP, not legacy; Jess guide: "too much PvE gear, low resilience, easy kill"): among the players in
    // shooting range, the one with the lowest max health first (2000 HP bands), then the closest.
    if (avoidPoor && bot->getClass() == CLASS_HUNTER)
    {
        auto const key = [&](Unit const* unit)
        {
            float const distance = bot->GetDistance(unit);
            bool const inRange = distance <= 35.0f;
            return std::make_tuple(inRange ? 0 : 1, inRange ? unit->GetMaxHealth() / 2000 : 0u, distance);
        };
        std::sort(targets.begin(), targets.end(),
                  [&](Unit const* pUnit1, Unit const* pUnit2) { return key(pUnit1) < key(pUnit2); });
    }
    else
        std::sort(targets.begin(), targets.end(),
                  [&](Unit const* pUnit1, Unit const* pUnit2)
                  { return bot->GetDistance(pUnit1) < bot->GetDistance(pUnit2); });
    for (Unit* target : targets)
        if (!isPoor(target))
            return target;

    // 2. Find enemy player in range.
    // Local change (owner request 2026-11-07): bots led by a real player never START world PvP on their own;
    // they still fight players already fighting them (step 1), players attacking the party (step 3) and the
    // master's target (assist strategies). Battlegrounds keep the stock behaviour.
    bool const holdFire = !bot->InBattleground() && botAI->HasGameClientMaster();

    GuidVector players = holdFire ? GuidVector() : AI_VALUE(GuidVector, "nearest enemy players");
    float const maxAggroDistance = GetMaxAttackDistance();
    for (auto const& gTarget : players)
    {
        Unit* pUnit = botAI->GetUnit(gTarget);
        if (!pUnit || IsUnavailableCombatTarget(bot, pUnit))
            continue;

        Player* pTarget = dynamic_cast<Player*>(pUnit);
        if (!pTarget)
            continue;

        if (pTarget == pVictim || sheltered(pTarget))
            continue;

        if (bot->GetTeamId() == TEAM_HORDE)
        {
            if (pTarget->HasAura(23333))
                return pTarget;
        }
        else
        {
            if (pTarget->HasAura(23335))
                return pTarget;
        }

        // Aggro weak enemies from further away.
        // If controlling mobile vehicle only agro close enemies (otherwise will never reach objective)
        // v105: a ranged bot's "not weaker" limit is its spell range, not 20 yd. Bench debug run ([EnemyDbg]): MM
        // hunters (21.5k HP) rejected a full-HP warrior (26.5k) at 22 yd as "beyond 20 yd" and only took it as a
        // target when it closed in or hit them - 2.6-4.9 s without a shot in mounted world starts.
        // v110: an enemy player that has us selected counts as a threat at the full aggro range (melee too): two equal
        // DKs 22 yd apart, each selecting the other, both rejected the other as "not weaker, beyond 20 yd", sat mounted
        // and never fought (bench v108 world DK mirror: 2 of 32 rounds timed out at 150 s).
        bool const threatensUs = pTarget->GetTarget() == bot->GetGUID();
        float const notWeakerDistance =
            PlayerbotAI::IsRanged(bot) ? std::max(20.0f, sPlayerbotAIConfig.SpellDistance) : 20.0f;
        uint32 const aggroDistance = passenger                                                        ? 30.0f
                                     : controllingVehicle                                             ? 5.0f
                                     : (controllingCannon || threatensUs || bot->GetHealth() > pTarget->GetHealth()) ? maxAggroDistance
                                                                                                      : notWeakerDistance;
        if (!bot->IsWithinDist(pTarget, aggroDistance))
            continue;

        // Local change (owner request 2026-11-09): a free random bot weighs the odds before starting a fight (rolled
        // once per target per minute; see WorldPvpOdds.h). Last, so its grid searches only run for a real candidate.
        if (bot->IsWithinLOSInMap(pTarget) &&
            (controllingCannon || (fabs(bot->GetPositionZ() - pTarget->GetPositionZ()) < 30.0f)) &&
            !isPoor(pTarget) && ai::pvp::worldodds::ShouldEngage(botAI, bot, pTarget))
            return pTarget;
    }

    // 3. Check party attackers.

    if (Group* pGroup = bot->GetGroup())
    {
        for (GroupReference* itr = pGroup->GetFirstMember(); itr != nullptr; itr = itr->next())
        {
            if (Unit* pMember = itr->GetSource())
            {
                if (pMember == bot)
                    continue;

                if (ServerFacade::instance().GetDistance2d(bot, pMember) > 30.0f)
                    continue;

                if (Unit* pAttacker = pMember->getAttackerForHelper())
                    if (!IsUnavailableCombatTarget(bot, pAttacker) && pAttacker->IsPlayer() &&
                        bot->IsWithinDist(pAttacker, maxAggroDistance * 2.0f) && bot->IsWithinLOSInMap(pAttacker) &&
                        pAttacker != pVictim &&
                        (bot->InBattleground() ? bot->CanSeeOrDetect(pAttacker) : pAttacker->CanSeeOrDetect(bot)) &&
                        !isPoor(pAttacker))
                        return pAttacker;
            }
        }
    }

    return poorFallback;
}

float EnemyPlayerValue::GetMaxAttackDistance()
{
    if (!bot->GetBattleground())
        return 60.0f;

    Battleground* bg = bot->GetBattleground();
    if (!bg)
        return 40.0f;

    BattlegroundTypeId bgType = bg->GetBgTypeID();
    if (bgType == BATTLEGROUND_RB)
        bgType = bg->GetBgTypeID(true);

    if (bgType == BATTLEGROUND_IC)
    {
        if (botAI->IsInVehicle(false, true))
            return 120.0f;
    }

    return 40.0f;
}

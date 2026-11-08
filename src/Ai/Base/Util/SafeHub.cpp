/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SafeHub.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <unordered_map>

#include "CellImpl.h"
#include "Creature.h"
#include "DBCStores.h"
#include "GameTime.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "Map.h"
#include "Player.h"
#include "Pet.h"
#include "Spell.h"
#include "SpellInfo.h"

namespace ai::pvp::safehub
{
namespace
{
std::atomic<bool> g_enable{true};
std::atomic<float> g_radius{70.0f};
std::atomic<uint32> g_cacheMs{6000};
std::atomic<TargetVetoFn> g_veto{nullptr};

struct Entry
{
    uint64 atMs = 0;
    bool safe = false;
};

std::mutex g_lock;
std::unordered_map<uint64, Entry> g_cache;  // raw player guid -> last result

uint64 NowMs() { return uint64(GameTime::GetGameTimeMS().count()); }

bool AreaIsSanctuary(uint32 id)
{
    AreaTableEntry const* a = sAreaTableStore.LookupEntry(id);
    return a && a->IsSanctuary();
}

// A town marker: guard, flight master, innkeeper or spirit healer / guide, any faction, within the radius.
class HubNpcCheck
{
public:
    HubNpcCheck(WorldObject const* center, float radius) : _center(center), _radius(radius) {}

    bool operator()(Creature* c) const
    {
        if (!c->IsInWorld() || c->IsPet() || c->IsSummon())
            return false;
        bool const marker = c->IsGuard() ||
                            c->HasNpcFlag(NPCFlags(UNIT_NPC_FLAG_FLIGHTMASTER | UNIT_NPC_FLAG_INNKEEPER |
                                                   UNIT_NPC_FLAG_SPIRITHEALER | UNIT_NPC_FLAG_SPIRITGUIDE));
        return marker && _center->IsWithinDist(c, _radius);
    }

private:
    WorldObject const* _center;
    float _radius;
};

bool Compute(Player* t)
{
    Map* map = t->GetMap();
    if (!map || map->Instanceable())  // battlegrounds, arenas, dungeons: never a safe hub
        return false;
    if (t->HasPlayerFlag(PLAYER_FLAGS_RESTING) || t->HasRestFlag(REST_FLAG_IN_TAVERN) ||
        t->HasRestFlag(REST_FLAG_IN_CITY) || t->pvpInfo.IsInNoPvPArea || AreaIsSanctuary(t->GetZoneId()) ||
        AreaIsSanctuary(t->GetAreaId()))
        return true;

    Creature* found = nullptr;
    HubNpcCheck check(t, g_radius.load(std::memory_order_relaxed));
    Acore::CreatureSearcher<HubNpcCheck> searcher(t, found, check);
    Cell::VisitObjects(t, searcher, g_radius.load(std::memory_order_relaxed));
    return found != nullptr;
}
}  // namespace

void Configure(bool enable, float radius, uint32 cacheMs)
{
    g_enable = enable;
    g_radius = std::max(5.0f, radius);
    g_cacheMs = std::max<uint32>(500, cacheMs);
    std::lock_guard<std::mutex> lock(g_lock);
    g_cache.clear();
}

bool Enabled() { return g_enable.load(std::memory_order_relaxed); }

float Radius() { return g_radius.load(std::memory_order_relaxed); }

bool IsInSafeHub(Player* target, WorldObject const* observer)
{
    if (!Enabled() || !target || !target->IsInWorld())
        return false;

    uint64 const key = target->GetGUID().GetRawValue();
    uint64 const now = NowMs();
    uint32 const cacheMs = g_cacheMs.load(std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(g_lock);
        auto it = g_cache.find(key);
        if (it != g_cache.end() && now - it->second.atMs < cacheMs)
            return it->second.safe;
    }

    // Thread-safety: only search the grid when the asker shares the target's map (= runs on its thread).
    if (observer && observer->GetMap() != target->GetMap())
        return Peek(target->GetGUID(), 2 * cacheMs);

    bool const safe = Compute(target);

    std::lock_guard<std::mutex> lock(g_lock);
    if (g_cache.size() > 4096)
        for (auto it = g_cache.begin(); it != g_cache.end();)
            it = now - it->second.atMs > 4 * uint64(cacheMs) ? g_cache.erase(it) : std::next(it);
    g_cache[key] = {now, safe};
    return safe;
}

bool Peek(ObjectGuid guid, uint32 maxAgeMs)
{
    if (!Enabled())
        return false;
    uint64 const now = NowMs();
    std::lock_guard<std::mutex> lock(g_lock);
    auto it = g_cache.find(guid.GetRawValue());
    return it != g_cache.end() && now - it->second.atMs <= maxAgeMs && it->second.safe;
}

void SetTargetVeto(TargetVetoFn fn) { g_veto.store(fn); }

bool TargetVetoed(Player* bot, Player* target)
{
    TargetVetoFn fn = g_veto.load(std::memory_order_relaxed);
    return fn && bot && target && fn(bot, target);
}

bool IsAttackingBotOrGroup(Unit* enemy, Player* bot)
{
    if (!enemy || !bot)
        return false;

    Group* group = bot->GetGroup();
    auto const ours = [&](Unit* u)
    {
        if (!u)
            return false;
        Player* p = u->GetCharmerOrOwnerPlayerOrPlayerItself();
        return p && (p == bot || (group && p->GetGroup() == group));
    };

    if (ours(enemy->GetVictim()))
        return true;
    if (Spell* spell = enemy->GetCurrentSpell(CURRENT_GENERIC_SPELL))
        if (!spell->m_spellInfo->IsPositive() && ours(spell->m_targets.GetUnitTarget()))
            return true;
    if (Spell* spell = enemy->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        if (!spell->m_spellInfo->IsPositive() && ours(spell->m_targets.GetUnitTarget()))
            return true;
    // The enemy's pet on one of us counts too.
    if (Player* owner = enemy->ToPlayer())
        if (Pet* pet = owner->GetPet())
            if (ours(pet->GetVictim()))
                return true;
    return false;
}
}  // namespace ai::pvp::safehub

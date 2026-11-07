/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Aq40ViscidusHelpers.h"

#include <algorithm>
#include <list>
#include <unordered_map>
#include <vector>

#include "Aq40Helpers.h"
#include "Creature.h"
#include "Group.h"
#include "Item.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "Timer.h"

namespace TempleOfAhnQirajHelpers
{

namespace
{
    // Per map thread, so no lock: a bot only ever reads its own entry, and a stale entry is just a
    // cache miss (the GUID is re-resolved through ObjectAccessor on the bot's own map).
    struct ViscidusCacheEntry
    {
        uint32 stampMs = 0;
        ObjectGuid viscidus;
    };
    thread_local std::unordered_map<ObjectGuid, ViscidusCacheEntry> viscidusCache;
    constexpr uint32 VISCIDUS_CACHE_MS = 1000;

    bool IsUsableEnemy(Unit* u) { return u && u->IsInWorld() && u->IsAlive(); }

    float LowestGroupHealthPct(Player* bot)
    {
        float lowest = bot->GetHealthPct();
        Group* group = bot->GetGroup();
        if (!group)
            return lowest;

        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->IsInWorld() || !member->IsAlive() || member->GetMap() != bot->GetMap())
                continue;
            lowest = std::min(lowest, member->GetHealthPct());
        }
        return lowest;
    }

    uint32 GroupSlot(Player* bot)
    {
        Group* group = bot->GetGroup();
        if (!group)
            return 0;

        uint32 slot = 0;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member)
                continue;
            if (member == bot)
                return slot;
            ++slot;
        }
        return 0;
    }

    bool HasFrostWand(Player* bot)
    {
        Item* wand = bot->GetWeaponForAttack(RANGED_ATTACK);
        if (!wand)
            return false;
        ItemTemplate const* proto = wand->GetTemplate();
        return proto && proto->Class == ITEM_CLASS_WEAPON && proto->SubClass == ITEM_SUBCLASS_WEAPON_WAND &&
               proto->Damage[0].DamageType == SPELL_SCHOOL_FROST;
    }
}

bool IsViscidusGlob(Unit* unit)
{
    return unit && unit->IsCreature() && unit->GetEntry() == NPC_GLOB_OF_VISCIDUS;
}

Creature* FindViscidus(Player* bot, PlayerbotAI* botAI)
{
    if (!bot || bot->GetMapId() != AQ40_MAP_ID)
        return nullptr;

    // Cheapest first: he is usually the current target.
    if (botAI)
    {
        Unit* current = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
        if (IsUsableEnemy(current) && current->GetEntry() == NPC_VISCIDUS)
            return current->ToCreature();
    }

    uint32 const now = getMSTime();
    ViscidusCacheEntry& entry = viscidusCache[bot->GetGUID()];
    if (entry.stampMs && getMSTimeDiff(entry.stampMs, now) < VISCIDUS_CACHE_MS)
    {
        if (entry.viscidus.IsEmpty())
            return nullptr;
        Creature* cached = ObjectAccessor::GetCreature(*bot, entry.viscidus);
        if (IsUsableEnemy(cached))
            return cached;
    }

    entry.stampMs = now;
    Creature* found = bot->FindNearestCreature(NPC_VISCIDUS, VISCIDUS_SEARCH_RANGE, true);
    entry.viscidus = found ? found->GetGUID() : ObjectGuid::Empty;
    return found;
}

ViscidusPhase GetViscidusPhase(Player* bot, PlayerbotAI* botAI)
{
    if (!bot || !bot->IsInCombat())
        return ViscidusPhase::NONE;

    Creature* viscidus = FindViscidus(bot, botAI);
    if (!viscidus || !viscidus->IsInCombat())
        return ViscidusPhase::NONE;

    if (viscidus->HasAura(SPELL_VISCIDUS_FREEZE))
        return ViscidusPhase::FROZEN;

    // Exploding (stunned, ~3 s before the globs appear) or split into globs.
    if (viscidus->HasAura(SPELL_VISCIDUS_STUN_SELF) || viscidus->HasAura(SPELL_VISCIDUS_INVIS_SELF))
        return ViscidusPhase::GLOBS;

    return ViscidusPhase::FROST;
}

std::string PickViscidusFrostSpell(Player* bot, PlayerbotAI* botAI, Unit* viscidus)
{
    if (!viscidus)
        return "";

    // Never cut our own cast short (a Blizzard channel is 8 counted hits).
    if (bot->IsNonMeleeSpellCast(false, false, true))
        return "";

    switch (bot->getClass())
    {
        case CLASS_MAGE:
            // Every Blizzard tick is its own frost spell hit: ~1 count/s, the best rate available.
            if (!bot->isMoving() && botAI->CanCastSpell("blizzard", viscidus))
                return "blizzard";
            if (botAI->CanCastSpell("ice lance", viscidus))
                return "ice lance";
            if (botAI->CanCastSpell("frostbolt", viscidus))
                return "frostbolt";
            break;
        case CLASS_SHAMAN:
            if (botAI->CanCastSpell("frost shock", viscidus))
                return "frost shock";
            break;
        case CLASS_DEATH_KNIGHT:
            if (botAI->CanCastSpell("howling blast", viscidus))
                return "howling blast";
            if (botAI->CanCastSpell("icy touch", viscidus))
                return "icy touch";
            if (botAI->CanCastSpell("frost strike", viscidus))
                return "frost strike";
            break;
        default:
            break;
    }

    // Wand shots count when the wand deals frost damage (script checks the wand's Damage[0] type).
    if ((bot->getClass() == CLASS_PRIEST || bot->getClass() == CLASS_WARLOCK || bot->getClass() == CLASS_MAGE) &&
        HasFrostWand(bot) && !bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL) &&
        botAI->CanCastSpell("shoot", viscidus))
        return "shoot";

    return "";
}

bool ViscidusShouldCastFrost(Player* bot, PlayerbotAI* botAI)
{
    if (GetViscidusPhase(bot, botAI) != ViscidusPhase::FROST)
        return false;

    // Healers keep healing unless the raid is comfortable.
    if (PlayerbotAI::IsHeal(bot) && LowestGroupHealthPct(bot) < 80.0f)
        return false;

    return !PickViscidusFrostSpell(bot, botAI, FindViscidus(bot, botAI)).empty();
}

bool ViscidusIsShatterer(Player* bot, PlayerbotAI* botAI)
{
    if (!bot->IsAlive() || GetViscidusPhase(bot, botAI) != ViscidusPhase::FROZEN)
        return false;

    // He is frozen and casts nothing; only lingering poison ticks, so healers swing too unless needed.
    if (PlayerbotAI::IsHeal(bot) && LowestGroupHealthPct(bot) < VISCIDUS_HEALER_JOIN_HP_PCT)
        return false;

    return true;
}

bool ViscidusShouldShatter(Player* bot, PlayerbotAI* botAI)
{
    if (!ViscidusIsShatterer(bot, botAI))
        return false;

    Creature* viscidus = FindViscidus(bot, botAI);
    if (!viscidus)
        return false;

    bool const swinging = bot->GetVictim() == viscidus && bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING) &&
                          bot->IsWithinMeleeRange(viscidus) && !bot->IsNonMeleeSpellCast(false, false, true) &&
                          !bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL);
    return !swinging;
}

Unit* GetViscidusGlobTarget(Player* bot, PlayerbotAI* /*botAI*/)
{
    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, NPC_GLOB_OF_VISCIDUS, VISCIDUS_SEARCH_RANGE);

    std::vector<Creature*> globs;
    for (Creature* glob : found)
        if (IsUsableEnemy(glob) && bot->IsValidAttackTarget(glob))
            globs.push_back(glob);

    if (globs.empty())
        return nullptr;

    // Closest to arrival first; spread the raid over the leading few (AoE does the rest as they bunch).
    std::sort(globs.begin(), globs.end(), [](Creature* a, Creature* b)
    {
        return a->GetExactDist2d(VISCIDUS_ROOM_CENTER) < b->GetExactDist2d(VISCIDUS_ROOM_CENTER);
    });

    uint32 const spread = std::min<uint32>(VISCIDUS_GLOB_SPREAD, uint32(globs.size()));
    return globs[GroupSlot(bot) % spread];
}

bool ViscidusShouldSwitchToGlob(Player* bot, PlayerbotAI* botAI)
{
    if (GetViscidusPhase(bot, botAI) != ViscidusPhase::GLOBS)
        return false;

    Unit* current = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (IsViscidusGlob(current) && IsUsableEnemy(current) && bot->GetVictim() == current)
        return false;

    return GetViscidusGlobTarget(bot, botAI) != nullptr;
}

Unit* GetViscidusToxinNearBot(Player* bot)
{
    if (!bot || bot->GetMapId() != AQ40_MAP_ID || !bot->IsInCombat())
        return nullptr;

    return bot->FindNearestCreature(NPC_VISCIDUS_TOXIC_SLIME, VISCIDUS_TOXIN_RADIUS, true);
}

}  // namespace TempleOfAhnQirajHelpers

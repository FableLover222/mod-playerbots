/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PALADINHELPER_H
#define PLAYERBOTS_PALADINHELPER_H

#include "Group.h"
#include "Player.h"
#include "Unit.h"
#include <initializer_list>

namespace ai::paladin
{
static constexpr uint32 SPELL_HAND_OF_PROTECTION = 1022;
static constexpr uint32 SPELL_HAND_OF_SALVATION = 1038;
static constexpr uint32 SPELL_HAND_OF_FREEDOM = 1044;
static constexpr uint32 SPELL_HAND_OF_SACRIFICE = 6940;

static constexpr uint32 HOLY_SHIELD_REFRESH_MS = 2000;

inline bool HasHandFromCaster(Unit* target, Unit* caster, std::initializer_list<uint32> spellIds)
{
    if (!target || !caster)
        return false;

    for (uint32 spellId : spellIds)
    {
        if (target->HasAura(spellId, caster->GetGUID()))
            return true;
    }

    return false;
}

inline bool HasAnyPaladinHandFromCaster(Unit* target, Unit* caster)
{
    return HasHandFromCaster(target, caster,
        { SPELL_HAND_OF_PROTECTION, SPELL_HAND_OF_SALVATION, SPELL_HAND_OF_FREEDOM, SPELL_HAND_OF_SACRIFICE });
}

static constexpr uint32 SPELL_FORBEARANCE = 25771;
static constexpr uint32 SPELL_AVENGING_WRATH_MARKER = 61987;

// Divine Shield, Divine Protection and Hand of Protection are refused under Forbearance or the Avenging Wrath
// marker (spell_pal_immunities); the marker comes from Avenging Wrath and from the immunities themselves.
inline bool HasImmunityLockout(Unit* unit)
{
    return unit && (unit->HasAura(SPELL_FORBEARANCE) || unit->HasAura(SPELL_AVENGING_WRATH_MARKER));
}

// spell_pal_lay_on_hands::CheckCast: a self-cast fails TARGET_AURASTATE under Forbearance, the Avenging Wrath marker or
// the immune shield marker (61988). Another target is not checked.
inline bool LayOnHandsLockedOut(Unit* caster, Unit* target)
{
    return caster && target == caster && (HasImmunityLockout(target) || target->HasAura(61988));
}

static constexpr uint32 SPELL_BEACON_OF_LIGHT = 53563;
static constexpr uint32 SPELL_SACRED_SHIELD = 53601;

// Living group member in range (the paladin included when `includeSelf`) carrying `spellId` from the paladin.
inline Player* FindGroupMemberWithAuraFromCaster(Player* bot, uint32 spellId, bool includeSelf)
{
    if (includeSelf && bot->HasAura(spellId, bot->GetGUID()))
        return bot;

    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && member->IsInMap(bot) &&
            member->HasAura(spellId, bot->GetGUID()))
            return member;
    }

    return nullptr;
}

// The paladin's PvP partner: the living group member in range, other than the paladin, with the lowest health.
inline Player* FindPvpPartner(Player* bot, float range)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Player* partner = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !member->IsInMap(bot) ||
            bot->GetExactDist2d(member) > range)
            continue;

        if (!partner || member->GetHealthPct() < partner->GetHealthPct())
            partner = member;
    }

    return partner;
}
}

#endif

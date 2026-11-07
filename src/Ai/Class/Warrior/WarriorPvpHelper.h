/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_WARRIORPVPHELPER_H
#define PLAYERBOTS_WARRIORPVPHELPER_H

#include "AiObjectContext.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

namespace ai::warrior
{
// Arena leash: never Intercept a target this far from our living healer (out of its heal range).
constexpr float PVP_HEALER_LEASH = 40.0f;

// Castability of a stance-locked warrior ability apart from the stance. PlayerbotAI::CanCastSpell runs the core's
// CheckCast, which fails with SPELL_FAILED_ONLY_SHAPESHIFT in the wrong stance, so a stance prerequisite is never
// reached through it; this checks the rest (known, cooldown, control, immunity, rage, range) for PvP stance dancing.
// `minRange`/`maxRange` 0 = melee range.
inline bool CanUseIgnoringStance(PlayerbotAI* botAI, std::string const& spell, Unit* target, float minRange = 0.0f,
                                 float maxRange = 0.0f)
{
    Player* bot = botAI->GetBot();
    if (!target || !target->IsAlive() || !target->IsInWorld() || target->GetMapId() != bot->GetMapId() ||
        bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    if (!spellId || !bot->HasSpell(spellId) || bot->HasSpellCooldown(spellId))
        return false;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!info || target->IsImmunedToSpell(info))
        return false;

    // Rage is stored x10 like the spell's power cost.
    if (int32(bot->GetPower(POWER_RAGE)) < info->CalcPowerCost(bot, info->GetSchoolMask()))
        return false;

    if (maxRange <= 0.0f)
        return bot->IsWithinMeleeRange(target);

    float distance = bot->GetDistance(target);
    return distance >= minRange && distance <= maxRange && bot->IsWithinLOSInMap(target);
}

// A player whose damage comes from a melee weapon (Disarm worth it). Druids in form have no weapon to lose.
inline bool IsWeaponMeleePlayer(Unit* unit)
{
    Player* player = unit ? unit->ToPlayer() : nullptr;
    if (!player)
        return false;

    switch (player->getClass())
    {
        case CLASS_WARRIOR:
        case CLASS_ROGUE:
        case CLASS_DEATH_KNIGHT:
            return true;
        case CLASS_PALADIN:
        case CLASS_SHAMAN:
            return PlayerbotAI::IsMelee(player, true);
        default:
            return false;
    }
}

// Our living healer-spec group member, if any (arena leash anchor).
inline Player* FindGroupHealer(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && member->IsInMap(bot) && PlayerbotAI::IsHeal(member, true))
            return member;
    }

    return nullptr;
}
}  // namespace ai::warrior

#endif

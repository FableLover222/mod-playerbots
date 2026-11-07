/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PVPUTILS_H
#define PLAYERBOTS_PVPUTILS_H

#include <initializer_list>

#include "Player.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace ai::pvp
{
// Fighting players: an arena (preparation included), a duel in progress, or PvP combat with a player or a player's
// pet (battlegrounds and world PvP).
inline bool IsInPvpCombat(Player* bot)
{
    if (!bot || !bot->IsAlive())
        return false;

    if (bot->InArena())
        return true;

    if (bot->duel && bot->duel->State == DUEL_STATE_IN_PROGRESS)
        return true;

    return bot->GetCombatManager().HasPvPCombat();
}

// The harmful spell `caster` is casting or channeling at `target`, or nullptr.
inline Spell* GetHarmfulCastAt(Unit* caster, Unit* target)
{
    if (!caster || !target)
        return nullptr;

    for (CurrentSpellTypes type : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
    {
        Spell* spell = caster->GetCurrentSpell(type);
        if (spell && !spell->m_spellInfo->IsPositive() && spell->m_targets.GetUnitTarget() == target)
            return spell;
    }

    return nullptr;
}

// Auto-attackers (melee, hunters, pets) on `unit`: the physical pressure Hand of Protection answers. Casters never
// enter this set.
inline bool IsUnderPhysicalAttack(Unit* unit) { return unit && !unit->getAttackers().empty(); }
}  // namespace ai::pvp

#endif

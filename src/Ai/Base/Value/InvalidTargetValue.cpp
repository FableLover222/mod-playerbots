/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "InvalidTargetValue.h"
#include "AttackersValue.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "PvpValues.h"
#include "Unit.h"

bool InvalidTargetValue::Calculate()
{
    Unit* target = AI_VALUE(Unit*, qualifier);
    if (IsUnavailableCombatTarget(bot, target))
        return true;

    Unit* enemy = AI_VALUE(Unit*, "enemy player target");
    if (target && enemy && target == enemy && target->IsAlive())
        return false;

    // PvP (not legacy): drop a current target held in our own team's breakable CC or immune to the bot's damage once
    // "enemy player target" offers a usable alternative (it never returns the bot's current victim).
    if (target && enemy && qualifier == "current target" && target != enemy && enemy->IsAlive() &&
        !botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot))
    {
        bool const spellDamage = PlayerbotAI::IsCaster(bot);
        if (ai::pvp::IsPoorPvpTargetFor(bot, target, spellDamage) && !ai::pvp::IsPoorPvpTargetFor(bot, enemy, spellDamage))
            return true;
    }

    if (target && qualifier == "current target")
    {
        return target->GetMapId() != bot->GetMapId() || target->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) ||
               target->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) || target->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE_2) ||
               !target->IsVisible() || !target->IsAlive() || target->IsPolymorphed() ||
               (target->IsCharmed() && target->IsPlayer() &&  // only a mind-controlled teammate is off limits
                target->ToPlayer()->GetTeamId(true) == bot->GetTeamId(true)) ||
               target->HasFearAura() || target->HasUnitState(UNIT_STATE_ISOLATED) || target->IsFriendlyTo(bot) ||
               !AttackersValue::IsValidTarget(target, bot);
    }

    return !target;
}

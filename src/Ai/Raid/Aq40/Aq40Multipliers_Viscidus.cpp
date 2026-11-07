/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Aq40Multipliers.h"

#include "Aq40Helpers.h"
#include "Aq40ViscidusHelpers.h"
#include "AttackAction.h"
#include "ChooseTargetActions.h"
#include "FollowActions.h"
#include "GenericSpellActions.h"
#include "MovementActions.h"
#include "Playerbots.h"
#include "ReachTargetActions.h"

using namespace TempleOfAhnQirajHelpers;

float Aq40ViscidusMultiplier::GetValue(Action* action)
{
    if (!action || bot->GetMapId() != AQ40_MAP_ID)
        return 1.0f;

    std::string const& name = action->getName();
    if (name.rfind("aq40 viscidus", 0) == 0)
        return 1.0f;

    // Type tests before the phase lookup: only these kinds are ever vetoed.
    bool const isSpell = dynamic_cast<CastSpellAction*>(action) != nullptr;
    bool const isMover = dynamic_cast<FleeAction*>(action) || dynamic_cast<RunAwayAction*>(action) ||
                         dynamic_cast<MoveOutOfEnemyContactAction*>(action) ||
                         dynamic_cast<CombatFormationMoveAction*>(action) || dynamic_cast<FollowAction*>(action) ||
                         (dynamic_cast<ReachTargetAction*>(action) && !dynamic_cast<ReachMeleeAction*>(action));
    bool const isTargetChooser = dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<DpsAoeAction*>(action) ||
                                 dynamic_cast<TankAssistAction*>(action) ||
                                 dynamic_cast<AggressiveTargetAction*>(action) ||
                                 dynamic_cast<AttackAnythingAction*>(action) ||
                                 dynamic_cast<AttackLeastHpTargetAction*>(action) ||
                                 dynamic_cast<AttackRtiTargetAction*>(action);
    if (!isSpell && !isMover && !isTargetChooser)
        return 1.0f;

    ViscidusPhase const phase = GetViscidusPhase(bot, botAI);
    if (phase == ViscidusPhase::FROZEN)
    {
        if ((isSpell || isMover) && ViscidusIsShatterer(bot, botAI))
            return 0.0f;
        return 1.0f;
    }

    // Pre-staged melee: nothing may walk them back out to their ranged / formation spots.
    if (phase == ViscidusPhase::FROST && isMover && ViscidusIsPrestaged(bot, botAI))
        return 0.0f;

    if (phase == ViscidusPhase::GLOBS && isTargetChooser)
    {
        Unit* current = AI_VALUE(Unit*, "current target");
        if (IsViscidusGlob(current) && current->IsAlive())
            return 0.0f;
    }

    return 1.0f;
}

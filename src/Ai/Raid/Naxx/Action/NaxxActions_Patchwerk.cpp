/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxActions.h"
#include <algorithm>
#include <cmath>

// Soaker: tank rotation on Patchwerk from the pull, standing in melee range at the front/side (never behind).
bool PatchwerkSoakAction::Execute(Event /*event*/)
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "patchwerk");
    if (!boss || !boss->IsAlive())
        return false;

    bool acted = false;
    if (bot->GetVictim() != boss)
        acted = Attack(boss);

    float const reach = bot->GetMeleeRange(boss);
    bool const inRange = bot->GetExactDist2d(boss) <= reach + 1.0f;
    bool const notBehind = boss->HasInArc(1.5f * M_PI, bot);  // outside the rear 90 degree cone
    if (inRange && notBehind)
        return acted;

    // spot 60 degrees off the boss's facing, on the side the bot is already on
    float const rel = boss->GetAngle(bot) - boss->GetOrientation();
    float const angle = std::sin(rel) >= 0.0f ? M_PI / 3.0f : -M_PI / 3.0f;
    Position spot = boss->GetPosition();
    spot.RelocatePolarOffset(angle, reach * 0.5f);
    return MoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false, false,
                  true, MovementPriority::MOVEMENT_COMBAT) || acted;
}

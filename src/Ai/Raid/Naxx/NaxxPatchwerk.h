/*
 * Naxxramas Patchwerk helpers. Hateful Strike hits the highest-health player (of the top 1 / 2 by threat) inside
 * 5 yd of the boss, other than the current victim, so the raid needs 1 (10-man) / 2 (25-man) off-tank "soakers"
 * holding the next threat slots, and every other melee must stay behind the boss with lower threat.
 */

#ifndef PLAYERBOTS_NAXXPATCHWERK_H
#define PLAYERBOTS_NAXXPATCHWERK_H

#include "Common.h"

class Player;
class Unit;

namespace NaxxPatchwerk
{
    struct Settings
    {
        bool enabled = true;
        uint32 dpsHoldMs = 10000;
    };
    Settings const& Conf();

    // True when 'bot' is one of the soakers: the 2 (25-man) / 1 (10-man) highest-max-health tank-role members other
    // than the boss victim, topped up with the highest-health plate melee when there are too few tanks.
    bool IsSoaker(Player* bot, Unit* boss);
}

#endif

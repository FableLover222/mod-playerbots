/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Aq40Triggers.h"

#include "Aq40ViscidusHelpers.h"
#include "Playerbots.h"

using namespace TempleOfAhnQirajHelpers;

bool Aq40ViscidusToxinTrigger::IsActive() { return ViscidusShouldAvoidToxin(bot, botAI); }
bool Aq40ViscidusFrostTrigger::IsActive() { return ViscidusShouldCastFrost(bot, botAI); }
bool Aq40ViscidusShatterTrigger::IsActive() { return ViscidusShouldShatter(bot, botAI); }
bool Aq40ViscidusPrestageTrigger::IsActive() { return ViscidusShouldPrestage(bot, botAI); }
bool Aq40ViscidusGlobsTrigger::IsActive() { return ViscidusShouldSwitchToGlob(bot, botAI); }

/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_ARENACOORDACTIONS_H
#define _PLAYERBOT_ARENACOORDACTIONS_H

#include "Action.h"

// Use the PvP trinket (medallion, spell 42292) to break CC — gated by a sharpness-scaled
// reaction delay: full-sharp bots break instantly when it matters (self CC'd AND (healer
// also CC'd OR self < 50% HP)), low tiers sit in the CC for ~ReactMs first (probabilistic
// hold, expected wait ≈ ReactMs).
class ArenaPvpTrinketAction : public Action
{
public:
    ArenaPvpTrinketAction(PlayerbotAI* botAI) : Action(botAI, "arena pvp trinket") {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

// Same medallion outside arenas (battlegrounds, world PvP, duels). ArenaPvpTrinketAction only runs inside arenas, and
// the generic "use trinket" path can never fire it: CanCastSpell refuses every cast while control is lost and 42292
// applies no aura. Breaks player-applied CC (players, their pets and totems) once it has held ~0.5 s, when the bot is
// below 50% HP, carries a flag, or the CC still has >= 5 s to run. Mob CC in PvE is left alone.
class PvpTrinketAction : public Action
{
public:
    PvpTrinketAction(PlayerbotAI* botAI) : Action(botAI, "pvp trinket") {}

    bool Execute(Event event) override;
    bool isUseful() override;

private:
    uint32 lastAttemptMs = 0;
};

#endif

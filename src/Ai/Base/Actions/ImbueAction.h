/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_IMBUEACTION_H
#define PLAYERBOTS_IMBUEACTION_H

#include "Action.h"

class Item;
class PlayerbotAI;

// Old-AI rogue in PvP (not legacy; battleground / arena / duel / an enemy player in sight): the main-hand poison it
// wants now - Wound Poison (-50% healing) against every class but a rogue or a hunter (no self healing: Instant hits
// harder), Wound by default with no enemy known yet. nullptr = no PvP opinion (PvE rules) or no such poison carried.
Item* PvpMainHandPoison(PlayerbotAI* botAI);
// The temporary enchant a poison item puts on a weapon (0 = not a weapon poison).
uint32 PoisonItemEnchant(Item* poison);

class ImbueWithPoisonAction : public Action
{
public:
    ImbueWithPoisonAction(PlayerbotAI* botAI);

    bool Execute(Event event) override;
};

class ImbueWithStoneAction : public Action
{
public:
    ImbueWithStoneAction(PlayerbotAI* botAI);

    bool Execute(Event event) override;
};

class ImbueWithOilAction : public Action
{
public:
    ImbueWithOilAction(PlayerbotAI* botAI);

    bool Execute(Event event) override;
};

class TryEmergencyAction : public Action
{
public:
    TryEmergencyAction(PlayerbotAI* botAI);

    bool Execute(Event event) override;
};

#endif

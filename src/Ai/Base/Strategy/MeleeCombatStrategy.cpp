/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MeleeCombatStrategy.h"
#include "Playerbots.h"

void MeleeCombatStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    CombatStrategy::InitTriggers(triggers);

    triggers.push_back(new TriggerNode(
        "enemy out of melee", { NextAction("reach melee", ACTION_HIGH + 1) }));
}

void SetBehindCombatStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    CombatStrategy::InitTriggers(triggers);

    triggers.push_back(new TriggerNode("not behind target",
                                       { NextAction("set behind", ACTION_MOVE + 7) }));

    // PvP rear orbit (agile melee in the frontal arc of the enemy player it attacks): above fillers / builders
    // (ACTION_NORMAL + 3/4), below finishers, interrupts and defensives. The action only moves inside a running GCD or
    // while resource-starved and at most every 1.5-3 s (warriors / DKs 3.5-6 s, every other chance).
    triggers.push_back(new TriggerNode("pvp rear orbit", { NextAction("pvp rear orbit", ACTION_NORMAL + 5) }));
}

/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GenericPaladinStrategy.h"
#include "GenericPaladinStrategyActionNodeFactory.h"

GenericPaladinStrategy::GenericPaladinStrategy(PlayerbotAI* botAI) : CombatStrategy(botAI)
{
    actionNodeFactories.Add(new GenericPaladinStrategyActionNodeFactory());
}

void GenericPaladinStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    CombatStrategy::InitTriggers(triggers);

    // PvE + PvP: Hammer of Justice stuns a casting enemy healer first, else the casting current target / another
    // casting attacker within 10 yd (ai::paladin::FindControlInterruptTarget; immune / stun-DR'd targets skipped).
    triggers.push_back(new TriggerNode("hammer of justice interrupt",
        { NextAction("hammer of justice on interrupt target", ACTION_INTERRUPT) }));
    triggers.push_back(new TriggerNode("hammer of justice on enemy healer",
        { NextAction("hammer of justice on casting healer", ACTION_INTERRUPT + 1) }));
    triggers.push_back(new TriggerNode("hammer of justice on snare target",
        { NextAction("hammer of justice on snare target", ACTION_INTERRUPT) }));
    triggers.push_back(new TriggerNode("critical health", { NextAction("divine shield", ACTION_EMERGENCY) }));
    triggers.push_back(new TriggerNode("critical health", { NextAction("lay on hands", ACTION_EMERGENCY + 1) }));
    triggers.push_back(new TriggerNode("party member critical health",
        { NextAction("lay on hands on party", ACTION_EMERGENCY + 2) }));
    triggers.push_back(new TriggerNode("divine shield low health",
        { NextAction("flash of light", ACTION_EMERGENCY + 3), NextAction("holy light", ACTION_EMERGENCY + 2)}));
    triggers.push_back(new TriggerNode("protect party member",
        { NextAction("hand of protection on party", ACTION_EMERGENCY + 3) }));
    triggers.push_back(new TriggerNode("hand of sacrifice on party",
        { NextAction("hand of sacrifice on party", ACTION_EMERGENCY) }));
    triggers.push_back(new TriggerNode("divine shield stunned", { NextAction("divine shield", ACTION_EMERGENCY + 4) }));
    triggers.push_back(new TriggerNode("divine protection pressure",
        { NextAction("divine protection", ACTION_EMERGENCY) }));
    triggers.push_back(new TriggerNode("high mana", { NextAction("divine plea", ACTION_HIGH) }));
    // PvP: Cleanse a partner out of magic/poison crowd control (polymorph, fear, Hammer of Justice, roots...).
    triggers.push_back(new TriggerNode("cleanse cc on party", { NextAction("cleanse cc on party", ACTION_DISPEL + 3) }));
    triggers.push_back(new TriggerNode("hand of freedom on party",
        { NextAction("hand of freedom on party", ACTION_HIGH + 4) }));
    // PvP round 3: Lay on Hands before any Forbearance (Divine Protection / Divine Shield) locks it out; the paladin
    // itself only when Divine Shield cannot save it. Above the critical-health Divine Shield (ACTION_EMERGENCY),
    // below "divine shield stunned" (+ 4).
    triggers.push_back(new TriggerNode("pvp lay on hands",
        { NextAction("lay on hands on pvp target", ACTION_EMERGENCY + 3) }));
    // PvP movement: angled step away (line-of-sight break preferred, arena healer range kept) from a rooted / snared /
    // controlled melee player on this caster. Above "flee" (34), below interrupts / defensives; rate-limited in the action.
    triggers.push_back(new TriggerNode("pvp caster kite", { NextAction("pvp caster kite", ACTION_MOVE + 5) }));
}

void PaladinCureStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode(
        "cleanse cure disease", { NextAction("cleanse disease", ACTION_DISPEL + 2) }));
    triggers.push_back(
        new TriggerNode("cleanse party member cure disease",
                        { NextAction("cleanse disease on party", ACTION_DISPEL + 1) }));
    triggers.push_back(new TriggerNode(
        "cleanse cure poison", { NextAction("cleanse poison", ACTION_DISPEL + 2) }));
    triggers.push_back(
        new TriggerNode("cleanse party member cure poison",
                        { NextAction("cleanse poison on party", ACTION_DISPEL + 1) }));
    triggers.push_back(new TriggerNode(
        "cleanse cure magic", { NextAction("cleanse magic", ACTION_DISPEL + 2) }));
    triggers.push_back(
        new TriggerNode("cleanse party member cure magic",
                        { NextAction("cleanse magic on party", ACTION_DISPEL + 1) }));
}

void PaladinBoostStrategy::InitTriggers(std::vector<TriggerNode*>& /*triggers*/)
{
    // triggers.push_back(new TriggerNode("divine favor", { NextAction("divine favor",
    // ACTION_HIGH + 1) }));
}

void PaladinCcStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode("turn undead", { NextAction("turn undead", ACTION_HIGH + 1) }));
}

void PaladinHealerDpsStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // PvP (not legacy): the whole group (healer included) at 80%+ -> damage and control above the top-up heals.
    triggers.push_back(new TriggerNode("pvp healer offense", { NextAction("hammer of wrath", 12.7f),
                                                               NextAction("hammer of justice", 12.6f),
                                                               NextAction("holy shock", 12.5f),
                                                               NextAction("judgement of light", 12.4f),
                                                               NextAction("exorcism", 12.3f),
                                                               NextAction("consecration", 12.2f) }));

    triggers.push_back(
        new TriggerNode("healer should attack",
                        {
                            NextAction("hammer of wrath", ACTION_DEFAULT + 0.6f),
                            NextAction("holy shock", ACTION_DEFAULT + 0.5f),
                            NextAction("shield of righteousness", ACTION_DEFAULT + 0.4f),
                            NextAction("judgement of light", ACTION_DEFAULT + 0.3f),
                            NextAction("consecration", ACTION_DEFAULT + 0.2f),
                            NextAction("exorcism", ACTION_DEFAULT+ 0.1f),
                            }));
}

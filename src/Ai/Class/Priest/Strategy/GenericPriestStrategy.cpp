/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GenericPriestStrategy.h"
#include "GenericPriestStrategyActionNodeFactory.h"
#include "Playerbots.h"

GenericPriestStrategy::GenericPriestStrategy(PlayerbotAI* botAI) : RangedCombatStrategy(botAI)
{
    actionNodeFactories.Add(new GenericPriestStrategyActionNodeFactory());
}

void GenericPriestStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    CombatStrategy::InitTriggers(triggers);

    triggers.push_back(new TriggerNode("medium threat", { NextAction("fade", 55.0f) }));
    triggers.push_back(new TriggerNode("critical health", { NextAction("desperate prayer",
        ACTION_HIGH + 5) }));
    triggers.push_back(new TriggerNode(
        "critical health", { NextAction("power word: shield", ACTION_NORMAL) }));
    // v54 (PvE too): Inner Fire was only cast out of combat ("inner fire" in PriestNonCombatStrategy). Its 20 charges go
    // one per melee / ranged hit taken, so an Arms warrior stripped it in ~30 s and the priest fought on without the
    // armor and spell power (4 Inner Fire casts in every 2026-11-08 bench match together).
    triggers.push_back(new TriggerNode("inner fire combat", { NextAction("inner fire", ACTION_LIGHT_HEAL + 7) }));
    triggers.push_back(new TriggerNode("fear ward on main tank",
        { NextAction("fear ward on main tank", ACTION_HIGH + 3) }));
    triggers.push_back(
        new TriggerNode("low health", { NextAction("power word: shield", ACTION_HIGH) }));
    triggers.push_back(
        new TriggerNode("medium mana",
            {
                NextAction("shadowfiend", ACTION_HIGH + 2),
                NextAction("inner focus", ACTION_HIGH + 1) }));
    triggers.push_back(
        new TriggerNode("low mana", { NextAction("hymn of hope", ACTION_HIGH) }));
    triggers.push_back(new TriggerNode("enemy too close for spell",
                                       { NextAction("flee", ACTION_MOVE + 9) }));
    // PvP healer (not legacy): the node above stands down; flee below the critical / low heals.
    triggers.push_back(
        new TriggerNode("pvp healer enemy too close", { NextAction("flee", ACTION_MEDIUM_HEAL + 0.5f) }));
    triggers.push_back(new TriggerNode("often", { NextAction("apply oil", 1.0f) }));
    triggers.push_back(new TriggerNode("being attacked",
        { NextAction("power word: shield", ACTION_HIGH + 1) }));
    triggers.push_back(new TriggerNode("new pet", { NextAction("set pet stance", 60.0f) }));

    // PvP only (every trigger checks ai::pvp::IsInPvpCombat): Psychic Scream off melee on the priest (DR-aware),
    // Fear Ward against fear classes, Mass Dispel on Divine Shield / Ice Block, Dispel Magic on high-value enemy
    // buffs (shields, HoTs, Power Infusion, Hand of Freedom/Protection, ...).
    triggers.push_back(new TriggerNode("pvp psychic scream", { NextAction("psychic scream peel", ACTION_CRITICAL_HEAL + 8) }));
    // Caster comp fixes: Psychic Scream on the melee running at the priest once it is inside 7 yd, before it connects.
    triggers.push_back(new TriggerNode("pvp melee closing", { NextAction("psychic scream on closing melee", 41.0f) }));
    // Round 3: 42, above the friendly dispels (40 / 41) and every heal: at ACTION_MEDIUM_HEAL + 5 it lost each Divine
    // Shield of the v24 bench to Abolish Disease / Dispel Magic / shields and was never cast. The finder already
    // yields to a teammate below 40%.
    triggers.push_back(new TriggerNode("pvp mass dispel immunity", { NextAction("mass dispel on immune", 42.0f) }));
    triggers.push_back(new TriggerNode("pvp fear ward", { NextAction("fear ward", ACTION_HIGH + 3) }));
    triggers.push_back(new TriggerNode("pvp offensive dispel", { NextAction("dispel magic on enemy", ACTION_LIGHT_HEAL + 8) }));
    // PvP round 2: Desperate Prayer already at 45% while enemy players are on the priest (instant, off the heal queue).
    triggers.push_back(new TriggerNode("pvp desperate prayer", { NextAction("desperate prayer", ACTION_CRITICAL_HEAL + 9) }));
    // PvP movement: angled step away (line-of-sight break preferred, arena healer range kept) from a rooted / snared /
    // controlled melee player on this caster. Above "flee" (34), below interrupts / defensives; rate-limited in the action.
    triggers.push_back(new TriggerNode("pvp caster kite", { NextAction("pvp caster kite", ACTION_MOVE + 5) }));
}

PriestCureStrategy::PriestCureStrategy(PlayerbotAI* botAI) : Strategy(botAI)
{
    actionNodeFactories.Add(new CurePriestStrategyActionNodeFactory());
}

void PriestCureStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode("dispel magic", { NextAction("dispel magic", 41.0f) }));
    triggers.push_back(new TriggerNode("dispel magic on party",
                                       { NextAction("dispel magic on party", 40.0f) }));
    // PvP cleanse ASAP: a teammate in polymorph / fear / Hammer of Justice / Deep Freeze / silence (roots on melee)
    // gets Dispel Magic above every heal and the other PvP reactions.
    triggers.push_back(new TriggerNode("dispel magic cc on party",
                                       { NextAction("dispel magic cc on party", ACTION_DISPEL + 3) }));
    triggers.push_back(
        new TriggerNode("cure disease", { NextAction("abolish disease", 31.0f) }));
    triggers.push_back(new TriggerNode(
        "party member cure disease", { NextAction("abolish disease on party", 30.0f) }));
}

void PriestBoostStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode("power infusion", { NextAction("power infusion", 41.0f) }));
    triggers.push_back(new TriggerNode("shadowfiend", { NextAction("shadowfiend", 20.0f) }));
}

void PriestCcStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode("shackle undead", { NextAction("shackle undead", 31.0f) }));
}

void PriestHealerDpsStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // PvP (not legacy): the whole group (healer included) at 80%+ -> damage above the top-up heals.
    triggers.push_back(new TriggerNode("pvp healer offense", { NextAction("shadow word: pain", 12.5f),
                                                               NextAction("holy fire", 12.4f),
                                                               NextAction("mind blast", 12.3f),
                                                               NextAction("smite", 12.2f) }));

    triggers.push_back(
        new TriggerNode("healer should attack",
                        {
                            NextAction("shadow word: pain", ACTION_DEFAULT + 0.5f),
                            NextAction("holy fire", ACTION_DEFAULT + 0.4f),
                            NextAction("smite", ACTION_DEFAULT + 0.3f),
                            NextAction("mind blast", ACTION_DEFAULT + 0.2f),
                            NextAction("shoot", ACTION_DEFAULT) }));

    triggers.push_back(
        new TriggerNode("medium aoe and healer should attack",
                        {
                            NextAction("mind sear", ACTION_DEFAULT + 0.5f) }));
}

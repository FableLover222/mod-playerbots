/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GenericDKStrategy.h"
#include "DKAiObjectContext.h"
#include "Playerbots.h"

class GenericDKStrategyActionNodeFactory : public NamedObjectFactory<ActionNode>
{
public:
    GenericDKStrategyActionNodeFactory()
    {
        creators["killing machine"] = &killing_machine;
        creators["anti magic zone"] = &anti_magic_zone;
        creators["death grip"] = &death_grip;
    }

private:
    static ActionNode* death_grip([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode("death grip",
                              /*P*/ {},
                              /*A*/ { NextAction("icy touch") },
                              /*C*/ {});
    }

    static ActionNode* killing_machine([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode("killing machine",
                              /*P*/ {},
                              /*A*/ { NextAction("improved icy talons") },
                              /*C*/ {});
    }

    static ActionNode* anti_magic_zone([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode("anti magic zone",
                              /*P*/ {},
                              /*A*/ { NextAction("anti magic shell") },
                              /*C*/ {});
    }
};

GenericDKStrategy::GenericDKStrategy(PlayerbotAI* botAI) : MeleeCombatStrategy(botAI)
{
    actionNodeFactories.Add(new GenericDKStrategyActionNodeFactory());
}

void GenericDKStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    MeleeCombatStrategy::InitTriggers(triggers);

    triggers.push_back(
        new TriggerNode("mind freeze", { NextAction("mind freeze", ACTION_HIGH + 1) }));
    triggers.push_back(
        new TriggerNode("mind freeze on enemy healer",
                        { NextAction("mind freeze on enemy healer", ACTION_HIGH + 1) }));
    // PvE + PvP: Mind Freeze on the current target or another casting attacker in melee; Strangulate (30 yd) when Mind
    // Freeze cannot answer (out of melee or on cooldown). Below the PvP kill-target interrupts (ACTION_INTERRUPT + 0.5..2).
    triggers.push_back(
        new TriggerNode("mind freeze interrupt", { NextAction("mind freeze on interrupt target", ACTION_INTERRUPT) }));
    triggers.push_back(new TriggerNode("strangulate interrupt",
                                       { NextAction("strangulate on interrupt target", ACTION_INTERRUPT - 0.5f) }));
    triggers.push_back(new TriggerNode(
        "horn of winter", { NextAction("horn of winter", ACTION_NORMAL + 1) }));
    triggers.push_back(new TriggerNode("critical health",
                                       { NextAction("raise dead", ACTION_EMERGENCY + 1),
                                         NextAction("death pact", ACTION_EMERGENCY) }));

    triggers.push_back(
        new TriggerNode("low health", { NextAction("icebound fortitude", ACTION_HIGH + 5),
                                                        NextAction("rune tap", ACTION_HIGH + 4) }));
    // "icebound fortitude stunned" disabled: in this server's Spell.dbc IBF (48792) has no usable-while-stunned flag,
    // so the cast is refused while stunned and the trigger would waste every tick. Low-health IBF above stays.
    triggers.push_back(
        new TriggerNode("anti magic shell", { NextAction("anti magic shell", ACTION_EMERGENCY + 2) }));
    triggers.push_back(new TriggerNode("fear charm sleep", { NextAction("lichborne", ACTION_EMERGENCY + 3) }));
    triggers.push_back(new TriggerNode("lichborne incoming cc", { NextAction("lichborne", ACTION_EMERGENCY + 1) }));
    triggers.push_back(new TriggerNode("lichborne low health", { NextAction("lichborne", ACTION_EMERGENCY) }));
    triggers.push_back(new TriggerNode("lichborne heal", { NextAction("death coil on self", ACTION_EMERGENCY + 1) }));
    triggers.push_back(new TriggerNode("strangulate on enemy healer",
                                       { NextAction("strangulate on enemy healer", ACTION_INTERRUPT) }));
    triggers.push_back(
        new TriggerNode("death grip kill target", { NextAction("death grip", ACTION_HIGH + 3) }));
    // PvP: keep a kiting player kill target slowed (closer than Death Grip range, or Death Grip on cooldown).
    triggers.push_back(
        new TriggerNode("chains of ice kill target", { NextAction("chains of ice", ACTION_HIGH + 2) }));
    // PvP round 2: Mind Freeze on the casting player kill target at interrupt priority; out of melee (or Mind Freeze
    // spent) Death Grip pulls it out of the cast, Strangulate as the fallback; Death Coil while kited (above
    // "reach melee", ACTION_HIGH + 1: instant, the chase goes on).
    triggers.push_back(new TriggerNode("pvp mind freeze", { NextAction("mind freeze", ACTION_INTERRUPT + 2) }));
    triggers.push_back(new TriggerNode("pvp death grip interrupt",
                                       { NextAction("death grip interrupt", ACTION_INTERRUPT + 1),
                                         NextAction("strangulate", ACTION_INTERRUPT + 0.5f) }));
    triggers.push_back(new TriggerNode("pvp death coil kited", { NextAction("death coil", ACTION_HIGH + 1.5f) }));
    triggers.push_back(
        new TriggerNode("medium aoe", { NextAction("death and decay", ACTION_HIGH + 9),
                                                        NextAction("pestilence", ACTION_NORMAL + 4),
                                                        NextAction("blood boil", ACTION_NORMAL + 3) }));
    triggers.push_back(
        new TriggerNode("pestilence glyph", { NextAction("pestilence", ACTION_HIGH + 9) }));
    triggers.push_back(
        new TriggerNode("no rune",
            {
                NextAction("empower rune weapon", ACTION_HIGH + 1)
            }
        )
    );
}

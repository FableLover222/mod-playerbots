/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GenericHunterStrategy.h"

class GenericHunterStrategyActionNodeFactory : public NamedObjectFactory<ActionNode>
{
public:
    GenericHunterStrategyActionNodeFactory()
    {
        creators["rapid fire"] = &rapid_fire;
        creators["mongoose bite"] = &mongoose_bite;
        creators["raptor strike"] = &raptor_strike;
        creators["explosive trap"] = &explosive_trap;
    }

private:
    static ActionNode* rapid_fire([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode("rapid fire",
                              /*P*/ {},
                              /*A*/ { NextAction("readiness") },
                              /*C*/ {});
    }
    static ActionNode* mongoose_bite([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode("mongoose bite",
                              /*P*/ {},
                              /*A*/ { NextAction("raptor strike") },
                              /*C*/ {});
    }
    static ActionNode* raptor_strike([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode("raptor strike",
                              /*P*/ { NextAction("melee") },
                              /*A*/ {},
                              /*C*/ {});
    }
    static ActionNode* explosive_trap([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode("explosive trap",
                              /*P*/ {},
                              /*A*/ { NextAction("immolation trap") },
                              /*C*/ {});
    }
};

GenericHunterStrategy::GenericHunterStrategy(PlayerbotAI* botAI) : CombatStrategy(botAI)
{
    actionNodeFactories.Add(new GenericHunterStrategyActionNodeFactory());
}

void GenericHunterStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    CombatStrategy::InitTriggers(triggers);

    // Mark/Ammo/Mana Triggers
    triggers.push_back(new TriggerNode("no ammo", { NextAction("equip upgrades packet action", 30.0f) }));
    triggers.push_back(new TriggerNode("hunter's mark", { NextAction("hunter's mark", 29.5f) }));
    triggers.push_back(new TriggerNode("rapid fire", { NextAction("rapid fire", 29.0f) }));
    triggers.push_back(new TriggerNode("aspect of the viper", { NextAction("aspect of the viper", 28.0f) }));

    // Aggro/Threat/Defensive Triggers
    triggers.push_back(new TriggerNode("has aggro", { NextAction("concussive shot", 20.0f) }));
    triggers.push_back(new TriggerNode("low tank threat", { NextAction("misdirection on main tank", 27.0f) }));
    triggers.push_back(new TriggerNode("low health", { NextAction("deterrence", 35.0f) }));
    triggers.push_back(new TriggerNode("concussive shot on snare target", { NextAction("concussive shot", 20.0f) }));
    triggers.push_back(new TriggerNode("medium threat", { NextAction("feign death", 35.0f) }));
    triggers.push_back(new TriggerNode("hunters pet medium health", { NextAction("mend pet", 22.0f) }));
    triggers.push_back(new TriggerNode("hunters pet low health", { NextAction("mend pet", 21.0f) }));

    // Dispel Triggers
    triggers.push_back(new TriggerNode("tranquilizing shot enrage", { NextAction("tranquilizing shot", 61.0f) }));
    triggers.push_back(new TriggerNode("tranquilizing shot magic", { NextAction("tranquilizing shot", 61.0f) }));

    // Ranged-based Triggers
    triggers.push_back(new TriggerNode("enemy within melee", { NextAction("explosive trap", 37.0f),
                                                               NextAction("mongoose bite", 22.0f),
                                                               NextAction("wing clip", 21.0f) }));

    triggers.push_back(new TriggerNode("enemy too close for auto shot", { NextAction("disengage", 35.0f),
                                                                          NextAction("flee", 34.0f) }));

    // PvP only (every trigger checks ai::pvp::IsInPvpCombat). Scatter Shot -> Freezing Arrow on the scattered
    // player; melee on the hunter: Wing Clip, Disengage once it is slowed, then run while it is slowed/controlled;
    // Master's Call out of roots/snares; Viper Sting on an enemy healer that is not the kill target.
    triggers.push_back(new TriggerNode("scatter freezing arrow", { NextAction("freezing arrow on scattered", 45.0f) }));
    triggers.push_back(new TriggerNode("pvp master's call", { NextAction("master's call", 39.0f) }));
    triggers.push_back(new TriggerNode("hunter pvp melee", { NextAction("wing clip on melee", 38.0f),
                                                             NextAction("disengage from melee", 37.5f) }));
    // PvP movement: a melee player closing on the hunter (25 yd) eats Concussive Shot (5 yd minimum range), then
    // Disengage once slowed inside 8 yd; "hunter kite" (rate-limited, angled, kill target kept in sight) walks it out
    // to 20 yd.
    triggers.push_back(new TriggerNode("pvp hunter melee closing", { NextAction("concussive shot on melee", 37.6f),
                                                                     NextAction("disengage from melee", 37.5f) }));
    triggers.push_back(new TriggerNode("hunter kite melee", { NextAction("hunter kite", 36.0f) }));
    triggers.push_back(new TriggerNode("pvp viper sting", { NextAction("viper sting on healer", 17.8f) }));

    // PvP round 2: Feign Death as a polymorph / fear / cyclone / hex lands on the hunter; Scare Beast on a feral
    // druid beating on us (not the kill target); Aimed Shot when the player kill target carries no healing reduction
    // (below Kill Shot, 18, above the stings).
    triggers.push_back(new TriggerNode("pvp feign death", { NextAction("feign death", 70.0f) }));
    triggers.push_back(new TriggerNode("pvp scare beast", { NextAction("scare beast on feral", 37.8f) }));
    triggers.push_back(new TriggerNode("pvp aimed shot", { NextAction("aimed shot", 17.9f) }));

    // PvP round 4 (never for legacy bots): stand up 300 ms after Feign Death; Deterrence under two melee (<50%) or one
    // (<30%); Readiness once Deterrence and Disengage are both spent with a melee on the hunter; the pet roots / stuns
    // the melee on the hunter with its own Pin / Web / Ravage..., Scatter Shot when Disengage is down (the "scatter
    // freezing arrow" node traps it); Freezing Arrow on the enemy healer while the kill target is under 40%; the pet
    // is sent to the peel melee / kill target / enemy healer (it never leaves a living victim on its own).
    triggers.push_back(new TriggerNode("pvp feign death stand up", { NextAction("feign death stand up", 71.0f) }));
    triggers.push_back(new TriggerNode("pvp deterrence", { NextAction("deterrence", 60.0f) }));
    triggers.push_back(new TriggerNode("pvp freezing arrow on healer", { NextAction("freezing arrow on healer", 44.0f) }));
    triggers.push_back(new TriggerNode("pvp readiness", { NextAction("readiness", 39.5f) }));
    triggers.push_back(new TriggerNode("pvp pet control on melee", { NextAction("pet control on melee", 38.4f) }));
    triggers.push_back(new TriggerNode("pvp scatter shot on melee", { NextAction("scatter shot on melee", 38.2f) }));
    triggers.push_back(new TriggerNode("pvp hunter pet target", { NextAction("hunter pet attack pvp", 36.5f) }));
    // v48: pet Growl autocast off in PvP (not legacy) and in a PvE group with a real tank (PetsAction.h).
    triggers.push_back(new TriggerNode("hunter pet growl off", { NextAction("hunter pet growl off", 36.4f) }));

    // PvP round 5 (HunterPvpCc.h, never for legacy bots). Critical with a melee on the hunter: Disengage first (61,
    // above "pvp deterrence", which then waits for the melee to re-close). Frost Trap (Snake Trap when it is down) at
    // the feet as a melee closes inside 8 yd, then Disengage over it - unless a Freezing Trap / Arrow is planned.
    // Survival: Wyvern Sting from the shared PvP CC finder (enemy healer, else the melee on our healer / the hunter),
    // Freezing Arrow on the stung player as the sting's damage-over-time ends.
    triggers.push_back(new TriggerNode("pvp critical disengage", { NextAction("critical disengage", 61.0f) }));
    triggers.push_back(new TriggerNode("pvp freezing arrow on stung", { NextAction("freezing arrow on stung", 45.0f) }));
    triggers.push_back(new TriggerNode("pvp wyvern sting", { NextAction("wyvern sting on pvp cc", 43.5f) }));
    triggers.push_back(new TriggerNode("pvp disengage over trap", { NextAction("disengage over trap", 40.8f) }));
    triggers.push_back(new TriggerNode("pvp frost trap melee", { NextAction("frost trap at feet", 40.6f) }));
    triggers.push_back(new TriggerNode("pvp snake trap melee", { NextAction("snake trap at feet", 40.4f) }));

    // v49 (WotLK hunter PvP guides, never for legacy bots): Flare on a stealthed / invisible player closing on the
    // hunter or a member (before its opener; above the trap chains); offensive Readiness once Rapid Fire and the big
    // shots are spent on a kill target in a burst window (above Kill Command 18.5 / Kill Shot 18: the reset re-arms
    // Rapid Fire 29, Chimera Shot 17.95 and Aimed Shot 17.9). In PvP Readiness fires for nothing else.
    triggers.push_back(new TriggerNode("pvp flare", { NextAction("flare on stealth", 46.0f) }));
    triggers.push_back(new TriggerNode("pvp readiness burst", { NextAction("readiness", 18.6f) }));

    // v51 (PvP video notes, HunterPvpVideo.h, never for legacy bots): pre-emptive Deterrence facing the expected burst
    // (above "pvp deterrence" 60, below "pvp critical disengage" 61); Snake Trap at the feet for the execute (above
    // the frost / snake trap chain); Readiness re-arms Scatter + Freezing Arrow once the melee spent its trinket (above
    // the defensive Readiness 39.5); Roar of Sacrifice on the member a melee beats, Tranquilizing Shot off a Hand of
    // Freedom before the pet roots (above the pet control 38.4); a low pet under player attacks is pulled back until
    // Mend Pet restores it (above the pet retarget 36.5, which skips passive pets).
    triggers.push_back(new TriggerNode("pvp deterrence preempt", { NextAction("deterrence preempt", 60.5f) }));
    triggers.push_back(new TriggerNode("pvp snake trap execute", { NextAction("snake trap execute", 40.7f) }));
    triggers.push_back(new TriggerNode("pvp readiness retrap", { NextAction("readiness", 39.6f) }));
    triggers.push_back(new TriggerNode("pvp roar of sacrifice", { NextAction("roar of sacrifice on member", 38.6f) }));
    triggers.push_back(
        new TriggerNode("pvp tranquilizing shot freedom", { NextAction("tranquilizing shot on freedom", 38.5f) }));
    triggers.push_back(new TriggerNode("pvp hunter pet release", { NextAction("hunter pet release", 36.8f) }));
    triggers.push_back(new TriggerNode("pvp hunter pet recall", { NextAction("hunter pet recall", 36.7f) }));

    // v52 (HunterPvpMove.h, never for legacy bots). Movement: "hunter kite melee" (36, above) now zigzags away from any
    // melee that can reach the hunter during an Aimed Shot; Aimed / Steady Shot wait while it must move. Peel for our
    // healer: Freezing Arrow on its melee below 75% (below the kill-window healer Arrow 44, above Wyvern Sting 43.5);
    // Wing Clip / Concussive Shot on it at any pressure (just below the hunter's own melee peels 38 / 37.6). Auto Shot
    // and the pet stop hitting an enemy in our own breakable CC (Psychic Scream) above every damage action.
    triggers.push_back(new TriggerNode("pvp freezing arrow on healer melee",
                                       { NextAction("freezing arrow on healer melee", 43.8f) }));
    triggers.push_back(new TriggerNode("pvp hunter peel healer", { NextAction("wing clip on melee", 37.7f),
                                                                   NextAction("concussive shot on melee", 37.55f) }));
    triggers.push_back(new TriggerNode("pvp hunter hold fire", { NextAction("pvp hunter hold fire", 36.9f) }));

    // v55 (HunterPvpGuide.h, beginner + Jess guides; never for legacy bots): Chimera Shot + Scorpid Sting disarm on a
    // Bladestorm / Shadow Dance / Killing Spree or a bursting two-hander (above the trap / peel chain, the Chimera
    // after the sting); Deterrence cancelled for a critical Silencing Shot (above "pvp silencing shot key cast" 41,
    // MM); the pet's Roar of Recovery below 70% mana (beside Aspect of the Viper 28).
    triggers.push_back(new TriggerNode("pvp chimera disarm", { NextAction("chimera shot on disarm", 40.95f) }));
    triggers.push_back(new TriggerNode("pvp scorpid disarm", { NextAction("scorpid sting on disarm", 40.9f) }));
    triggers.push_back(new TriggerNode("pvp deterrence cancel silence", { NextAction("cancel deterrence", 41.2f) }));
    triggers.push_back(new TriggerNode("pvp roar of recovery", { NextAction("roar of recovery", 28.5f) }));

    // v61 (HunterPvpMove.h, never for legacy bots): a free full-speed melee in the hunter's reach is fought, not
    // backpedalled from ("hunter kite" now only runs when it gains distance). Facing + melee auto attack on it above the
    // gap tools' Wing Clip (38; it fires once per state change), Mongoose Bite / Raptor Strike on it above Kill Command
    // (18.5, off the GCD anyway) and the generic current-target "enemy within melee" pair (22 / 21). Deterrence up: face
    // it only (the parry / deflect work from the front).
    triggers.push_back(new TriggerNode("pvp hunter melee contact", { NextAction("hunter melee contact", 38.1f),
                                                                     NextAction("mongoose bite on melee", 22.6f),
                                                                     NextAction("raptor strike on melee", 22.5f) }));
}

// ===== AoE Strategy, 2/3+ enemies =====
AoEHunterStrategy::AoEHunterStrategy(PlayerbotAI* botAI) : CombatStrategy(botAI) {}

void AoEHunterStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("volley channel check", { NextAction("cancel channel", 23.0f) }));
    triggers.push_back(new TriggerNode("medium aoe", { NextAction("volley", 22.0f) }));
    triggers.push_back(new TriggerNode("light aoe", { NextAction("multi-shot", 21.0f) }));
}

void HunterCcStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("scare beast", { NextAction("scare beast on cc", 23.0f) }));
    triggers.push_back(new TriggerNode("freezing trap", { NextAction("freezing trap on cc", 23.0f) }));
}

void HunterTrapWeaveStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("immolation trap no cd", { NextAction("reach melee", 23.0f) }));
}

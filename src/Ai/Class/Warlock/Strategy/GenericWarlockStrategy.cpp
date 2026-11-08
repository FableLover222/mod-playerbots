/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GenericWarlockStrategy.h"

GenericWarlockStrategy::GenericWarlockStrategy(PlayerbotAI* botAI) : CombatStrategy(botAI)
{
    // No custom ActionNodeFactory needed
}

std::vector<NextAction> GenericWarlockStrategy::getDefaultActions()
{
    return {};
}

void GenericWarlockStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    CombatStrategy::InitTriggers(triggers);

    triggers.push_back(
        new TriggerNode(
            "low mana",
            {
                NextAction("life tap", 95.0f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "medium threat",
            {
                NextAction("soulshatter", 55.0f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "spell lock",
            {
                NextAction("spell lock", 40.0f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "spell lock on enemy healer",
            {
                NextAction("spell lock on enemy healer", 40.0f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "low health",
            {
                NextAction("death coil", 60.0f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "howl of terror",
            {
                NextAction("howl of terror", 58.0f)
            }
        )
    );

    // PvP only (every trigger below checks ai::pvp::IsInPvpCombat). Melee on the warlock: Death Coil it when hurt,
    // Howl (above), Fear it when no DoT would break the fear, Curse of Exhaustion it, then walk out while it is
    // slowed or controlled instead of hard casting Shadow Bolt in melee.
    triggers.push_back(new TriggerNode("warlock melee pressure", { NextAction("death coil on melee", 59.5f) }));
    triggers.push_back(new TriggerNode("warlock fear melee", { NextAction("fear on melee", 57.0f) }));
    // PvP CC on the enemy healer (shared finder: not our kill / burst target, not controlled, DR / Fear Ward / Tremor
    // aware). Affliction puts Unstable Affliction on him first (dispel backlash protects the fear).
    triggers.push_back(new TriggerNode("pvp fear healer", { NextAction("unstable affliction on pvp fear", 32.5f),
                                                            NextAction("fear on pvp healer", 32.0f) }));
    // Caster comp fixes: peel the melee running at the warlock before it connects (median first Howl / Death Coil was
    // 32 s in the 5v5 telemetry): Howl of Terror once it is inside 9 yd, Death Coil while Howl is on cooldown.
    triggers.push_back(new TriggerNode("pvp melee closing", { NextAction("howl of terror on closing melee", 41.0f),
                                                              NextAction("death coil on closing melee", 40.5f) }));
    triggers.push_back(new TriggerNode("warlock kite melee", { NextAction("warlock kite", 21.0f) }));
    triggers.push_back(
        new TriggerNode("curse of exhaustion on melee", { NextAction("curse of exhaustion on melee", 20.5f) }));
    // Armor dispelled mid-fight (the non-combat strategy only rebuffs out of combat).
    triggers.push_back(new TriggerNode("pvp warlock armor", { NextAction("fel armor", 25.0f) }));
    // PvP round 2. Pet died: Fel Domination, then the fast resummon (the non-combat "no pet" summon is a 6-10 s cast
    // the warlock never finishes mid-fight); Soul Link back on the new pet.
    triggers.push_back(new TriggerNode("pvp warlock pet dead",
                                       { NextAction("fel domination", 27.0f), NextAction("pvp summon pet", 26.9f) }));
    triggers.push_back(new TriggerNode("pvp soul link", { NextAction("soul link", 26.5f) }));
    // Curse of Tongues on the enemy healer / casters that are not the kill target, after the kill-target DoTs.
    triggers.push_back(new TriggerNode("pvp curse of tongues", { NextAction("curse of tongues on pvp caster", 17.2f) }));
    // v47: Affliction with a caster partner curses the kill target with Curse of the Elements, not Agony.
    triggers.push_back(new TriggerNode("pvp curse of the elements", { NextAction("curse of the elements", 17.5f) }));
    triggers.push_back(
        new TriggerNode(
            "no soul shard",
            {
                NextAction("create soul shard", 60.0f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "too many soul shards",
            {
                NextAction("destroy soul shard", 60.0f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "devour magic purge",
            {
                NextAction("devour magic purge", 50.0f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "devour magic cleanse",
            {
                NextAction("devour magic cleanse", 50.0f)
            }
        )
    );
}

// ===== AoE Strategy, 3+ enemies =====

void AoEWarlockStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "medium aoe",
            {
                NextAction("immolation aura", 26.0f),
                NextAction("shadowfury", 23.0f),
                NextAction("shadowflame", 22.5f),
                NextAction("seed of corruption on attacker", 22.0f),
                NextAction("seed of corruption", 21.5f),
                NextAction("rain of fire", 21.0f)
            }
        )
    );

    triggers.push_back(
        new TriggerNode("rain of fire channel check",
            {
                NextAction("cancel channel", 21.5f)
            }
        )
    );
}

void WarlockBoostStrategy::InitTriggers(std::vector<TriggerNode*>& /*triggers*/)
{
    // Placeholder for future boost triggers
}

void WarlockPetStrategy::InitTriggers(std::vector<TriggerNode*>& /*triggers*/)
{
    // Placeholder for future pet triggers
}

void WarlockCcStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "banish",
            {
                NextAction("banish on cc", 33.0f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "fear",
            {
                NextAction("fear on cc", 32.0f)
            }
        )
    );
}

// Combat strategy for using Curse of Agony
// Enabled by default for the Affliction spec
// To enable, type "co +curse of agony"
// To disable, type "co -curse of agony"
void WarlockCurseOfAgonyStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "curse of agony on attacker",
            {
                NextAction("curse of agony on attacker", 18.5f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "curse of agony",
            {
                NextAction("curse of agony", 17.0f)
            }
        )
    );
}

// Combat strategy for using Curse of the Elements
// Enabled by default for the Destruction spec
// To enable, type "co +curse of elements"
// To disable, type "co -curse of elements"
void WarlockCurseOfTheElementsStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "curse of the elements",
            {
                NextAction("curse of the elements", 29.0f)
            }
        )
    );
}

// Combat strategy for using Curse of Doom
// Disabled by default
// To enable, type "co +curse of doom"
// To disable, type "co -curse of doom"
void WarlockCurseOfDoomStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "curse of doom",
            {
                NextAction("curse of doom", 29.0f)
            }
        )
    );
}

// Combat strategy for using Curse of Exhaustion
// Disabled by default
// To enable, type "co +curse of exhaustion"
// To disable, type "co -curse of exhaustion"
void WarlockCurseOfExhaustionStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "curse of exhaustion",
            {
                NextAction("curse of exhaustion", 29.0f)
            }
        )
    );
}

// Combat strategy for using Curse of Tongues
// Disabled by default
// To enable, type "co +curse of tongues"
// To disable, type "co -curse of tongues"
void WarlockCurseOfTonguesStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "curse of tongues",
            {
                NextAction("curse of tongues", 29.0f)
            }
        )
    );
}

// Combat strategy for using Curse of Weakness
// Disabled by default
// To enable, type "co +curse of weakness"
// To disable, type "co -curse of weakness"
void WarlockCurseOfWeaknessStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "curse of weakness",
            {
                NextAction("curse of weakness", 29.0f)
            }
        )
    );
}

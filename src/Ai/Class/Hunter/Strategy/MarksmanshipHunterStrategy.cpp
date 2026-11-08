/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MarksmanshipHunterStrategy.h"
#include "Playerbots.h"

MarksmanshipHunterStrategy::MarksmanshipHunterStrategy(PlayerbotAI* botAI) : GenericHunterStrategy(botAI)
{
    // No custom ActionNodeFactory needed
}

// ===== Default Actions =====
std::vector<NextAction> MarksmanshipHunterStrategy::getDefaultActions()
{
    return {
        NextAction("kill command", 5.8f),
        NextAction("kill shot", 5.7f),
        NextAction("serpent sting", 5.6f),
        NextAction("chimera shot", 5.5f),
        NextAction("aimed shot", 5.4f),
        NextAction("arcane shot", 5.3f),
        NextAction("steady shot", 5.2f),
        NextAction("auto shot", 5.1f)
    };
}

// ===== Trigger Initialization ===
void MarksmanshipHunterStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    GenericHunterStrategy::InitTriggers(triggers);

    triggers.push_back(
        new TriggerNode(
            "silencing shot",
            {
                NextAction("silencing shot", 40.0f)
            }
        )
    );
    // v51 (PvP video notes, never for legacy bots): Silencing Shot on the key cast of any enemy player / pet in range
    // (control at us, a heal on a low enemy, a 2 s+ nuke at us); Readiness for a second one when the first is spent
    // and a critical cast runs.
    triggers.push_back(new TriggerNode("pvp readiness silence", { NextAction("readiness", 41.1f) }));
    triggers.push_back(new TriggerNode("pvp silencing shot key cast", { NextAction("silencing shot on key cast", 41.0f) }));
    triggers.push_back(
        new TriggerNode(
            "silencing shot on enemy healer",
            {
                NextAction("silencing shot on enemy healer", 39.0f)
            }
        )
    );
    // v47 (PvP, not legacy): planned lockout of the enemy healer while our kill target is below 35%, cast or not.
    triggers.push_back(new TriggerNode("pvp healer lockout silencing shot",
                                       { NextAction("silencing shot on pvp lockout healer", 38.5f) }));
    // v48 (PvP, not legacy): Chimera Shot on cooldown on the stung kill target - below Kill Shot (18), above
    // "pvp aimed shot" (17.9) and the stings (17); a default action at 5.5, it starved under the PvP trigger actions.
    triggers.push_back(new TriggerNode("pvp chimera shot", { NextAction("chimera shot", 17.95f) }));
    // v55 (Jess guide, PvP, not legacy): vs a Death Knight kill target Silencing Shot first (off the global cooldown)
    // while its Anti-Magic Shell is ready, then the magic shots (above Kill Shot 18 / Chimera 17.95).
    triggers.push_back(new TriggerNode("pvp silencing shot dk", { NextAction("silencing shot", 18.2f) }));
    triggers.push_back(
        new TriggerNode(
            "kill command",
            {
                NextAction("kill command", 18.5f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "target critical health",
            {
                NextAction("kill shot", 18.0f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "low mana",
            {
                NextAction("viper sting", 17.5f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "no stings",
            {
                NextAction("serpent sting", 17.0f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "serpent sting on attacker",
            {
                NextAction("serpent sting on attacker", 16.5f)
            }
        )
    );
}

/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HealPaladinStrategy.h"
#include "Playerbots.h"
#include "Strategy.h"

HealPaladinStrategy::HealPaladinStrategy(PlayerbotAI* botAI) : GenericPaladinStrategy(botAI)
{
    // No custom ActionNodeFactory needed
}

std::vector<NextAction> HealPaladinStrategy::getDefaultActions()
{
    return { NextAction("judgement of light", ACTION_DEFAULT) };
}

void HealPaladinStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    GenericPaladinStrategy::InitTriggers(triggers);

    triggers.push_back(
        new TriggerNode(
            "seal",
            {
                NextAction("seal of wisdom", ACTION_HIGH),
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "medium mana",
            {
                NextAction("divine illumination", ACTION_HIGH + 2)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "low mana",
            {
                NextAction("divine favor", ACTION_HIGH + 1)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "party member to heal out of spell range",
            {
                NextAction("reach party member to heal", ACTION_EMERGENCY + 3)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "medium group heal setting",
            {
                NextAction("divine sacrifice", ACTION_CRITICAL_HEAL + 5),
                NextAction("avenging wrath", ACTION_HIGH + 4),
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "party member critical health",
            {
                NextAction("holy shock on party", ACTION_CRITICAL_HEAL + 6),
                NextAction("divine sacrifice", ACTION_CRITICAL_HEAL + 5),
                NextAction("holy light on party", ACTION_CRITICAL_HEAL + 4)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "party member low health",
            {
                NextAction("holy light on party", ACTION_MEDIUM_HEAL + 5)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "party member medium health",
            {
                NextAction("holy light on party", ACTION_LIGHT_HEAL + 9),
                NextAction("flash of light on party", ACTION_LIGHT_HEAL + 8)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
        "party member almost full health",
        {
            NextAction("flash of light on party", ACTION_LIGHT_HEAL + 3)
        }
    )
);

    triggers.push_back(
        new TriggerNode(
        "beacon of light on main tank",
        {
            NextAction("beacon of light on main tank", ACTION_CRITICAL_HEAL + 7)
        }
    )
);

    triggers.push_back(
        new TriggerNode(
        "sacred shield on main tank",
        {
            NextAction("sacred shield on main tank", ACTION_CRITICAL_HEAL + 6)
        }
    )
);

    triggers.push_back(new TriggerNode("aura mastery", { NextAction("aura mastery", ACTION_CRITICAL_HEAL + 8) }));
    // PvP: guaranteed crit on the next Holy Shock / Holy Light for a partner about to die.
    triggers.push_back(new TriggerNode("divine favor emergency", { NextAction("divine favor", ACTION_CRITICAL_HEAL + 7) }));
    // PvP: Holy Shock nearly on cooldown, above the Holy Light for low health (ACTION_MEDIUM_HEAL + 5).
    triggers.push_back(new TriggerNode("holy shock pvp", { NextAction("holy shock on party", ACTION_MEDIUM_HEAL + 6) }));
    // PvP round 2: Hammer of Justice on the melee beating a hurt member in range (critical heals at 30+ go first).
    triggers.push_back(new TriggerNode("pvp hammer of justice peel",
                                       { NextAction("hammer of justice on pvp peel", ACTION_MEDIUM_HEAL + 9) }));
    // Caster comp fixes: Hammer of Justice on the melee running at the paladin, before it connects.
    triggers.push_back(
        new TriggerNode("pvp melee closing", { NextAction("hammer of justice on closing melee", 41.0f) }));
    triggers.push_back(new TriggerNode("beacon of light on pvp partner",
                                       { NextAction("beacon of light on pvp partner", ACTION_MEDIUM_HEAL + 8) }));
    triggers.push_back(new TriggerNode("sacred shield on pvp target",
                                       { NextAction("sacred shield on pvp target", ACTION_MEDIUM_HEAL + 7) }));
}

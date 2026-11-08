/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DiscPriestStrategy.h"
#include "Playerbots.h"

DiscPriestStrategy::DiscPriestStrategy(PlayerbotAI* botAI) : GenericPriestStrategy(botAI)
{
    // No custom ActionNodeFactory needed
}

std::vector<NextAction> DiscPriestStrategy::getDefaultActions()
{
    return {
        NextAction("shoot", ACTION_DEFAULT)
    };
}

void DiscPriestStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    GenericPriestStrategy::InitTriggers(triggers);

    triggers.push_back(
        new TriggerNode(
            "group heal setting",
            {
                NextAction("prayer of mending on party", ACTION_MEDIUM_HEAL + 8),
                NextAction("power word: shield on not full", ACTION_MEDIUM_HEAL + 7)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "medium group heal setting",
            {
                NextAction("divine hymn", ACTION_CRITICAL_HEAL + 7),
                NextAction("prayer of mending on party", ACTION_CRITICAL_HEAL + 6),
                NextAction("power word: shield on not full", ACTION_CRITICAL_HEAL + 5),
                NextAction("prayer of healing on party", ACTION_CRITICAL_HEAL + 4)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "party member critical health",
            {
                NextAction("power word: shield on party", ACTION_CRITICAL_HEAL + 5),
                NextAction("penance on party", ACTION_CRITICAL_HEAL + 4),
                NextAction("prayer of mending on party", ACTION_CRITICAL_HEAL + 3),
                NextAction("flash heal on party", ACTION_CRITICAL_HEAL + 2)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "party member low health",
            {
                NextAction("power word: shield on party", ACTION_MEDIUM_HEAL + 4),
                NextAction("prayer of mending on party", ACTION_MEDIUM_HEAL + 3),
                NextAction("penance on party", ACTION_MEDIUM_HEAL + 2),
                NextAction("flash heal on party", ACTION_MEDIUM_HEAL + 0)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "party member medium health",
            {
                NextAction("power word: shield on party", ACTION_LIGHT_HEAL + 9),
                NextAction("prayer of mending on party", ACTION_LIGHT_HEAL + 7),
                NextAction("penance on party", ACTION_LIGHT_HEAL + 6),
                NextAction("flash heal on party", ACTION_LIGHT_HEAL + 5)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "party member almost full health",
            {
                NextAction("power word: shield on party", ACTION_LIGHT_HEAL + 3),
                NextAction("prayer of mending on party", ACTION_LIGHT_HEAL + 2),
                NextAction("renew on party", ACTION_LIGHT_HEAL + 1)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "party member to heal out of spell range",
            {
                NextAction("reach party member to heal", ACTION_CRITICAL_HEAL + 10)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "critical health", {
                NextAction("pain suppression", ACTION_EMERGENCY + 1)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "protect party member",
            {
                NextAction("pain suppression on party", ACTION_EMERGENCY)
            }
        )
    );

    // PvP only: shield whoever the enemy players are hitting before the damage lands (Weakened Soul aware).
    triggers.push_back(new TriggerNode("pvp shield pressured member",
                                       { NextAction("power word: shield on pressured", ACTION_MEDIUM_HEAL + 6) }));
    // PvP round 2: Inner Focus right before the emergency heal on a member below 35% (free, higher crit).
    triggers.push_back(new TriggerNode("pvp inner focus emergency", { NextAction("inner focus", ACTION_CRITICAL_HEAL + 9) }));
    // v48: Flash Heal between the instants on a member below 70% (shield / Weakened Soul on it, Penance on cooldown),
    // above the PvP healer flee (ACTION_MEDIUM_HEAL + 0.5) that buried every Flash Heal node.
    // v52: the PvP action stops the flee / regroup movement that made every cast-time heal impossible (a moving bot
    // only casts instants), and the trigger fires from 80% (was 70%) or while Penance cannot be channelled (moving).
    triggers.push_back(
        new TriggerNode("pvp disc flash heal", { NextAction("pvp disc flash heal", ACTION_CRITICAL_HEAL + 1) }));
    // v52: Pain Suppression on the priest itself under enemy players below 45% (two aiming at it: 60%).
    triggers.push_back(
        new TriggerNode("pvp pain suppression self", { NextAction("pain suppression", ACTION_EMERGENCY + 2) }));
    // v54: a melee on the priest (v52 bench vs Arms: died at 98.7% partner HP, 9.75 offensive Dispel Magic a match,
    // Renew 0.75, Prayer of Mending 3): stand and heal itself - shield, Penance, (Flash Heal 31), Prayer of Mending,
    // Renew - above the offensive dispel (18), the healer flee (20.5) and the party heals below critical.
    triggers.push_back(new TriggerNode("pvp disc self pressure",
                                       {
                                           NextAction("pvp disc self shield", ACTION_CRITICAL_HEAL + 3.5f),
                                           NextAction("pvp disc self penance", ACTION_CRITICAL_HEAL + 3.0f),
                                           NextAction("pvp disc self mending", ACTION_CRITICAL_HEAL + 0.8f),
                                           NextAction("pvp disc self renew", ACTION_CRITICAL_HEAL + 0.5f)
                                       }));
    // PvP round 2: Power Infusion on the caster partner while it bursts a low enemy player (critical heals first).
    triggers.push_back(new TriggerNode("pvp power infusion",
                                       { NextAction("power infusion on pvp partner", ACTION_MEDIUM_HEAL + 9) }));
}

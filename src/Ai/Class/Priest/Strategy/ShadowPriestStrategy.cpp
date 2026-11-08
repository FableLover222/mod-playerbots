/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ShadowPriestStrategy.h"
#include "Playerbots.h"
#include "ShadowPriestStrategyActionNodeFactory.h"

ShadowPriestStrategy::ShadowPriestStrategy(PlayerbotAI* botAI) : GenericPriestStrategy(botAI)
{
    actionNodeFactories.Add(new ShadowPriestStrategyActionNodeFactory());
}

std::vector<NextAction> ShadowPriestStrategy::getDefaultActions()
{
    return {
        NextAction("mind blast", ACTION_DEFAULT + 0.3f),
        NextAction("mind flay", ACTION_DEFAULT + 0.2f),
        NextAction("shadow word: death", ACTION_DEFAULT + 0.1f), // cast during movement
        NextAction("shoot", ACTION_DEFAULT)
    };
}

void ShadowPriestStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    GenericPriestStrategy::InitTriggers(triggers);

    triggers.push_back(
        new TriggerNode(
            "shadowform",
            {
                NextAction("shadowform", ACTION_HIGH)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "low mana",
            {
                NextAction("dispersion", ACTION_HIGH + 5)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "critical health",
            {
                NextAction("dispersion", ACTION_HIGH + 5)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "silence",
            {
                NextAction("silence", ACTION_INTERRUPT + 1)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "silence on enemy healer",
            {
                NextAction("silence on enemy healer", ACTION_INTERRUPT)
            }
        )
    );

    // PvP only: Psychic Horror the melee beating on the priest; Dispersion when stunned/feared and hurt.
    triggers.push_back(new TriggerNode("pvp psychic horror", { NextAction("psychic horror on melee", ACTION_HIGH + 6) }));
    // Caster comp fixes: Psychic Horror on the melee running at the priest (Scream first once it is inside 7 yd).
    triggers.push_back(new TriggerNode("pvp melee closing", { NextAction("psychic horror on closing melee", 40.5f) }));
    triggers.push_back(new TriggerNode("pvp dispersion controlled", { NextAction("dispersion", ACTION_EMERGENCY - 5) }));

    // v47 Icy Veins audit (PvP only, not legacy):
    // - Power Word: Shield on the member enemy players are hitting (Disc's finder, Weakened Soul aware).
    triggers.push_back(new TriggerNode("pvp shield pressured member",
                                       { NextAction("power word: shield on pressured", ACTION_HIGH + 4.5f) }));
    // - A member below 30% that no healer of ours can save: drop Shadowform, Flash Heal.
    triggers.push_back(new TriggerNode("pvp shadow emergency heal",
                                       { NextAction("remove shadowform", ACTION_CRITICAL_HEAL + 2),
                                         NextAction("flash heal on pvp critical", ACTION_CRITICAL_HEAL + 1) }));
    // - Planned lockout of the enemy healer while our kill target is below 35%: Silence, then Psychic Horror.
    triggers.push_back(new TriggerNode("pvp healer lockout silence",
                                       { NextAction("silence on pvp lockout healer", ACTION_INTERRUPT - 0.5f) }));
    triggers.push_back(new TriggerNode("pvp healer lockout psychic horror",
                                       { NextAction("psychic horror on pvp lockout healer", ACTION_INTERRUPT - 1) }));
    // - Shadow Word: Death 0.1-0.8 s before a Polymorph / Fear / Hex lands: the 1 s backlash tick breaks it.
    triggers.push_back(new TriggerNode("pvp shadow word death cc break",
                                       { NextAction("shadow word: death cc break", ACTION_EMERGENCY - 2) }));
    // - Improved Shadowform: Fade off a snare / root with a melee on the priest.
    triggers.push_back(new TriggerNode("pvp fade snare", { NextAction("fade snare", ACTION_MOVE + 6) }));
}

void ShadowPriestAoeStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "shadow word: pain on attacker",
            {
                NextAction("shadow word: pain on attacker", ACTION_NORMAL + 5)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "vampiric touch on attacker",
            {
                NextAction("vampiric touch on attacker", ACTION_NORMAL + 4)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "mind sear channel check",
            {
                NextAction("cancel channel", ACTION_HIGH + 5)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "medium aoe",
            {
                NextAction("mind sear", ACTION_HIGH + 4)
            }
        )
    );
}

void ShadowPriestDebuffStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "vampiric touch",
            {
                NextAction("vampiric touch", ACTION_HIGH + 3)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "devouring plague",
            {
                NextAction("devouring plague", ACTION_HIGH + 2)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "shadow word: pain",
            {
                NextAction("shadow word: pain", ACTION_HIGH + 1)
            }
        )
    );
}

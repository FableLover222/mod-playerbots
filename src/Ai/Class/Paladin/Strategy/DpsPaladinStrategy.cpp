/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DpsPaladinStrategy.h"
#include "Playerbots.h"
#include "Strategy.h"

class DpsPaladinStrategyActionNodeFactory : public NamedObjectFactory<ActionNode>
{
public:
    DpsPaladinStrategyActionNodeFactory()
    {
        creators["sanctity aura"] = &sanctity_aura;
        creators["retribution aura"] = &retribution_aura;
        creators["repentance"] = &repentance;
        creators["repentance on enemy healer"] = &repentance_on_enemy_healer;
        creators["repentance on snare target"] = &repentance_on_snare_target;
        creators["repentance of shield"] = &repentance_or_shield;
    }

private:
    static ActionNode* repentance([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode(
            "repentance",
            /*P*/ {},
            /*A*/ { NextAction("hammer of justice") },
            /*C*/ {}
        );
    }

    static ActionNode* repentance_on_enemy_healer([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode(
            "repentance on enemy healer",
            /*P*/ {},
            /*A*/ { NextAction("hammer of justice on enemy healer") },
            /*C*/ {}
        );
    }

    static ActionNode* repentance_on_snare_target([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode(
            "repentance on snare target",
            /*P*/ {},
            /*A*/ { NextAction("hammer of justice on snare target") },
            /*C*/ {}
        );
    }

    static ActionNode* sanctity_aura([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode(
            "sanctity aura",
            /*P*/ {},
            /*A*/ { NextAction("retribution aura") },
            /*C*/ {}
        );
    }

    static ActionNode* retribution_aura([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode(
            "retribution aura",
            /*P*/ {},
            /*A*/ { NextAction("devotion aura") },
            /*C*/ {}
        );
    }

    static ActionNode* repentance_or_shield([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode(
            "repentance",
            /*P*/ {},
            /*A*/ { NextAction("divine shield") },
            /*C*/ {}
        );
    }
};

DpsPaladinStrategy::DpsPaladinStrategy(PlayerbotAI* botAI) : GenericPaladinStrategy(botAI)
{
    actionNodeFactories.Add(new DpsPaladinStrategyActionNodeFactory());
}

std::vector<NextAction> DpsPaladinStrategy::getDefaultActions()
{
    return {
        NextAction("hammer of wrath", ACTION_DEFAULT + 0.6f),
        NextAction("judgement of wisdom", ACTION_DEFAULT + 0.5f),
        NextAction("crusader strike", ACTION_DEFAULT + 0.4f),
        NextAction("divine storm", ACTION_DEFAULT + 0.3f),
        NextAction("consecration", ACTION_DEFAULT + 0.1f),
        NextAction("melee", ACTION_DEFAULT)
    };
}

void DpsPaladinStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    GenericPaladinStrategy::InitTriggers(triggers);

    triggers.push_back(
        new TriggerNode(
            "art of war",
            {
                NextAction("exorcism", ACTION_DEFAULT + 0.2f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "seal",
            {
                NextAction("seal of corruption", ACTION_HIGH)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "low mana",
            {
                NextAction("seal of wisdom", ACTION_HIGH + 5)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "ret avenging wrath",
            {
                NextAction("avenging wrath", ACTION_HIGH + 2)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "medium aoe",
            {
                NextAction("divine storm", ACTION_HIGH + 4),
                NextAction("consecration", ACTION_HIGH + 3)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "enemy out of melee",
            {
                NextAction("reach melee", ACTION_HIGH + 1)
            }
        )
    );

    // PvP only (the triggers check IsInPvpCombat).
    // Art of War proc spent on an instant Flash of Light when the paladin or a partner is low; else Exorcism above.
    triggers.push_back(new TriggerNode("art of war heal", { NextAction("flash of light on party", ACTION_HIGH + 6) }));
    triggers.push_back(new TriggerNode("sacred shield on self", { NextAction("sacred shield on self", ACTION_HIGH + 1) }));
    // Above the "seal" trigger (Seal of Corruption, ACTION_HIGH), below "low mana" Seal of Wisdom (ACTION_HIGH + 5).
    triggers.push_back(
        new TriggerNode("seal of righteousness pvp", { NextAction("seal of righteousness", ACTION_HIGH + 2) }));
    // Below Hammer of Justice on the healer (ACTION_INTERRUPT): Repentance when HoJ is on cooldown.
    triggers.push_back(new TriggerNode("repentance on enemy healer pvp",
                                       { NextAction("repentance on enemy healer", ACTION_INTERRUPT - 1) }));

    // PvP round 2: Hammer of Wrath execute (30 yd, instant) ahead of the melee rotation; an Art of War proc spent on
    // Exorcism right away, also while chasing (above "reach melee", ACTION_HIGH + 1). "ret avenging wrath" above
    // waits for melee reach in PvP.
    triggers.push_back(new TriggerNode("pvp hammer of wrath", { NextAction("hammer of wrath", ACTION_HIGH + 5) }));
    triggers.push_back(new TriggerNode("pvp art of war exorcism", { NextAction("exorcism", ACTION_HIGH + 1.5f) }));

    // Crowd control (bench 2026-11-11: 0 Hammer of Justice / Repentance in arenas and duels).
    // PvE + PvP: Repentance (talent, 20 yd) stops a cast Hammer of Justice cannot reach or is on cooldown for; in PvP
    // never on the current target.
    triggers.push_back(
        new TriggerNode("repentance interrupt", { NextAction("repentance on interrupt target", ACTION_INTERRUPT - 1) }));
    // PvP: Repentance on a second target - the enemy healer in our burst window, or a melee on us / a partner under 50%.
    triggers.push_back(
        new TriggerNode("pvp repentance healer", { NextAction("repentance on pvp healer", ACTION_HIGH + 3) }));
    triggers.push_back(
        new TriggerNode("pvp repentance peel", { NextAction("repentance on pvp peel", ACTION_HIGH + 3.5f) }));
    // PvP: Hammer of Justice on the target as a burst / defensive stun (above Hammer of Wrath, ACTION_HIGH + 5).
    triggers.push_back(
        new TriggerNode("pvp hammer of justice stun", { NextAction("hammer of justice stun", ACTION_HIGH + 5.5f) }));
}

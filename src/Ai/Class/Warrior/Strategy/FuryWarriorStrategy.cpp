/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FuryWarriorStrategy.h"

class FuryWarriorStrategyActionNodeFactory : public NamedObjectFactory<ActionNode>
{
public:
    FuryWarriorStrategyActionNodeFactory()
    {
        creators["charge"] = &charge;
        creators["intercept"] = &intercept;
        creators["piercing howl"] = &piercing_howl;
        creators["pummel"] = &pummel;
    }

private:
    static ActionNode* charge(PlayerbotAI* /*botAI*/)
    {
        return new ActionNode(
            "charge",
            /*P*/ {},
            /*A*/ { NextAction("intercept" )},
            /*C*/ {}
        );
    }

    static ActionNode* intercept(PlayerbotAI* /*botAI*/)
    {
        return new ActionNode(
            "intercept",
            /*P*/ {},
            /*A*/ { NextAction("reach melee" )},
            /*C*/ {}
        );
    }

    static ActionNode* piercing_howl(PlayerbotAI* /*botAI*/)
    {
        return new ActionNode(
            "piercing howl",
            /*P*/ {},
            /*A*/ { NextAction("hamstring" )},
            /*C*/ {}
        );
    }

    static ActionNode* pummel(PlayerbotAI* /*botAI*/)
    {
        return new ActionNode(
            "pummel",
            /*P*/ {},
            /*A*/ { NextAction("intercept" )},
            /*C*/ {}
        );
    }
};

FuryWarriorStrategy::FuryWarriorStrategy(PlayerbotAI* botAI) : GenericWarriorStrategy(botAI)
{
    actionNodeFactories.Add(new FuryWarriorStrategyActionNodeFactory());
}

std::vector<NextAction> FuryWarriorStrategy::getDefaultActions()
{
    return {
        NextAction("bloodthirst", ACTION_DEFAULT + 0.5f),
        NextAction("whirlwind", ACTION_DEFAULT + 0.4f),
        NextAction("sunder armor", ACTION_DEFAULT + 0.3f),
        NextAction("execute", ACTION_DEFAULT + 0.2f),
        NextAction("melee", ACTION_DEFAULT)
    };
}

void FuryWarriorStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    GenericWarriorStrategy::InitTriggers(triggers);

    triggers.push_back(
        new TriggerNode(
            "enemy out of melee",
            {
                NextAction("charge", ACTION_MOVE + 9)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "berserker stance", {
                NextAction("berserker stance", ACTION_HIGH + 9)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "battle shout",
            {
                NextAction("battle shout", ACTION_HIGH + 8)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "pummel on enemy healer",
            {
                NextAction("pummel on enemy healer", ACTION_INTERRUPT)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "pummel",
            {
                NextAction("pummel", ACTION_INTERRUPT)
            }
        )
    );
    // Out of Pummel range (8-25 yd): Intercept stuns and interrupts a casting enemy healer, else the casting current
    // target / another casting attacker (PvE + PvP). Berserker stance only (Fury lives there). Above the charge /
    // intercept gap closer ("enemy out of melee", ACTION_MOVE + 9), which otherwise took the cooldown first (bench2
    // dkret4: 0 interrupt intercepts in 32 duels); Pummel (melee, ACTION_INTERRUPT) never overlaps the 8-25 yd band.
    triggers.push_back(
        new TriggerNode(
            "intercept on enemy healer",
            {
                NextAction("intercept on casting healer", ACTION_INTERRUPT + 0.5f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "intercept",
            {
                NextAction("intercept on interrupt target", ACTION_INTERRUPT + 0.4f)
            }
        )
    );
    // Fury had no snare at all (the piercing howl -> hamstring node existed but no trigger used it).
    triggers.push_back(
        new TriggerNode(
            "hamstring",
            {
                NextAction("piercing howl", ACTION_HIGH)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "victory rush",
            {
                NextAction("victory rush", ACTION_INTERRUPT)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "bloodthirst",
            {
                NextAction("bloodthirst", ACTION_HIGH + 7)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "whirlwind",
            {
                NextAction("whirlwind", ACTION_HIGH + 6)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "instant slam",
            {
                NextAction("slam", ACTION_HIGH + 5)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "bloodrage",
            {
                NextAction("bloodrage", ACTION_HIGH + 2)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "medium rage available",
            {
                NextAction("heroic strike", ACTION_DEFAULT + 0.1f)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "death wish",
            {
                NextAction("death wish", ACTION_HIGH)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "recklessness",
            {
                NextAction("recklessness", ACTION_HIGH)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "critical health",
            {
                NextAction("enraged regeneration", ACTION_EMERGENCY)
            }
        )
    );

    // PvP only (the triggers check ai::pvp::IsInPvpCombat). Disarm dances to Defensive Stance and sits above the
    // "berserker stance" trigger (ACTION_HIGH + 9) so the swap is followed by the Disarm before the bot swaps back.
    triggers.push_back(new TriggerNode("pvp disarm", { NextAction("pvp disarm", ACTION_HIGH + 11) }));
    triggers.push_back(new TriggerNode("pvp hamstring", { NextAction("pvp hamstring", ACTION_HIGH + 8.5f) }));

    // PvP round 2: fear the enemy player training our healer / a hurt partner (never the kill target), slow a pack
    // of players around us.
    triggers.push_back(new TriggerNode("pvp intimidating shout peel",
                                       { NextAction("intimidating shout on peel", ACTION_INTERRUPT + 3) }));
    triggers.push_back(new TriggerNode("pvp piercing howl", { NextAction("pvp piercing howl", ACTION_HIGH + 8.6f) }));
}

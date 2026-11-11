/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SubtletyRogueStrategy.h"

#include "Playerbots.h"

class SubtletyRogueStrategyActionNodeFactory : public NamedObjectFactory<ActionNode>
{
public:
    SubtletyRogueStrategyActionNodeFactory()
    {
        creators["ambush"] = &ambush;
        creators["backstab"] = &backstab;
        creators["rupture"] = &rupture;
    }

private:
    // Ambush and Backstab need a dagger in the main hand and the target's back: Hemorrhage otherwise.
    static ActionNode* ambush([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode(
            "ambush",
            /*P*/ {},
            /*A*/ { NextAction("backstab") },
            /*C*/ {}
        );
    }

    static ActionNode* backstab([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode(
            "backstab",
            /*P*/ {},
            /*A*/ { NextAction("hemorrhage") },
            /*C*/ {}
        );
    }

    static ActionNode* rupture([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode(
            "rupture",
            /*P*/ {},
            /*A*/ { NextAction("eviscerate") },
            /*C*/ {}
        );
    }
};

SubtletyRogueStrategy::SubtletyRogueStrategy(PlayerbotAI* botAI) : GenericRogueStrategy(botAI)
{
    actionNodeFactories.Add(new SubtletyRogueStrategyActionNodeFactory());
}

std::vector<NextAction> SubtletyRogueStrategy::getDefaultActions()
{
    return {
        NextAction("melee", ACTION_DEFAULT)
    };
}

void SubtletyRogueStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    GenericRogueStrategy::InitTriggers(triggers);

    // Garrote from stealth as in the other two specs. Ambush is not here: in Shadow Dance it would beat the finishers
    // at 5 combo points ("pve stealth opener" opens with it from stealth, "pve shadow dance ambush" builds with it).
    triggers.push_back(new TriggerNode("high energy available", { NextAction("garrote", ACTION_HIGH + 7) }));
    triggers.push_back(new TriggerNode("slice and dice", { NextAction("slice and dice", ACTION_HIGH + 5) }));
    triggers.push_back(new TriggerNode("pve shadow dance", { NextAction("shadow dance", ACTION_HIGH + 4) }));
    triggers.push_back(new TriggerNode("expose armor", { NextAction("expose armor", ACTION_HIGH + 3) }));
    triggers.push_back(
        new TriggerNode("target with combo points almost dead", { NextAction("eviscerate", ACTION_HIGH + 2) }));
    triggers.push_back(
        new TriggerNode(
            "combo points 5 available",
            {
                NextAction("rupture", ACTION_HIGH + 1),
                NextAction("eviscerate", ACTION_HIGH)
            }
        )
    );

    // Builders: Ambush inside Shadow Dance, keep the Hemorrhage debuff, then Backstab (-> Hemorrhage) at 60 energy.
    triggers.push_back(new TriggerNode("pve shadow dance ambush", { NextAction("ambush", ACTION_NORMAL + 5) }));
    triggers.push_back(new TriggerNode("pve hemorrhage", { NextAction("hemorrhage", ACTION_NORMAL + 4) }));
    triggers.push_back(new TriggerNode("high energy available", { NextAction("backstab", ACTION_NORMAL + 3) }));
}

/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GenericRogueStrategy.h"
#include "Playerbots.h"

class GenericRogueStrategyActionNodeFactory : public NamedObjectFactory<ActionNode>
{
public:
    GenericRogueStrategyActionNodeFactory()
    {
        creators["use deadly poison on off hand"] = &use_deadly_poison_on_off_hand;
        creators["kick"] = &kick;
    }

private:
    static ActionNode* use_deadly_poison_on_off_hand([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode(
            "use deadly poison on off hand",
            /*P*/ {},
            /*A*/ { NextAction("use instant poison on off hand") },
            /*C*/ {}
        );
    }
    static ActionNode* kick([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode(
            "kick",
            /*P*/ {},
            /*A*/ { NextAction("kidney shot") },
            /*C*/ {}
        );
    }
};

GenericRogueStrategy::GenericRogueStrategy(PlayerbotAI* botAI) : CombatStrategy(botAI)
{
    actionNodeFactories.Add(new GenericRogueStrategyActionNodeFactory());
}

void GenericRogueStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    CombatStrategy::InitTriggers(triggers);

    triggers.push_back(
        new TriggerNode(
            "main hand weapon no enchant",
            {
                NextAction("use instant poison on main hand", ACTION_HIGH + 6)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "off hand weapon no enchant",
            {
                NextAction("use deadly poison on off hand", ACTION_HIGH + 5.5f)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "kick",
            {
                NextAction("kick", ACTION_INTERRUPT + 2)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "kick on enemy healer",
            {
                NextAction("kick on enemy healer", ACTION_INTERRUPT + 1)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "low health",
            {
                NextAction("evasion", ACTION_HIGH + 9),
                NextAction("feint", ACTION_HIGH + 8)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "critical health",
            {
                NextAction("cloak of shadows", ACTION_HIGH + 7)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "low tank threat",
            {
                NextAction("tricks of the trade on main tank", ACTION_HIGH + 7)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "medium threat",
            {
                NextAction("vanish", ACTION_HIGH)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "enemy out of melee",
            {
                NextAction("stealth", ACTION_HIGH + 3),
                NextAction("sprint", ACTION_HIGH + 2),
                NextAction("reach melee", ACTION_HIGH + 1)
            }
        )
    );

    // PvP only (the triggers check ai::pvp::IsInPvpCombat). Kidney Shot, Blind and Gouge on the healer are
    // mod-bot-tactics' "bt pvp" (kill-window stun / CC chain / healer CC) and are not duplicated here.
    triggers.push_back(new TriggerNode("pvp cloak of shadows", { NextAction("cloak of shadows", ACTION_EMERGENCY) }));
    triggers.push_back(new TriggerNode("pvp evasion", { NextAction("evasion", ACTION_INTERRUPT + 3) }));
    triggers.push_back(new TriggerNode("pvp shadowstep", { NextAction("shadowstep", ACTION_MOVE + 5) }));
    triggers.push_back(new TriggerNode("pvp shadow dance", { NextAction("shadow dance", ACTION_HIGH + 9.5f) }));
    triggers.push_back(new TriggerNode("pvp dismantle", { NextAction("dismantle", ACTION_HIGH + 9) }));
    // Above Garrote / Ambush (ACTION_HIGH + 7 / + 6): a player is opened on with the stun.
    triggers.push_back(new TriggerNode("pvp opener", { NextAction("cheap shot", ACTION_HIGH + 8) }));
    triggers.push_back(new TriggerNode("pvp preparation", { NextAction("preparation", ACTION_HIGH + 1) }));

    // PvP round 2. Subtlety (knows Hemorrhage) builds with Hemorrhage over Mutilate/Backstab (ACTION_NORMAL + 3);
    // Premeditation then Cheap Shot (pvp opener, + 8), Ambush once the player is stunned in Shadow Dance; Rupture a
    // restealther / healthy target above Cold Blood + Envenom/Eviscerate (+ 6 / + 5); defensive Vanish below Cloak.
    triggers.push_back(new TriggerNode("pvp vanish", { NextAction("vanish", ACTION_EMERGENCY - 1) }));
    triggers.push_back(new TriggerNode("pvp ambush", { NextAction("ambush", ACTION_HIGH + 8.4f) }));
    triggers.push_back(new TriggerNode("pvp premeditation", { NextAction("premeditation", ACTION_HIGH + 8.2f) }));
    triggers.push_back(new TriggerNode("pvp rupture", { NextAction("rupture", ACTION_HIGH + 6.5f) }));
    triggers.push_back(new TriggerNode("pvp hemorrhage", { NextAction("hemorrhage", ACTION_NORMAL + 4) }));

    // PvP round 4 (TuanHA routine ideas). 5-point Kidney Shot above Rupture / finishers, below the stealth openers and
    // Ambush (it chains onto their stun). Gouge: interrupt with Kick down (below the Kick -> Kidney node) or peel.
    triggers.push_back(new TriggerNode("pvp kidney shot", { NextAction("kidney shot", ACTION_HIGH + 7.5f) }));
    triggers.push_back(new TriggerNode("pvp gouge", { NextAction("gouge on pvp target", ACTION_INTERRUPT + 0.5f) }));

    // PvP CC from the shared finder (PvpCcTarget.h): Blind the enemy melee killing a member below 40%, Blind the enemy
    // healer during our burst window (kill target under 50% / stunned, or a burst cooldown up), Sap from stealth (after
    // Vanish) on the healer or a stealthed enemy in reach.
    triggers.push_back(new TriggerNode("pvp blind peel", { NextAction("blind on pvp peel", ACTION_INTERRUPT + 1.0f) }));
    triggers.push_back(new TriggerNode("pvp sap", { NextAction("sap on pvp target", ACTION_INTERRUPT + 0.8f) }));
    triggers.push_back(new TriggerNode("pvp blind healer", { NextAction("blind on pvp healer", ACTION_HIGH + 9.2f) }));

    // PvE stealth (RoguePveStealth.h; creature targets out of BG / arena / PvP combat only, so never beside the PvP
    // nodes above). Stealth on the way in above Sprint / "reach melee"; from Stealth: Sap a second mob of the pull
    // (solo), Shadowstep, Premeditation, then the opener. The hold sits below "set behind" (ACTION_MOVE + 7) and above
    // the builders and the "high energy" Garrote / Ambush (+ 7 / + 6): it keeps them from breaking Stealth while the
    // rogue waits for the tank's aggro or walks behind the target.
    triggers.push_back(new TriggerNode("pve stealth approach", { NextAction("pve stealth", ACTION_HIGH + 3.5f) }));
    triggers.push_back(new TriggerNode("pve sap", { NextAction("pve sap", ACTION_HIGH + 9.0f) }));
    triggers.push_back(new TriggerNode("pve shadowstep", { NextAction("shadowstep", ACTION_HIGH + 8.4f) }));
    triggers.push_back(new TriggerNode("pve premeditation", { NextAction("premeditation", ACTION_HIGH + 8.2f) }));
    triggers.push_back(new TriggerNode("pve stealth opener", { NextAction("pve stealth opener", ACTION_HIGH + 8.0f) }));
    triggers.push_back(new TriggerNode("pve stealth hold", { NextAction("pve stealth hold", ACTION_HIGH + 7.9f) }));
}

class StealthedRogueStrategyActionNodeFactory : public NamedObjectFactory<ActionNode>
{
public:
    StealthedRogueStrategyActionNodeFactory()
    {
        creators["ambush"] = &ambush;
        creators["sinister strike"] = &sinister_strike;
    }

private:
    static ActionNode* ambush([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode(
            "ambush",
            /*P*/ {},
            /*A*/ { NextAction("garrote") },
            /*C*/ {}
        );
    }

    static ActionNode* sinister_strike([[maybe_unused]] PlayerbotAI* botAI)
    {
        return new ActionNode(
            "sinister strike",
            /*P*/ {},
            /*A*/ { NextAction("cheap shot") },
            /*C*/ {}
        );
    }
};

StealthedRogueStrategy::StealthedRogueStrategy(PlayerbotAI* botAI) : Strategy(botAI)
{
    actionNodeFactories.Add(new StealthedRogueStrategyActionNodeFactory());
}

std::vector<NextAction> StealthedRogueStrategy::getDefaultActions()
{
    return {
        NextAction("ambush", ACTION_NORMAL + 4),
        NextAction("backstab", ACTION_NORMAL + 3),
        NextAction("cheap shot", ACTION_NORMAL + 2),
        NextAction("sinister strike", ACTION_NORMAL + 1),
        NextAction("melee", ACTION_NORMAL)
    };
}

void StealthedRogueStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "combo points 5 available",
            {
                NextAction("eviscerate", ACTION_HIGH)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "kick",
            {
                NextAction("cheap shot", ACTION_INTERRUPT)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "kick on enemy healer",
            {
                NextAction("cheap shot", ACTION_INTERRUPT)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "behind target",
            {
                NextAction("ambush", ACTION_HIGH)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "not behind target",
            {
                NextAction("cheap shot", ACTION_HIGH)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "enemy flagcarrier near",
            {
                NextAction("sprint", ACTION_EMERGENCY + 1)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "unstealth",
            {
                NextAction("unstealth", ACTION_NORMAL)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "no stealth",
            {
                NextAction("check stealth", ACTION_EMERGENCY)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "sprint",
            {
                NextAction("sprint", ACTION_INTERRUPT)
            }
        )
    );
}

void StealthStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "stealth",
            {
                NextAction("stealth", ACTION_INTERRUPT)
            }
        )
    );
}

void RogueAoeStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "light aoe",
            {
                NextAction("blade flurry", ACTION_HIGH + 4)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "medium aoe",
            {
                NextAction("fan of knives", ACTION_NORMAL + 5)
            }
        )
    );
}

void RogueBoostStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "adrenaline rush",
            {
                NextAction("adrenaline rush", ACTION_HIGH + 2)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "blade flurry",
            {
                NextAction("blade flurry", ACTION_HIGH + 4)
            }
        )
    );
}

void RogueCcStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "sap",
            {
                NextAction("stealth", ACTION_INTERRUPT),
                NextAction("sap", ACTION_INTERRUPT)
            }
        )
    );
}

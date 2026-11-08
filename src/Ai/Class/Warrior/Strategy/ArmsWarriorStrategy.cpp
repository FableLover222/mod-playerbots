/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ArmsWarriorStrategy.h"

class ArmsWarriorStrategyActionNodeFactory : public NamedObjectFactory<ActionNode>
{
public:
    ArmsWarriorStrategyActionNodeFactory()
    {
        creators["charge"] = &charge;
        creators["death wish"] = &death_wish;
        creators["piercing howl"] = &piercing_howl;
        creators["mocking blow"] = &mocking_blow;
        creators["heroic strike"] = &heroic_strike;
    }

private:
    static ActionNode* charge(PlayerbotAI* /*botAI*/)
    {
        return new ActionNode(
            "charge",
            /*P*/ {},
            /*A*/ { NextAction("reach melee") },
            /*C*/ {}
        );
    }

    static ActionNode* death_wish(PlayerbotAI* /*botAI*/)
    {
        return new ActionNode(
            "death wish",
            /*P*/ {},
            /*A*/ { NextAction("bloodrage") },
            /*C*/ {}
        );
    }

    static ActionNode* piercing_howl(PlayerbotAI* /*botAI*/)
    {
        return new ActionNode(
            "piercing howl",
            /*P*/ {},
            // Straight to Hamstring: Mocking Blow (a taunt, no snare) used to be tried first and wasted the snare GCD.
            /*A*/ { NextAction("hamstring") },
            /*C*/ {}
        );
    }

    static ActionNode* mocking_blow(PlayerbotAI* /*botAI*/)
    {
        return new ActionNode(
            "mocking blow",
            /*P*/ {},
            /*A*/ { NextAction("hamstring") },
            /*C*/ {}
        );
    }

    static ActionNode* heroic_strike(PlayerbotAI* /*botAI*/)
    {
        return new ActionNode(
            "heroic strike",
            /*P*/ {},
            /*A*/ { NextAction("melee") },
            /*C*/ {}
        );
    }
};

ArmsWarriorStrategy::ArmsWarriorStrategy(PlayerbotAI* botAI) : GenericWarriorStrategy(botAI)
{
    actionNodeFactories.Add(new ArmsWarriorStrategyActionNodeFactory());
}

std::vector<NextAction> ArmsWarriorStrategy::getDefaultActions()
{
    return {
        NextAction("bladestorm", ACTION_DEFAULT + 0.2f),
        NextAction("mortal strike", ACTION_DEFAULT + 0.1f),
        NextAction("sunder armor", ACTION_DEFAULT + 0.05f),
        NextAction("melee", ACTION_DEFAULT)
    };
}
void ArmsWarriorStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    GenericWarriorStrategy::InitTriggers(triggers);

    triggers.push_back(
        new TriggerNode(
            "enemy out of melee",
            {
                NextAction("charge", ACTION_MOVE + 10)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "battle stance",
            {
                NextAction("battle stance", ACTION_HIGH + 10)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "battle shout",
            {
                NextAction("battle shout", ACTION_HIGH + 9)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "rend",
            {
                NextAction("rend", ACTION_HIGH + 8)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "rend on attacker",
            {
                NextAction("rend on attacker", ACTION_HIGH + 8)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "mortal strike",
            {
                NextAction("mortal strike", ACTION_HIGH + 3)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "target critical health",
            {
                NextAction("execute", ACTION_HIGH + 5)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "sudden death",
            {
                NextAction("execute", ACTION_HIGH + 5)
            }
        )
    );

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
            "overpower",
            {
                NextAction("overpower", ACTION_HIGH + 4)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "taste for blood",
            {
                NextAction("overpower", ACTION_HIGH + 4)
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
            "high rage available",
            {
                NextAction("heroic strike", ACTION_HIGH),
                NextAction("slam", ACTION_HIGH + 1)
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
            "death wish",
            {
                NextAction("death wish", ACTION_HIGH + 2)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "critical health",
            {
                NextAction("intimidating shout", ACTION_EMERGENCY)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "medium health",
            {
                NextAction("enraged regeneration", ACTION_EMERGENCY)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "almost full health",
            {
                NextAction("retaliation", ACTION_EMERGENCY + 1)
            }
        )
    );

    triggers.push_back(
        new TriggerNode(
            "shattering throw trigger",
            {
                NextAction("shattering throw", ACTION_INTERRUPT + 1)
            }
        )
    );

    // PvP only (the triggers check ai::pvp::IsInPvpCombat). Battle Stance stays home (the WotLK Arms PvP stance):
    // every swap dumps rage, and telemetry showed ~30 swaps per arena match. The only stance dance kept is Pummel
    // (Berserker Stance) on a healer casting a heal, which carries the stance as a prerequisite and sits above the
    // "battle stance" trigger (ACTION_HIGH + 10) so the swap is followed by the kick before the bot swaps back.
    // Intercept (Berserker) and Disarm (Defensive) no longer pull Arms out of Battle Stance.
    triggers.push_back(new TriggerNode("pvp pummel", { NextAction("pvp pummel", ACTION_INTERRUPT + 2) }));
    triggers.push_back(new TriggerNode("pvp pummel on enemy healer",
                                       { NextAction("pvp pummel on enemy healer", ACTION_INTERRUPT + 1) }));
    // Above Rend (ACTION_HIGH + 8): a kiting target escapes before the bleed matters.
    triggers.push_back(new TriggerNode("pvp hamstring", { NextAction("pvp hamstring", ACTION_HIGH + 8.5f) }));

    // PvP round 2: fear the enemy player training our healer / a hurt partner (never the kill target), slow a pack
    // of players around us, reflect a spell about to land when a shield is equipped.
    triggers.push_back(new TriggerNode("pvp intimidating shout peel",
                                       { NextAction("intimidating shout on peel", ACTION_INTERRUPT + 3) }));
    // Low priority (round 4): a pack slow after the kill-target GCDs (Mortal Strike is ACTION_HIGH + 3).
    triggers.push_back(new TriggerNode("pvp piercing howl", { NextAction("pvp piercing howl", ACTION_HIGH + 1) }));
    triggers.push_back(
        new TriggerNode("pvp spell reflection", { NextAction("spell reflection", ACTION_EMERGENCY + 2) }));

    // PvP round 4 (Warcraft Tavern Arms guide + bench telemetry; triggers are false for legacy-PvP bench bots and
    // whenever the action cannot go through). Slam is never hard-cast in PvP (CastSlamAction). Opener / upkeep:
    // Hamstring (ACTION_HIGH + 8.5, only without a snare or with one about to end) > Rend > Overpower > Execute >
    // Mortal Strike. Rend's own stock trigger needs an 8 s life-time estimate, which a healed player rarely meets.
    triggers.push_back(new TriggerNode("pvp rend", { NextAction("pvp rend", ACTION_HIGH + 7.5f) }));
    triggers.push_back(new TriggerNode("pvp overpower", { NextAction("overpower", ACTION_HIGH + 7) }));
    triggers.push_back(new TriggerNode("pvp retaliation", { NextAction("retaliation", ACTION_EMERGENCY + 1) }));
    // Fear, sap or incapacitate: Berserker Rage breaks it (the generic "fear sleep sap" node misses incapacitates).
    triggers.push_back(new TriggerNode("pvp berserker rage", { NextAction("berserker rage", ACTION_EMERGENCY + 3) }));

    // PvP round 5 (owner's Arms PvP rotation): control breakers (Berserker Rage, ACTION_EMERGENCY + 3) > defensives
    // (Spell Reflection, Retaliation, then potion / Stoneform) > Disarm on burst > Intercept > Intimidating Shout >
    // Hamstring > ... Disarm and Intercept carry their stance as a prerequisite and sit above the "battle stance"
    // trigger (ACTION_HIGH + 10), which swaps back afterwards. Victory Rush (stock "victory rush", ACTION_INTERRUPT)
    // and the rage-60 Heroic Strike dump (stock "high rage available", ACTION_HIGH) already exist; Blood Fury /
    // Berserking fire from the racials strategy's "generic boost" (true on a player target) and Gift of the Naaru at
    // medium health.
    triggers.push_back(
        new TriggerNode("pvp healing potion", { NextAction("pvp healing potion", ACTION_EMERGENCY + 0.5f) }));
    triggers.push_back(new TriggerNode("pvp stoneform", { NextAction("stoneform", ACTION_EMERGENCY + 0.4f) }));
    triggers.push_back(new TriggerNode("pvp disarm burst", { NextAction("pvp disarm burst", ACTION_INTERRUPT + 6) }));
    triggers.push_back(
        new TriggerNode("pvp intercept gap closer", { NextAction("pvp intercept", ACTION_INTERRUPT + 5) }));
    triggers.push_back(new TriggerNode("pvp intimidating shout low health",
                                       { NextAction("pvp intimidating shout self", ACTION_INTERRUPT + 4) }));
    // Off the GCD; rage under 20 means nothing better is castable anyway.
    triggers.push_back(new TriggerNode("pvp bloodrage", { NextAction("bloodrage", ACTION_HIGH + 2) }));
}

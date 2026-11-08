/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ElementalShamanStrategy.h"
#include "Playerbots.h"

ElementalShamanStrategy::ElementalShamanStrategy(PlayerbotAI* botAI) : GenericShamanStrategy(botAI)
{
    // No custom ActionNodeFactory needed
}

// ===== Default Actions =====
std::vector<NextAction> ElementalShamanStrategy::getDefaultActions()
{
    return {
        NextAction("lava burst", 5.2f),
        NextAction("lightning bolt", 5.0f)
    };
}

// ===== Trigger Initialization ===
void ElementalShamanStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    GenericShamanStrategy::InitTriggers(triggers);

    // PvP Hex from the shared finder: the enemy healer, else the melee on our healer / the shaman (DR, immunity,
    // team-control aware). Above the nukes, below interrupts and the defensive totems.
    triggers.push_back(new TriggerNode("pvp hex", { NextAction("hex on pvp cc", 31.0f) }));

    // Totem Triggers
    triggers.push_back(
        new TriggerNode(
            "call of the elements",
            {
                NextAction("call of the elements", 60.0f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "low health",
            {
                NextAction("stoneclaw totem", 40.0f)
            }
        )
    );

    // Cooldown Trigger
    triggers.push_back(
        new TriggerNode(
            "elemental mastery",
            {
                NextAction("elemental mastery", 29.0f)
            }
        )
    );

    // Damage Triggers
    triggers.push_back(
        new TriggerNode(
            "earth shock execute",
            {
                NextAction("earth shock", 5.5f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "flame shock",
            {
                NextAction("flame shock", 5.3f)
            }
        )
    );

    // Mana Triggers
    triggers.push_back(
        new TriggerNode(
            "water shield",
            {
                NextAction("water shield", 19.5f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "high mana",
            {
                NextAction("thunderstorm", 19.0f)
            }
        )
    );

    // Range Triggers
    triggers.push_back(
        new TriggerNode(
            "enemy is close",
            {
                NextAction("thunderstorm", 19.0f)
            }
        )
    );

    // PvP only (the finder checks ai::pvp::IsInPvpCombat): snare a melee on the bot, above Thunderstorm (19).
    triggers.push_back(new TriggerNode("pvp frost shock", { NextAction("frost shock on pvp melee", 20.0f) }));
    // PvP round 2: Earthbind Totem under a melee on the shaman (Frost Shock stays for the next one).
    triggers.push_back(new TriggerNode("pvp earthbind totem", { NextAction("earthbind totem", 20.5f) }));
    // Caster comp fixes: peel the melee running at the shaman before it connects (Earthbind under it, or Frost Shock).
    triggers.push_back(new TriggerNode("pvp melee closing", { NextAction("earthbind totem on closing melee", 41.0f),
                                                              NextAction("frost shock on closing melee", 40.5f) }));

    // v47 Icy Veins audit (PvP only, not legacy). Thunderstorm (19) only knocks back a melee within 10 yd (the action
    // gates it, the "high mana" node included); Elemental Mastery waits for Flame Shock + a ready Lava Burst and the
    // burst window, Frost Shock follows the instant Lava Burst; Lesser Healing Wave on itself with no melee on it.
    triggers.push_back(
        new TriggerNode("pvp elemental frost shock follow-up", { NextAction("frost shock on target", 5.6f) }));
    triggers.push_back(new TriggerNode("pvp elemental self heal", { NextAction("lesser healing wave", 24.0f) }));
}

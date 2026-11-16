/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RestoShamanStrategy.h"
#include "Playerbots.h"

RestoShamanStrategy::RestoShamanStrategy(PlayerbotAI* botAI) : GenericShamanStrategy(botAI)
{
    // No custom ActionNodeFactory needed
}

// ===== Trigger Initialization ===
void RestoShamanStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    GenericShamanStrategy::InitTriggers(triggers);

    // PvP Hex from the shared finder (healer, else the melee on our healer / the shaman), only while nobody in range
    // is below 60%: below every heal node.
    triggers.push_back(new TriggerNode("pvp resto hex", { NextAction("hex on pvp cc resto", 14.5f) }));

    // Totem Triggers
    triggers.push_back(new TriggerNode("call of the elements", { NextAction("call of the elements", 60.0f) }));
    triggers.push_back(new TriggerNode("low health", { NextAction("stoneclaw totem", 40.0f) }));
    triggers.push_back(new TriggerNode("medium mana", { NextAction("mana tide totem", ACTION_HIGH + 5) }));

    // Healing Triggers
    triggers.push_back(new TriggerNode("group heal setting", { NextAction("riptide on party", 27.0f),
                                                               NextAction("chain heal on party", 26.0f) }));

    triggers.push_back(new TriggerNode("party member critical health", { NextAction("riptide on party", 25.0f),
                                                                         NextAction("healing wave on party", 24.0f),
                                                                         NextAction("lesser healing wave on party", 23.0f) }));

    // Nature's Swiftness -> instant Healing Wave on a critical party member (same pattern as resto druid)
    triggers.push_back(new TriggerNode("party member critical health", { NextAction("nature's swiftness", 26.0f) }));
    triggers.push_back(new TriggerNode("nature's swiftness active", { NextAction("healing wave on party", 25.5f) }));
    // Tidal Force (talent; +60% crit on the next three heals) ahead of the low-health heals: never cast before
    // (unused-abilities audit 2026-11-17: no shaman code knew the spell).
    triggers.push_back(new TriggerNode("party member low health", { NextAction("tidal force", 19.5f) }));
    triggers.push_back(new TriggerNode("party member low health", { NextAction("riptide on party", 19.0f),
                                                                    NextAction("healing wave on party", 18.0f),
                                                                    NextAction("lesser healing wave on party", 17.0f) }));

    triggers.push_back(new TriggerNode("party member medium health", { NextAction("riptide on party", 16.0f),
                                                                       NextAction("healing wave on party", 15.0f),
                                                                       NextAction("lesser healing wave on party", 14.0f) }));

    triggers.push_back(new TriggerNode("party member almost full health", { NextAction("riptide on party", 12.0f),
                                                                            NextAction("lesser healing wave on party", 11.0f) }));

    triggers.push_back(new TriggerNode("earth shield on main tank", { NextAction("earth shield on main tank", ACTION_HIGH + 7) }));

    // Dispel Triggers
    triggers.push_back(new TriggerNode("party member cleanse spirit poison", { NextAction("cleanse spirit poison on party", ACTION_DISPEL + 2) }));
    triggers.push_back(new TriggerNode("party member cleanse spirit disease", { NextAction("cleanse spirit disease on party", ACTION_DISPEL + 2) }));
    triggers.push_back(new TriggerNode("party member cleanse spirit curse",{ NextAction("cleanse spirit curse on party", ACTION_DISPEL + 2) }));

    // Range/Mana Triggers
    triggers.push_back(new TriggerNode("enemy too close for spell", { NextAction("flee", ACTION_MOVE + 9) }));
    // PvP healer (not legacy): the node above stands down; flee below the critical / low heals, above the medium ones.
    triggers.push_back(new TriggerNode("pvp healer enemy too close", { NextAction("flee", 16.5f) }));
    triggers.push_back(new TriggerNode("party member to heal out of spell range", { NextAction("reach party member to heal", ACTION_CRITICAL_HEAL + 1) }));
    triggers.push_back(new TriggerNode("water shield", { NextAction("water shield", 19.5f) }));

    // PvP only (the finders check ai::pvp::IsInPvpCombat). No tank in arena: Earth Shield follows the enemy focus.
    triggers.push_back(
        new TriggerNode("pvp earth shield", { NextAction("earth shield on pvp target", ACTION_HIGH + 7) }));
    // Kite a melee on the bot: above the medium-health heals (16.x), below the low-health heals (19.x).
    triggers.push_back(new TriggerNode("pvp frost shock", { NextAction("frost shock on pvp melee", 17.5f) }));
    // PvP round 2: Earthbind Totem under a melee on the shaman (Frost Shock stays for the next one).
    triggers.push_back(new TriggerNode("pvp earthbind totem", { NextAction("earthbind totem", 18.0f) }));

    // Caster comp fixes (5v5 telemetry: 2.5 heals vs 6.7 Purges per match, first bot dead at a median 17 s).
    // Purge below the medium-health heals (the generic "purge" / "pvp purge" at 50 / 51 stand down for healers).
    triggers.push_back(new TriggerNode("pvp healer purge", { NextAction("purge on pvp target", 13.5f) }));
    // Peel the melee running at the shaman before it connects: Earthbind under it, else Frost Shock.
    triggers.push_back(new TriggerNode("pvp melee closing", { NextAction("earthbind totem on closing melee", 41.0f),
                                                              NextAction("frost shock on closing melee", 40.5f) }));
    // Focused and below 60%: Nature's Swiftness + Healing Wave on itself, then its own Earth Shield.
    triggers.push_back(new TriggerNode("pvp shaman focused swiftness", { NextAction("healing wave", 34.5f) }));
    triggers.push_back(new TriggerNode("pvp shaman focused", { NextAction("nature's swiftness", 34.0f) }));
    triggers.push_back(new TriggerNode("pvp shaman self earth shield", { NextAction("earth shield", 33.0f) }));
    // Mana Tide from 50% mana ("medium mana" waits for 40%), above the low-health heals.
    triggers.push_back(new TriggerNode("pvp mana tide", { NextAction("mana tide totem", 22.0f) }));
}

void ShamanHealerDpsStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // PvP (not legacy): the whole group (healer included) at 80%+ -> damage above the top-up heals.
    triggers.push_back(new TriggerNode("pvp healer offense", { NextAction("flame shock", 12.4f),
                                                               NextAction("earth shock", 12.3f),
                                                               NextAction("lightning bolt", 12.2f) }));

    triggers.push_back(new TriggerNode("healer should attack", { NextAction("flame shock", ACTION_DEFAULT + 0.2f),
                                                                 NextAction("lava burst", ACTION_DEFAULT + 0.1f),
                                                                 NextAction("lightning bolt", ACTION_DEFAULT) }));

    triggers.push_back( new TriggerNode("medium aoe and healer should attack", { NextAction("chain lightning", ACTION_DEFAULT + 0.3f) }));
}

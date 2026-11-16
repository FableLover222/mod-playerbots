/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GenericHunterNonCombatStrategy.h"
#include "Playerbots.h"

GenericHunterNonCombatStrategy::GenericHunterNonCombatStrategy(PlayerbotAI* botAI) : NonCombatStrategy(botAI)
{
    // No custom ActionNodeFactory needed
}

void GenericHunterNonCombatStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    NonCombatStrategy::InitTriggers(triggers);

    // Trueshot Aura (MM talent, +10% attack power, lasts until death): at 2.0 nearly every other non-combat action won
    // and most MM bots fought without it (unused-abilities audit 2026-11-17: 0 casts in 3224 MM duel bot-matches, the
    // aura saved on ~30% of the talented live hunters). Same band as the mage / warlock armors.
    triggers.push_back(new TriggerNode("trueshot aura", { NextAction("trueshot aura", 19.0f) }));
    triggers.push_back(new TriggerNode("often", { NextAction("apply stone", 1.0f),
                                                  NextAction("apply oil", 1.0f) }));
    triggers.push_back(new TriggerNode("low ammo", { NextAction("say::low ammo", ACTION_NORMAL) }));
    triggers.push_back(new TriggerNode("no track", { NextAction("track humanoids", ACTION_NORMAL) }));
    triggers.push_back(new TriggerNode("no ammo", { NextAction("equip upgrades packet action", ACTION_HIGH + 1) }));
    // PvP round 4: Feign Death drops the hunter out of combat; stand up here too (battleground / arena only).
    triggers.push_back(new TriggerNode("pvp feign death stand up", { NextAction("feign death stand up", 71.0f) }));
    // v55 (Jess guide, never for legacy bots): Aspect of the Viper between fights in a battleground / arena below 80%
    // mana with no enemy near; the Dragonhawk trigger keeps it to 95% there (or until combat).
    triggers.push_back(new TriggerNode("pvp viper between fights", { NextAction("aspect of the viper", ACTION_HIGH + 1) }));
}

void HunterPetStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("no pet", { NextAction("call pet", 60.0f) }));
    triggers.push_back(new TriggerNode("has pet", { NextAction("toggle pet spell", 60.0f) }));
    triggers.push_back(new TriggerNode("new pet", { NextAction("set pet stance", 60.0f) }));
    triggers.push_back(new TriggerNode("pet not happy", { NextAction("feed pet", 60.0f) }));
    triggers.push_back(new TriggerNode("hunters pet medium health", { NextAction("mend pet", 60.0f) }));
    triggers.push_back(new TriggerNode("hunters pet dead", { NextAction("revive pet", 60.0f) }));
}

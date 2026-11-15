/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RogueActions.h"
#include "ImbueAction.h"
#include "Event.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RoguePveStealth.h"
#include "RogueTriggers.h"

namespace
{
constexpr uint32 BG_WS_SPELL_WARSONG_FLAG = 23333;
constexpr uint32 BG_WS_SPELL_SILVERWING_FLAG = 23335;
constexpr uint32 BG_EY_NETHERSTORM_FLAG_SPELL = 34976;
constexpr uint32 SPELL_MASTER_POISONER_RANK_3 = 58410;
constexpr uint32 SPELL_STEALTH = 1784;
}

bool CastStealthAction::isUseful()
{
    // Already stealthed: recasting is pointless (and in combat the "enemy out of melee" trigger kept retrying it).
    if (bot->HasAura(SPELL_STEALTH))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");

    // PvE: "pve stealth" owns it (per-pull roll, range, no auto-attack into the opener; RoguePveStealth.h).
    if (ai::pve::rogue::IsPveContext(botAI, target))
        return false;

    if (target && bot->GetDistance(target) >= sPlayerbotAIConfig.SpellDistance)
        return false;
    return true;
}

bool CastStealthAction::isPossible()
{
    // do not use with WSG flag or EYE flag. CastBuffSpellAction::isPossible() adds the real can-cast check
    // (cooldown, not in combat); without it the action was "possible" in combat and failed every tick.
    return !bot->HasAura(BG_WS_SPELL_WARSONG_FLAG) && !bot->HasAura(BG_WS_SPELL_SILVERWING_FLAG) &&
           !bot->HasAura(BG_EY_NETHERSTORM_FLAG_SPELL) &&
           CastBuffSpellAction::isPossible();
}

bool UnstealthAction::Execute(Event /*event*/)
{
    botAI->RemoveAura("stealth");
    // botAI->ChangeStrategy("+combat,-stealthed", BOT_STATE_COMBAT);

    return true;
}

bool UnstealthAction::isUseful()
{
    if (botAI->IsLegacyPvp())
        return true;  // v22: no isUseful override

    return botAI->HasAura("stealth", bot) && !RogueKeepsStealthForPvp(botAI);
}

bool CheckStealthAction::Execute(Event /*event*/)
{
    if (botAI->HasAura("stealth", bot))
    {
        botAI->ChangeStrategy("-combat,+stealthed", BOT_STATE_COMBAT);
    }
    else
    {
        botAI->ChangeStrategy("+combat,-stealthed", BOT_STATE_COMBAT);
    }

    return true;
}

bool CastVanishAction::isUseful()
{
    // do not use with WSG flag or EYE flag
    return !bot->HasAura(BG_WS_SPELL_WARSONG_FLAG) && !bot->HasAura(BG_WS_SPELL_SILVERWING_FLAG) &&
           !bot->HasAura(BG_EY_NETHERSTORM_FLAG_SPELL);
}

bool CastEnvenomAction::isUseful()
{
    // In melee reach too (CastMeleeSpellAction): out of reach it was tried and FAILED.
    return AI_VALUE2(uint8, "energy", "self target") >= 35 && CastMeleeSpellAction::isUseful();
}

bool CastEnvenomAction::isPossible()
{
    // alternate to eviscerate if talents unlearned. Also the usual cast checks (GCD, rank, combo points): Envenom
    // skipped them and was pushed into the global cooldown (live Assassination rogue: 36 FAILED, 28 OK).
    return bot->HasAura(SPELL_MASTER_POISONER_RANK_3) && CastMeleeSpellAction::isPossible();
}

bool CastTricksOfTheTradeOnMainTankAction::isUseful()
{
    // Distance to the main tank itself: GetTargetName() is "current target" (the mob), so the old check always passed
    // and Tricks of the Trade FAILED out of range on a tank 20+ yd away (bench AQ40: 63 OUT_OF_RANGE in 13 min).
    Unit* tank = GetTarget();
    return tank && CastSpellAction::isUseful() && bot->GetDistance(tank) < 20.0f;
}

bool UseDeadlyPoisonAction::Execute(Event /*event*/)
{
    std::vector<Item*> const items =
        AI_VALUE2(std::vector<Item*>, "inventory items", "Deadly Poison");
    for (Item* const item : items)
    {
        // This check is needed only if there is a name match. I think the only one is Handbook
        // of Deadly Poison V, which might be restored by IP. Keeping this here just in case.
        if (item->GetTemplate()->Class != ITEM_CLASS_CONSUMABLE)
            continue;

        Item* const itemForSpell = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
        return UseItem(item, ObjectGuid::Empty, itemForSpell);
    }

    return false;
}

bool UseInstantPoisonAction::Execute(Event /*event*/)
{
    // PvP: an empty main hand gets the PvP poison (Wound, Instant vs a rogue / hunter). Bench world rounds vs a Holy
    // priest: the rogue filled its empty main hand in combat with Instant Poison here, never Wound.
    if (Item* const pvpPoison = PvpMainHandPoison(botAI))
    {
        Item* const weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
        return UseItem(pvpPoison, ObjectGuid::Empty, weapon);
    }

    std::vector<Item*> const items =
        AI_VALUE2(std::vector<Item*>, "inventory items", "Instant Poison");
    for (Item* const item : items)
    {
        // Not necessary for instant but keeping for symmetry and to guide a potential refactor.
        if (item->GetTemplate()->Class != ITEM_CLASS_CONSUMABLE)
            continue;

        Item* const itemForSpell = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
        return UseItem(item, ObjectGuid::Empty, itemForSpell);
    }

    return false;
}

bool UseInstantPoisonOffHandAction::Execute(Event /*event*/)
{
    std::vector<Item*> const items =
        AI_VALUE2(std::vector<Item*>, "inventory items", "Instant Poison");
    for (Item* const item : items)
    {
        // Not necessary for instant but keeping for symmetry and to guide a potential refactor.
        if (item->GetTemplate()->Class != ITEM_CLASS_CONSUMABLE)
            continue;

        Item* const itemForSpell = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
        return UseItem(item, ObjectGuid::Empty, itemForSpell);
    }

    return false;
}

Unit* CastGougeOnPvpTargetAction::GetTarget() { return FindRogueGougeTarget(botAI); }

bool UsePvpMainHandPoisonAction::Execute(Event /*event*/)
{
    Item* const poison = PvpMainHandPoison(botAI);
    if (!poison || !bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND))
        return false;

    if (bot->isMoving())
        bot->StopMoving();
    botAI->ImbueItem(poison, EQUIPMENT_SLOT_MAINHAND);
    return bot->IsNonMeleeSpellCast(false, false, true);
}
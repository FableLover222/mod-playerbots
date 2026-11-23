/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MageActions.h"
#include "Bag.h"
#include "GameObject.h"
#include "ArenaCoordValues.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "ServerFacade.h"
#include "SharedDefines.h"
#include "UseItemAction.h"
#include "GenericBuffUtils.h"
#include "MageTriggers.h"
#include "PvpMovement.h"
#include "PvpUtils.h"
#include "SpellMgr.h"
#include <cmath>

std::vector<NextAction> CastMoltenArmorAction::getAlternatives()
{
    if (!botAI->HasSpell("molten armor"))
        return NextAction::merge({ NextAction("mage armor") }, CastBuffSpellAction::getAlternatives());

    return CastBuffSpellAction::getAlternatives();
}

std::vector<NextAction> CastMageArmorAction::getAlternatives()
{
    if (!botAI->HasSpell("mage armor"))
        return NextAction::merge({ NextAction("ice armor") }, CastBuffSpellAction::getAlternatives());

    return CastBuffSpellAction::getAlternatives();
}

std::vector<NextAction> CastIceArmorAction::getAlternatives()
{
    if (!botAI->HasSpell("ice armor"))
        return NextAction::merge({ NextAction("frost armor") }, CastBuffSpellAction::getAlternatives());

    return CastBuffSpellAction::getAlternatives();
}

bool CastIceBlockAction::isUseful()
{
    constexpr uint32 SPELL_HYPOTHERMIA = 41425;  // blocks Ice Block; casting into it only fails
    return CastBuffUsableWhileControlledAction::isUseful() && !bot->HasAura(SPELL_HYPOTHERMIA);
}

bool UseManaSapphireAction::isUseful()
{
    Player* bot = botAI->GetBot();
    return AI_VALUE2(bool, "combat", "self target") && bot->GetItemCount(33312, false) > 0;  // Mana Sapphire
}

bool UseManaEmeraldAction::isUseful()
{
    Player* bot = botAI->GetBot();
    return AI_VALUE2(bool, "combat", "self target") && bot->GetItemCount(22044, false) > 0;  // Mana Emerald
}

bool UseManaRubyAction::isUseful()
{
    Player* bot = botAI->GetBot();
    return AI_VALUE2(bool, "combat", "self target") && bot->GetItemCount(8008, false) > 0;  // Mana Ruby
}

bool UseManaCitrineAction::isUseful()
{
    Player* bot = botAI->GetBot();
    return AI_VALUE2(bool, "combat", "self target") && bot->GetItemCount(8007, false) > 0;  // Mana Citrine
}

bool UseManaJadeAction::isUseful()
{
    Player* bot = botAI->GetBot();
    return AI_VALUE2(bool, "combat", "self target") && bot->GetItemCount(5513, false) > 0;  // Mana Jade
}

bool UseManaAgateAction::isUseful()
{
    Player* bot = botAI->GetBot();
    return AI_VALUE2(bool, "combat", "self target") && bot->GetItemCount(5514, false) > 0;  // Mana Agate
}

bool CastFrostNovaAction::isUseful()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsInWorld() || target->isFrozen() ||
        (target->ToCreature() &&
         target->ToCreature()->HasMechanicTemplateImmunity(1 << (MECHANIC_FREEZE - 1))))
    {
        return false;
    }

    return ServerFacade::instance().IsDistanceLessOrEqualThan(
        AI_VALUE2(float, "distance", GetTargetName()), 10.f);
}

bool CastConeOfColdAction::isUseful()
{
    bool facingTarget = AI_VALUE2(bool, "facing", "current target");
    bool targetClose = ServerFacade::instance().IsDistanceLessOrEqualThan(
        AI_VALUE2(float, "distance", GetTargetName()), 10.f);

    return facingTarget && targetClose;
}

bool CastDragonsBreathAction::isUseful()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    bool facingTarget = AI_VALUE2(bool, "facing", "current target");
    bool targetClose = bot->IsWithinCombatRange(target, 10.0f);
    return facingTarget && targetClose;
}

bool CastBlastWaveAction::isUseful()
{
    if (!CastKnockbackSpellAction::isUseful())
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    bool targetClose = bot->IsWithinCombatRange(target, 10.0f);
    return targetClose;
}

Unit* CastFocusMagicOnPartyAction::GetTarget()
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Unit* casterDps = nullptr;
    Unit* healer = nullptr;
    Unit* target = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || member->GetMap() != bot->GetMap() ||
            bot->GetDistance(member) > sPlayerbotAIConfig.SpellDistance || member->HasAura(54646))  // Focus Magic
        {
            continue;
        }

        if (member->getClass() == CLASS_MAGE)
            return member;

        if (!casterDps && PlayerbotAI::IsCaster(member) && PlayerbotAI::IsDps(member))
            casterDps = member;

        if (!healer && PlayerbotAI::IsHeal(member))
            healer = member;

        if (!target)
            target = member;
    }

    if (casterDps)
        return casterDps;

    if (healer)
        return healer;

    return target;
}

namespace
{
constexpr float FROST_NOVA_PEEL_RANGE = 9.0f;  // Frost Nova radius is 10 yd
constexpr float MAGE_KITE_RANGE = 12.0f;
constexpr float MAGE_KITE_STEP = 10.0f;
}  // namespace

bool CastFrostNovaPeelAction::isUseful()
{
    Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, FROST_NOVA_PEEL_RANGE);
    if (!melee || ai::pvp::IsHardControlled(melee))
        return false;

    // A root on diminishing returns would last 2 s or less: keep Frost Nova for later.
    uint32 spellId = AI_VALUE2(uint32, "spell id", spell);
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && ai::pvp::DrAllows(melee, GetDiminishingReturnsGroupForSpell(info, false));
}

bool MageKiteAction::isUseful()
{
    if (getMSTime() < nextStepMs || bot->HasRootAura() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        return false;

    return ai::pvp::FindEnemyPlayerOnBot(bot, MAGE_KITE_RANGE, true) != nullptr;
}

bool MageKiteAction::Execute(Event /*event*/)
{
    Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, MAGE_KITE_RANGE, true);
    if (!melee)
        return false;

    // Angled, validated step preferring a line-of-sight break; the old straight step only outside arenas (it knows
    // nothing about the healer's range).
    nextStepMs = getMSTime() + ai::pvp::KITE_STEP_INTERVAL_MS;
    if (PvpRetreatStep(melee, MAGE_KITE_STEP, true, AI_VALUE(Unit*, "current target")))  // keeps LoS to our target
        return true;

    return !bot->InArena() && MoveAway(melee, MAGE_KITE_STEP);
}

bool CastBlinkBackAction::Execute(Event event)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    float facing = bot->GetAngle(target) + M_PI;

    // Duel area: the core starts a "fled" countdown beyond 50 yd from the duel flag, and the MoveTo clamp (36 yd) does
    // not cover Blink. Bench dkret2 (Ret vs fire mage, 32 duels): 6 rounds lost by the mage fleeing - "blink stunned"
    // out of a Hammer of Justice near the edge landed ~53 yd from the flag. A blink that would land beyond 40 yd is
    // turned up to 90 degrees either way (smallest turn first) to run along the duel circle; skipped when none fits.
    if (bot->duel && bot->duel->State == DUEL_STATE_IN_PROGRESS)
        if (GameObject* flag = bot->GetMap()->GetGameObject(bot->GetGuidValue(PLAYER_DUEL_ARBITER)))
        {
            constexpr float BLINK_DISTANCE = 20.0f;
            constexpr float DUEL_BLINK_LIMIT = 40.0f;
            bool fits = false;
            for (float off : {0.0f, 0.35f, -0.35f, 0.7f, -0.7f, 1.05f, -1.05f, 1.4f, -1.4f, 1.57f, -1.57f})
            {
                float const f = facing + off;
                if (flag->GetExactDist2d(bot->GetPositionX() + BLINK_DISTANCE * std::cos(f),
                                         bot->GetPositionY() + BLINK_DISTANCE * std::sin(f)) <= DUEL_BLINK_LIMIT)
                {
                    facing = f;
                    fits = true;
                    break;
                }
            }
            if (!fits)
                return false;
        }

    bot->SetOrientation(facing);
    return CastSpellAction::Execute(event);
}

bool CastBlinkBackAction::isPossible()
{
    if (!bot->HasUnitState(UNIT_STATE_STUNNED))
        return CastSpellAction::isPossible();

    uint32 spellId = AI_VALUE2(uint32, "spell id", spell);
    // Not every stun can be blinked out of (Spell::CheckCasterAuras: stuns of another mechanic, e.g. Deep Freeze):
    // Blink failed STUNNED ~300 times a mage sweep run.
    if (!spellId || ai::spell::HasSpellOrCategoryCooldown(bot, spellId) || ai::spell::CasterAurasBlock(bot, spellId))
        return false;

    // The stunned path skips CanCastSpell and the cast gate: an out-of-mana mage tried Blink every stunned tick and
    // FAILED NO_POWER (bench frost mage duels: 83 a run).
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    return info && int32(bot->GetPower(POWER_MANA)) >= info->CalcPowerCost(bot, info->GetSchoolMask());
}

// ---- PvP round 2 ---------------------------------------------------------------------------------------------------

namespace
{
constexpr float EVOCATION_SAFE_RANGE = 15.0f;  // no enemy player this close while channeling
}  // namespace

bool CastEvocationAction::isUseful()
{
    if (botAI->IsLegacyPvp())
        return CastSpellAction::isUseful();

    if (!ai::pvp::IsInPvpCombat(bot))
        return CastSpellAction::isUseful();

    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");

    // Out of mana against healers only (no melee, no damage dealer, no pet on the mage): their wands / Smite do not
    // outweigh 60% mana. Bench (frost mage vs disc priest duels, old AI): both sides ran dry and wanded until the 150 s
    // draw in 15 of 32 rounds; Evocation never fired because the priest always "aimed" at the mage.
    // Threats: enemy players within 40 yd, the current target (a duel opponent is not always among "nearest enemy
    // players") and everything attacking the mage. All must be healer-spec players at least EVOCATION_SAFE_RANGE away.
    std::vector<Unit*> threats;
    for (ObjectGuid const& guid : enemies)
        if (Player* enemy = ObjectAccessor::GetPlayer(*bot, guid))
            threats.push_back(enemy);
    threats.push_back(AI_VALUE(Unit*, "current target"));
    for (Unit* attacker : bot->getAttackers())
        threats.push_back(attacker);

    bool healersOnly = false;
    for (Unit* unit : threats)
    {
        if (!unit || !unit->IsAlive() || !unit->IsInMap(bot) || bot->GetDistance(unit) > 40.0f)
            continue;

        Player* player = unit->ToPlayer();
        if (!player || !ArenaKillTargetValue::IsHealerSpec(player) || bot->GetDistance(unit) < EVOCATION_SAFE_RANGE)
        {
            healersOnly = false;
            break;
        }
        healersOnly = true;
    }
    if (healersOnly)
        return CastSpellAction::isUseful();

    // Anything auto-attacking the mage (players, pets) or any enemy player aiming at it breaks the channel.
    if (!bot->getAttackers().empty())
        return false;

    if (ai::pvp::CountEnemiesTargeting(bot, bot, enemies))
        return false;

    if (ai::pvp::FindEnemyPlayerInRange(bot, enemies, EVOCATION_SAFE_RANGE, [](Player*) { return true; }))
        return false;

    return CastSpellAction::isUseful();
}

Unit* CastSlowOnPvpChaserAction::GetTarget() { return FindMageSlowTarget(botAI); }

bool CastSpellstealAction::Execute(Event event)
{
    if (!CastSpellAction::Execute(event))
        return false;

    // PvP Spellsteal pacing (SpellstealTrigger): one per 8 s.
    if (ai::pvp::IsInPvpCombat(bot))
        MarkSpellstealPvp(bot);

    return true;
}

bool CastDeepFreezeAction::isPossible()
{
    uint32 const spellId = AI_VALUE2(uint32, "spell id", spell);
    if (!spellId || ai::spell::HasSpellOrCategoryCooldown(bot, spellId))
        return false;
    if (SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId))
        if (bot->GetGlobalCooldownMgr().HasGlobalCooldown(info))
            return false;
    return !IsWastedPvpControl(GetTarget());
}

bool HandOutConjuredFoodAction::Execute(Event /*event*/)
{
    Player* player = MageFood::FindHungryRealPlayer(bot);
    if (!player)
        return false;

    uint32 const now = getMSTime();
    auto it = lastGiven.find(player->GetGUID());
    if (it != lastGiven.end() && getMSTimeDiff(it->second, now) < 60 * IN_MILLISECONDS)
        return false;

    // Our biggest stack of conjured consumables.
    Item* best = nullptr;
    auto consider = [&best](Item* item)
    {
        if (item && item->GetTemplate()->IsConjuredConsumable() && (!best || item->GetCount() > best->GetCount()))
            best = item;
    };
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
        consider(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
    for (uint8 bag = INVENTORY_SLOT_BAG_START; bag < INVENTORY_SLOT_BAG_END; ++bag)
        if (Bag* pBag = bot->GetBagByPos(bag))
            for (uint32 slot = 0; slot < pBag->GetBagSize(); ++slot)
                consider(pBag->GetItemByPos(slot));

    if (!best)
    {
        // Conjure Refreshment (food and mana in one, level 75+) when known, else plain food.
        if (botAI->HasSpell("conjure refreshment"))
            return botAI->CastSpell("conjure refreshment", bot);
        return botAI->CastSpell("conjure food", bot);
    }

    ItemPosCountVec dest;
    if (player->CanStoreItem(NULL_BAG, NULL_SLOT, dest, best, false) != EQUIP_ERR_OK)
    {
        lastGiven[player->GetGUID()] = now;  // bags full: try again in a minute
        return false;
    }

    std::ostringstream out;
    out << "Here, " << chat->FormatItem(best->GetTemplate(), best->GetCount());
    bot->MoveItemFromInventory(best->GetBagSlot(), best->GetSlot(), true);
    best->SetOwnerGUID(player->GetGUID());
    player->MoveItemToInventory(dest, best, true);
    lastGiven[player->GetGUID()] = now;
    bot->Whisper(out.str(), LANG_UNIVERSAL, player);
    return true;
}

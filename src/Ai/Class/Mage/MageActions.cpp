/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MageActions.h"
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

    bot->SetOrientation(bot->GetAngle(target) + M_PI);
    return CastSpellAction::Execute(event);
}

bool CastBlinkBackAction::isPossible()
{
    if (!bot->HasUnitState(UNIT_STATE_STUNNED))
        return CastSpellAction::isPossible();

    uint32 spellId = AI_VALUE2(uint32, "spell id", spell);
    return spellId && !ai::spell::HasSpellOrCategoryCooldown(bot, spellId);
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

    // Anything auto-attacking the mage (players, pets) or any enemy player aiming at it breaks the channel.
    if (!bot->getAttackers().empty())
        return false;

    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");
    if (ai::pvp::CountEnemiesTargeting(bot, bot, enemies))
        return false;

    if (ai::pvp::FindEnemyPlayerInRange(bot, enemies, EVOCATION_SAFE_RANGE, [](Player*) { return true; }))
        return false;

    return CastSpellAction::isUseful();
}

Unit* CastSlowOnPvpChaserAction::GetTarget() { return FindMageSlowTarget(botAI); }

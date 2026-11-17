/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PaladinActions.h"
#include "AiFactory.h"
#include "Event.h"
#include "PaladinHelper.h"
#include "PaladinTriggers.h"
#include "Pet.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "SharedDefines.h"

CastHolyShieldAction::CastHolyShieldAction(PlayerbotAI* botAI)
    : CastBuffSpellAction(botAI, "holy shield", false, ai::paladin::HOLY_SHIELD_REFRESH_MS)
{
}

namespace
{
constexpr float HAND_OF_PROTECTION_KILL_TARGET_HEALTH = 25.0f;
}

bool CastSealSpellAction::isUseful()
{
    return AI_VALUE2(bool, "combat", "self target");
}

Value<Unit*>* CastTurnUndeadAction::GetTargetValue()
{
    return context->GetValue<Unit*>("cc target", getName());
}

Unit* CastHandOfFreedomOnPartyAction::GetTarget()
{
    bool const selfImpaired = botAI->IsMovementImpaired(bot);
    bool const hasSelfHand =
        selfImpaired && ai::paladin::HasAnyPaladinHandFromCaster(bot, bot);

    if (!bot->GetGroup())
    {
        if (selfImpaired && !hasSelfHand)
            return bot;

        return nullptr;
    }

    if (selfImpaired && !hasSelfHand)
        return bot;

    return CastBuffSpellAction::GetTarget();
}

Value<Unit*>* CastHandOfFreedomOnPartyAction::GetTargetValue()
{
    return context->GetValue<Unit*>("party member snared target");
}

bool CastHandOfFreedomOnPartyAction::isUseful()
{
    Unit* target = GetTarget();
    if (!target)
        return false;

    return CastBuffSpellAction::isUseful() &&
           !ai::paladin::HasAnyPaladinHandFromCaster(target, bot);
}

bool CastHandOfProtectionOnPartyAction::isUseful()
{
    Unit* target = GetTarget();
    if (!target || !CastProtectSpellAction::isUseful() || (botAI->IsLegacyPvp() ? botAI->HasAura("forbearance", target) : ai::paladin::HasImmunityLockout(target)))
        return false;

    if (!ai::pvp::IsInPvpCombat(bot))
        return true;

    // Physical immunity only answers melee or stun pressure, and it stops the target attacking: keep it off a
    // partner about to finish the kill.
    if (!ai::pvp::IsUnderPhysicalAttack(target) && !target->HasAuraType(SPELL_AURA_MOD_STUN))
        return false;

    Unit* victim = target->GetVictim();
    return !victim || victim->GetHealthPct() >= HAND_OF_PROTECTION_KILL_TARGET_HEALTH;
}

Unit* CastHandOfSacrificeOnPartyAction::GetTarget() { return FindHandOfSacrificeTarget(botAI); }

bool CastHandOfSacrificeOnPartyAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

Unit* CastBeaconOfLightOnPvpPartnerAction::GetTarget() { return FindPvpBeaconTarget(botAI); }

bool CastBeaconOfLightOnPvpPartnerAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

Unit* CastSacredShieldOnPvpTargetAction::GetTarget() { return FindPvpSacredShieldTarget(botAI); }

bool CastSacredShieldOnPvpTargetAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

Unit* CastRighteousDefenseAction::GetTarget()
{
    Unit* current_target = AI_VALUE(Unit*, "current target");
    if (!current_target)
        return nullptr;

    return current_target->GetVictim();
}

bool CastDivineSacrificeAction::isUseful()
{
    return GetTarget() && (GetTarget() != nullptr) && CastSpellAction::isUseful() &&
           !botAI->HasAura("divine guardian", GetTarget(), false, false, -1, true);
}

bool CastCancelDivineSacrificeAction::Execute(Event /*event*/)
{
    botAI->RemoveAura("divine sacrifice");
    return true;
}

bool CastCancelDivineSacrificeAction::isUseful()
{
    return botAI->HasAura("divine sacrifice", GetTarget(), false, true, -1, true);
}

Unit* CastCleanseControlOnPartyAction::GetTarget() { return FindCleanseControlTarget(botAI); }

bool CastCleanseControlOnPartyAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

// ---- PvP round 2 (Holy) --------------------------------------------------------------------------------------------

bool CastDivinePleaAction::isUseful()
{
    return (botAI->IsLegacyPvp() || HolyPvpDivinePleaSafe(botAI)) && CastBuffSpellAction::isUseful();
}

Unit* CastHammerOfJusticePeelAction::GetTarget() { return FindHolyHojPeelTarget(botAI); }

// ---- PvP round 3 -------------------------------------------------------------------------------------------------

bool CastDivineProtectionAction::isUseful()
{
    return CastBuffSpellAction::isUseful() && (botAI->IsLegacyPvp() || !PaladinPvpStrongerSaveReady(botAI));
}

Unit* CastLayOnHandsOnPvpTargetAction::GetTarget() { return FindPvpLayOnHandsTarget(botAI); }

bool CastLayOnHandsOnPvpTargetAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

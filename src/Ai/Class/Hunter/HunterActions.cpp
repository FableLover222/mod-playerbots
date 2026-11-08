/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HunterActions.h"
#include "Event.h"
#include "GenericSpellActions.h"
#include "HunterTriggers.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PvpMovement.h"
#include "PvpUtils.h"

namespace
{
constexpr float HUNTER_MELEE_RANGE = 5.0f;
constexpr float HUNTER_KITE_RANGE = 20.0f;       // keep a slowed melee 20+ yd out (shoot from 20-35)
constexpr float HUNTER_KITE_STEP = 8.0f;
constexpr float HUNTER_DISENGAGE_RANGE = 8.0f;   // slowed melee inside this: Disengage
constexpr float CONCUSSIVE_MIN_RANGE = 5.0f;     // 3.3.5 ranged-shot minimum range
constexpr float CONCUSSIVE_MAX_RANGE = 25.0f;
}  // namespace

Unit* CastConcussiveShotOnMeleeAction::GetTarget()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
        return nullptr;

    Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, CONCUSSIVE_MAX_RANGE);
    Player* player = melee ? melee->ToPlayer() : nullptr;
    if (!player || !PlayerbotAI::IsMelee(player, true) || ai::pvp::IsMovementImpaired(melee) ||
        bot->GetDistance(melee) < CONCUSSIVE_MIN_RANGE || !bot->IsWithinLOSInMap(melee))
        return nullptr;

    return melee;
}

bool CastConcussiveShotOnMeleeAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

Unit* CastFreezingArrowOnScatteredAction::GetTarget() { return FindScatteredForFreezingArrow(botAI); }

Unit* CastViperStingOnHealerAction::GetTarget() { return FindPvpViperStingTarget(botAI); }

Unit* CastWingClipOnMeleeAction::GetTarget()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return nullptr;

    Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, HUNTER_MELEE_RANGE);
    return melee && !ai::pvp::IsHardControlled(melee) ? melee : nullptr;
}

bool CastWingClipOnMeleeAction::isUseful()
{
    Unit* melee = GetTarget();
    return melee && !ai::pvp::IsMovementImpaired(melee) && CastSpellAction::isUseful();
}

Unit* CastDisengageFromMeleeAction::GetTarget()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return nullptr;

    float const range = botAI->IsLegacyPvp() ? HUNTER_MELEE_RANGE : HUNTER_DISENGAGE_RANGE;
    return ai::pvp::FindEnemyPlayerOnBot(bot, range, true);
}

bool CastDisengageFromMeleeAction::isUseful()
{
    return GetTarget() && !botAI->HasStrategy("trap weave", BOT_STATE_COMBAT);
}

bool CastDisengageFromMeleeAction::Execute(Event event)
{
    Unit* melee = GetTarget();
    if (!melee)
        return false;

    // Disengage leaps backwards: face the melee first.
    bot->SetOrientation(bot->GetAngle(melee));
    // Stop any kite step and turn on the client too (the leap goes opposite to the facing the server sends).
    if (!botAI->IsLegacyPvp())
        bot->SetFacingTo(bot->GetAngle(melee));
    return CastSpellAction::Execute(event);
}

bool HunterKiteAction::isUseful()
{
    if (getMSTime() < nextStepMs || bot->HasRootAura() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        bot->IsNonMeleeSpellCast(false, false, true))
        return false;

    return ai::pvp::FindEnemyPlayerOnBot(bot, HUNTER_KITE_RANGE, true) != nullptr;
}

bool HunterKiteAction::Execute(Event /*event*/)
{
    Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, HUNTER_KITE_RANGE, true);
    if (!melee)
        return false;

    nextStepMs = getMSTime() + ai::pvp::HUNTER_KITE_INTERVAL_MS;

    // Angled, validated step that keeps the kill target in sight; the old straight step only outside arenas (it
    // knows nothing about the healer's range).
    if (PvpRetreatStep(melee, HUNTER_KITE_STEP, false, AI_VALUE(Unit*, "current target")))
        return true;

    return !bot->InArena() && MoveAway(melee, HUNTER_KITE_STEP);
}

bool CastViperStingAction::isUseful()
{
    return CastAuraSpellAction::isUseful() && AI_VALUE2(uint8, "mana", "self target") < 50 &&
           AI_VALUE2(uint8, "mana", "current target") >= 30;
}

bool CastAspectOfTheHawkAction::isUseful()
{
    Unit* target = GetTarget();
    return target && !botAI->HasSpell("aspect of the dragonhawk");
}

bool CastArcaneShotAction::isUseful()
{
    Unit* target = GetTarget();
    if (!target || !botAI->HasSpell("explosive shot"))
        return false;

    // Armor Penetration rating check - will not cast Arcane Shot above 435 ArP
    int32 armorPenRating =
        bot->GetUInt32Value(PLAYER_FIELD_COMBAT_RATING_1) + bot->GetUInt32Value(CR_ARMOR_PENETRATION);
    if (armorPenRating > 435)
        return false;

    return true;
}

bool CastImmolationTrapAction::isUseful()
{
    Unit* target = GetTarget();
    return target && !botAI->HasSpell("explosive trap");
}

Value<Unit*>* CastFreezingTrap::GetTargetValue()
{
    return context->GetValue<Unit*>("cc target", "freezing trap");
}

bool FeedPetAction::Execute(Event /*event*/)
{
    if (Pet* pet = bot->GetPet(); pet && pet->getPetType() == HUNTER_PET &&
        pet->GetHappinessState() != HAPPY)
    {
        pet->SetPower(POWER_HAPPINESS, pet->GetMaxPower(Powers(POWER_HAPPINESS)));
    }

    return true;
}

bool CastAutoShotAction::isUseful()
{
    if (botAI->IsInVehicle() && !botAI->IsInVehicle(false, false, true))
        return false;

    if (AI_VALUE(Unit*, "current target") && bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL) &&
        bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL)->m_targets.GetUnitTargetGUID() ==
            AI_VALUE(Unit*, "current target")->GetGUID())
    {
        return false;
    }

    return AI_VALUE(uint32, "active spell") != AI_VALUE2(uint32, "spell id", getName());
}

bool CastDisengageAction::Execute(Event event)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    // can cast spell check passed in isUseful()
    bot->SetOrientation(bot->GetAngle(target));
    return CastSpellAction::Execute(event);
}

bool CastDisengageAction::isUseful()
{
    return !botAI->HasStrategy("trap weave", BOT_STATE_COMBAT);
}

Value<Unit*>* CastScareBeastCcAction::GetTargetValue()
{
    return context->GetValue<Unit*>("cc target", "scare beast");
}

bool CastScareBeastCcAction::Execute(Event /*event*/)
{
    return botAI->CastSpell("scare beast", GetTarget());
}

bool CastWingClipAction::isUseful()
{
    return CastSpellAction::isUseful() && !botAI->HasAura(spell, GetTarget());
}

std::vector<NextAction> CastWingClipAction::getPrerequisites()
{
    return {};
}

Unit* CastScareBeastPvpAction::GetTarget() { return FindPvpScareBeastTarget(botAI); }

bool CastScareBeastPvpAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

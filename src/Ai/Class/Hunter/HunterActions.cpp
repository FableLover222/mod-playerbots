/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HunterActions.h"
#include "CreatureAI.h"
#include "Event.h"
#include "GameObject.h"
#include "GenericSpellActions.h"
#include "HunterPvpMove.h"
#include "HunterPvpVideo.h"
#include "HunterTriggers.h"
#include "Pet.h"
#include "PetsAction.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PvpBurst.h"
#include "PvpMovement.h"
#include "PvpUtils.h"
#include "ServerFacade.h"

namespace
{
constexpr float HUNTER_MELEE_RANGE = 5.0f;
constexpr float HUNTER_KITE_RANGE = 20.0f;       // keep a slowed melee 20+ yd out (shoot from 20-35)
constexpr float HUNTER_KITE_STEP = 8.0f;
constexpr float HUNTER_DISENGAGE_RANGE = 8.0f;   // slowed melee inside this: Disengage
constexpr float CONCUSSIVE_MIN_RANGE = 5.0f;     // 3.3.5 ranged-shot minimum range
constexpr float CONCUSSIVE_MAX_RANGE = 25.0f;
constexpr uint32 DISENGAGE_FREE_CONTACT_MS = 2500;  // v61: a free melee in contact this long (Wing Clip failed)

// Duel area: the core starts a "fled" countdown beyond 50 yd from the duel flag. Disengage leaps ~18 yd opposite to
// the facing; no leap that lands beyond 40 yd from the flag (bench v95 on open ground: hunters disengaged out of the
// duel area leap by leap and lost by fleeing; the v95 MoveTo clamp does not cover the leap).
// v97: a leap that would land outside is turned up to 90 degrees either way (smallest turn first) so it runs along
// the duel circle; true = no facing keeps the landing inside (skip the leap).
bool DisengageLeavesDuelArea(Player* bot, float& facing)
{
    if (!bot->duel || bot->duel->State != DUEL_STATE_IN_PROGRESS)
        return false;
    GameObject* flag = bot->GetMap()->GetGameObject(bot->GetGuidValue(PLAYER_DUEL_ARBITER));
    if (!flag)
        return false;
    for (float off : {0.0f, 0.35f, -0.35f, 0.7f, -0.7f, 1.05f, -1.05f, 1.4f, -1.4f, 1.57f, -1.57f})
    {
        float const f = facing + off;
        float const x = bot->GetPositionX() - 18.0f * std::cos(f);
        float const y = bot->GetPositionY() - 18.0f * std::sin(f);
        if (flag->GetExactDist2d(x, y) <= 40.0f)
        {
            facing = f;
            return false;
        }
    }
    return true;
}
}  // namespace

Unit* CastConcussiveShotOnMeleeAction::GetTarget()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
        return nullptr;

    Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, CONCUSSIVE_MAX_RANGE);
    Player* player = melee ? melee->ToPlayer() : nullptr;
    if (!player || !PlayerbotAI::IsMelee(player, true) || ai::pvp::IsMovementImpaired(melee) ||
        bot->GetDistance(melee) < CONCUSSIVE_MIN_RANGE || !bot->IsWithinLOSInMap(melee))
    {
        // v52: else the melee beating our healer (peel; "pvp hunter peel healer").
        Unit* healerMelee = ai::pvp::hunter::move::FindHealerMelee(botAI);
        if (healerMelee && !ai::pvp::IsMovementImpaired(healerMelee) &&
            bot->GetDistance(healerMelee) >= CONCUSSIVE_MIN_RANGE &&
            bot->GetDistance(healerMelee) <= ai::pvp::hunter::move::HEALER_PEEL_RANGE)
            return healerMelee;

        return nullptr;
    }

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
    if (melee && !ai::pvp::IsHardControlled(melee))
        return melee;

    // v52 (not legacy): the melee beating our healer when it stands in the hunter's melee reach.
    Unit* healerMelee = ai::pvp::hunter::move::FindHealerMelee(botAI);
    return healerMelee && bot->IsWithinMeleeRange(healerMelee) ? healerMelee : nullptr;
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
    if (Unit* slowed = ai::pvp::FindEnemyPlayerOnBot(bot, range, true))
        return slowed;

    if (!ai::pvp::hunter::move::Active(botAI))
        return nullptr;

    // v61: a free full-speed melee in contact that Wing Clip cannot slow (immune: Hand of Freedom, Bladestorm...) or
    // that is still free after DISENGAGE_FREE_CONTACT_MS of contact (Wing Clip missed / dodged / parried): Disengage
    // anyway - the next gap tool in the order Wing Clip, Disengage, Frost Trap, Scatter, pet root / Intimidation.
    using namespace ai::pvp::hunter::move;
    MeleeBranch branch = MeleeBranch::None;
    Unit* contact = FindContactMelee(botAI, &branch);
    if (!contact || branch != MeleeBranch::Fight)
    {
        freeContactSinceMs = 0;
        return nullptr;
    }

    uint32 const now = getMSTime();
    if (!freeContactSinceMs)
        freeContactSinceMs = now;

    SpellInfo const* wingClip = sSpellMgr->GetSpellInfo(AI_VALUE2(uint32, "spell id", "wing clip"));
    bool const clipImmune = !wingClip || contact->IsImmunedToSpell(wingClip);
    return clipImmune || getMSTimeDiff(freeContactSinceMs, now) >= DISENGAGE_FREE_CONTACT_MS ? contact : nullptr;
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

    // Disengage leaps backwards: face the melee first. v52: a kite step in progress is stopped first (the step's spline
    // would otherwise keep the run direction as the facing the leap uses). v55 (Jess guide): the leap is turned toward
    // our healer / the team, at most 70 degrees off the straight line away from the melee (HunterPvpMove.h).
    if (!botAI->IsLegacyPvp() && bot->isMoving())
        bot->StopMoving();
    float facing = botAI->IsLegacyPvp() ? bot->GetAngle(melee)
                                         : ai::pvp::hunter::move::DisengageFacing(bot, melee);
    float const wanted = facing;
    if (DisengageLeavesDuelArea(bot, facing))
        return false;
    bot->SetOrientation(facing);
    // Stop any kite step and turn on the client too (the leap goes opposite to the facing the server sends).
    if (!botAI->IsLegacyPvp() || facing != wanted)
        bot->SetFacingTo(facing);
    return CastSpellAction::Execute(event);
}

bool HunterKiteAction::isUseful()
{
    // Never starts a step during a cast (a cast in progress is always finished).
    if (getMSTime() < nextStepMs || bot->HasRootAura() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        bot->IsNonMeleeSpellCast(false, false, true))
        return false;

    // v52: movement against melee (HunterPvpMove.h); v55 stop-and-go on the auto-shot swing. v61: only when running
    // gains distance (the melee is controlled or slower: MeleeBranch::Kite); never a step from a free full-speed melee,
    // Deterrence included (the hunter fights / stands facing it instead, HunterMeleeContactAction).
    if (ai::pvp::hunter::move::Active(botAI))
    {
        Unit* melee = nullptr;
        ai::pvp::hunter::move::MeleeBranch const branch = ai::pvp::hunter::move::ClassifyMeleeThreat(botAI, melee);
        ai::pvp::hunter::move::LogMeleeBranch(botAI, branch, melee, lastBranch, "kite");
        if (branch != ai::pvp::hunter::move::MeleeBranch::Kite || ai::pvp::IsStealthed(bot) ||
            bot->HasAuraType(SPELL_AURA_FEIGN_DEATH))
            return false;

        float maxStep = 0.0f;
        return PlanSwing(melee, maxStep) != SwingPlan::Stand;
    }

    return ai::pvp::FindEnemyPlayerOnBot(bot, HUNTER_KITE_RANGE, true) != nullptr;
}

// v55 stop-and-go (Jess guide): step right after an auto shot, sized to end before the next swing; stand (facing the
// target) while the swing is due. v61: only in a real kite (MeleeBranch::Kite), always running forwards. A melee still
// inside the auto-shot minimum range of its own shot target (LiveAutoShotTarget is nullptr then): step at once.
HunterKiteAction::SwingPlan HunterKiteAction::PlanSwing(Unit* melee, float& maxStep)
{
    using namespace ai::pvp::hunter::move;

    maxStep = STEP;
    Unit* shot = LiveAutoShotTarget(bot);
    if (!shot)
    {
        swingStandSinceMs = 0;
        return SwingPlan::Step;
    }

    uint32 const now = getMSTime();
    int32 const due = RangedSwingDueMs(bot);
    if (due <= SWING_STAND_WINDOW_MS)
    {
        if (!swingStandSinceMs)
            swingStandSinceMs = now;

        // Rooted / stunned melee: the full wait; a slowed one still closes, so a shorter one inside the dead zone.
        bool const close = !ai::pvp::IsHardControlled(melee) && bot->GetDistance(melee) <= DEAD_ZONE;
        if (getMSTimeDiff(swingStandSinceMs, now) >= (close ? SWING_STAND_MAX_CLOSE_MS : SWING_STAND_MAX_MS))
            return SwingPlan::Step;  // the swing does not go out (line of sight, facing...): move on

        return bot->HasInArc(static_cast<float>(M_PI), shot) ? SwingPlan::Stand : SwingPlan::Face;
    }

    swingStandSinceMs = 0;

    float const speed = bot->GetSpeed(MOVE_RUN);
    maxStep = std::min(STEP, speed * float(due - SWING_STEP_MARGIN_MS) / float(IN_MILLISECONDS));
    return maxStep >= SWING_MIN_STEP ? SwingPlan::Step : SwingPlan::Stand;
}

bool HunterKiteAction::Execute(Event /*event*/)
{
    if (ai::pvp::hunter::move::Active(botAI))
    {
        Unit* melee = nullptr;
        if (ai::pvp::hunter::move::ClassifyMeleeThreat(botAI, melee) != ai::pvp::hunter::move::MeleeBranch::Kite)
            return false;

        float maxStep = 0.0f;
        switch (PlanSwing(melee, maxStep))
        {
            case SwingPlan::Stand:
                return false;
            case SwingPlan::Face:
                if (bot->isMoving())
                    bot->StopMoving();
                ServerFacade::instance().SetFacingTo(bot, ai::pvp::hunter::move::AutoShotTarget(bot));
                return true;
            default:
                return ZigzagStep(maxStep);
        }
    }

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

// v52: one zigzag step away from the move threat - alternating left / right arcs away from it, within 35 yd / line of
// sight of the kill target, in range of our healer, clear of the other enemies. v61: only in a real kite (the melee is
// controlled or slower), always facing away and running forwards at full speed - never a backpedal (4.5 yd/s), never
// the lateral contact arcs (they gained nothing on a full-speed melee). Shots turn the hunter between the steps
// (PlanSwing Face / instants face their target).
bool HunterKiteAction::ZigzagStep(float maxStep)
{
    using namespace ai::pvp::hunter::move;

    Unit* melee = nullptr;
    if (ClassifyMeleeThreat(botAI, melee) != MeleeBranch::Kite)
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (target && (!target->IsAlive() || !target->IsInMap(bot)))
        target = nullptr;

    zigzagSide = zigzagSide > 0.0f ? -1.0f : 1.0f;

    PvpStepOptions options;
    options.step = std::min(STEP, maxStep);
    options.keepLosTo = target;
    options.keepRange = target && target != melee ? KILL_TARGET_RANGE : 0.0f;
    options.side = zigzagSide;
    options.sidePenalty = 4.0f;
    options.lateral = false;
    options.avoidEnemies = true;
    options.faceWhileMoving = nullptr;

    // v55 stop-and-go: with Auto Shot running the next decision comes right after the step (PlanSwing then stands
    // for the swing or steps again); otherwise the v52 rhythm.
    uint32 interval = STEP_INTERVAL_MS;
    if (LiveAutoShotTarget(bot))
    {
        float const speed = bot->GetSpeed(MOVE_RUN);
        if (speed > 0.0f)
            interval = std::min(interval, uint32(options.step / speed * IN_MILLISECONDS) + SWING_STEP_SLACK_MS);
    }
    nextStepMs = getMSTime() + interval;
    if (PvpRetreatStep(melee, options))
        return true;

    // The chosen side is blocked (wall, pillar edge, healer range): try the other one at once.
    options.side = -zigzagSide;
    return PvpRetreatStep(melee, options);
}

bool CastAimedShotAction::isUseful()
{
    // v52 (PvP, not legacy): only when the hunter may stand for the cast (no melee can reach it meanwhile).
    return !ai::pvp::hunter::move::HoldHardcast(botAI, spell) && CastSpellAction::isUseful();
}

bool CastSteadyShotAction::isUseful()
{
    return !ai::pvp::hunter::move::HoldHardcast(botAI, spell) && CastSpellAction::isUseful();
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
    if (!target)
        return false;

    // v48 (PvP, not legacy): every spec shoots it (instant; Aimed Shot and Multi-Shot keep their own cooldown).
    if (!botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot))
        return CastSpellAction::isUseful();

    if (!botAI->HasSpell("explosive shot"))
        return false;

    // Armor Penetration rating check - will not cast Arcane Shot above 435 ArP.
    // v48 bug fix: this read GetUInt32Value(PLAYER_FIELD_COMBAT_RATING_1) + GetUInt32Value(CR_ARMOR_PENETRATION), i.e.
    // the weapon-skill rating plus update field 24 (UNIT_FIELD_HEALTH): always above 435, Arcane Shot was never cast.
    int32 armorPenRating = bot->GetUInt32Value(PLAYER_FIELD_COMBAT_RATING_1 + CR_ARMOR_PENETRATION);
    if (armorPenRating > 435)
        return false;

    return true;
}

// ---- v48: Hunter's Mark vs. a dispelling healer (PvP, not legacy) ------------------------------------------------

namespace
{
constexpr uint32 MARK_DURATION_MS = 5 * MINUTE * IN_MILLISECONDS;  // recast on the same target inside it = dispelled
constexpr uint32 MARK_NEW_TARGET_HOLD_MS = 10 * IN_MILLISECONDS;
constexpr uint32 MARK_STRIPPED_HOLD_MS = 15 * IN_MILLISECONDS;  // doubled per strip in a row, at most 60 s
constexpr uint32 MARK_STRIPPED_MAX_HOLD_MS = 60 * IN_MILLISECONDS;
}  // namespace

bool CastHuntersMarkAction::isUseful()
{
    // Bypass TTL check
    if (!CastAuraSpellAction::isUseful())
        return false;

    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || !lastCastMs)
        return true;

    Unit* target = GetTarget();
    if (!target)
        return false;

    uint32 hold = MARK_NEW_TARGET_HOLD_MS;
    if (target->GetGUID() == lastTarget)
        hold = std::min<uint32>(MARK_STRIPPED_HOLD_MS << std::min<uint8>(strips, 2), MARK_STRIPPED_MAX_HOLD_MS);

    return getMSTimeDiff(lastCastMs, getMSTime()) >= hold;
}

bool CastHuntersMarkAction::Execute(Event event)
{
    Unit* target = GetTarget();
    if (!target || !CastSpellAction::Execute(event))
        return false;

    uint32 const now = getMSTime();
    // Cast again on the same target while its mark would still run: someone dispelled it.
    if (lastCastMs && target->GetGUID() == lastTarget && getMSTimeDiff(lastCastMs, now) < MARK_DURATION_MS)
        strips = std::min<uint8>(strips + 1, 3);
    else
        strips = 0;

    lastTarget = target->GetGUID();
    lastCastMs = now;
    return true;
}

namespace
{
// v49 (PvP, not legacy): a Survival hunter keeps the fire traps' shared cooldown for Black Arrow (its strongest shot;
// the guides never trade it for a trap at the feet - Frost / Snake Trap do that job).
bool FireTrapSavedForBlackArrow(PlayerbotAI* botAI)
{
    return !botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(botAI->GetBot()) && botAI->HasSpell("black arrow");
}
}  // namespace

bool CastImmolationTrapAction::isUseful()
{
    Unit* target = GetTarget();
    return target && !botAI->HasSpell("explosive trap") && !FireTrapSavedForBlackArrow(botAI);
}

bool CastExplosiveTrapAction::isUseful()
{
    return !FireTrapSavedForBlackArrow(botAI) && CastSpellAction::isUseful();
}

bool CastVolleyAction::isUseful()
{
    return VolleyPvpAllowed(botAI, GetTarget()) && CastSpellAction::isUseful();
}

bool CastReadinessAction::isUseful()
{
    if (!CastBuffSpellAction::isUseful())
        return false;

    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
        return true;

    // v51: also a second Silencing Shot on a critical cast, or a second Scatter + Freezing Arrow on the melee on the
    // hunter once it spent its PvP trinket (video notes).
    return ReadinessPvpDefensiveDue(botAI) || ReadinessPvpBurstDue(botAI) ||
           ai::pvp::hunter::ReadinessSilenceDue(botAI) || ai::pvp::hunter::ReadinessRetrapDue(botAI);
}

bool CastFlareOnStealthAction::isUseful() { return FindPvpFlareTarget(botAI) != nullptr; }

bool CastFlareOnStealthAction::Execute(Event /*event*/)
{
    Unit* hidden = FindPvpFlareTarget(botAI);
    uint32 const spellId = AI_VALUE2(uint32, "spell id", "flare");
    if (!hidden || !spellId)
        return false;

    return botAI->CastSpell(spellId, hidden->GetPositionX(), hidden->GetPositionY(), hidden->GetPositionZ());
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
    float facing = bot->GetAngle(target);
    if (DisengageLeavesDuelArea(bot, facing))
        return false;
    bot->SetOrientation(facing);
    if (facing != bot->GetAngle(target))
        bot->SetFacingTo(facing);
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

// ---- PvP round 4 ----------------------------------------------------------------------------------------------------

namespace
{
constexpr uint32 HUNTER_PET_COMMAND_INTERVAL_MS = 1500;
constexpr uint32 PET_CONTROL_RETRY_MS = 1000;
}  // namespace

Unit* CastScatterShotOnMeleeAction::GetTarget() { return FindScatterShotPeelTarget(botAI); }

bool CastScatterShotOnMeleeAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

Unit* CastFreezingArrowOnHealerAction::GetTarget() { return FindFreezingArrowHealerTarget(botAI); }

bool CastFreezingArrowOnHealerAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

bool HunterPetAttackPvpAction::isUseful()
{
    if (getMSTime() < nextCommandMs)
        return false;

    Unit* desired = FindHunterPetPvpTarget(botAI);
    Pet* pet = desired ? bot->GetPet() : nullptr;
    return pet && pet->GetVictim() != desired;
}

bool HunterPetAttackPvpAction::Execute(Event /*event*/)
{
    Unit* target = FindHunterPetPvpTarget(botAI);
    Pet* pet = target ? bot->GetPet() : nullptr;
    if (!pet || !pet->AI() || !pet->GetCharmInfo() || pet->GetVictim() == target)
        return false;

    nextCommandMs = getMSTime() + HUNTER_PET_COMMAND_INTERVAL_MS;

    // Same command as "pet attack" (PetAttackAction): the core PetAI never leaves a living victim on its own.
    pet->ClearUnitState(UNIT_STATE_FOLLOW);
    pet->AttackStop();
    pet->SetTarget(target->GetGUID());
    pet->GetCharmInfo()->SetIsCommandAttack(true);
    pet->GetCharmInfo()->SetIsAtStay(false);
    pet->GetCharmInfo()->SetIsFollowing(false);
    pet->GetCharmInfo()->SetIsCommandFollow(false);
    pet->GetCharmInfo()->SetIsReturning(false);
    pet->AI()->AttackStart(target);

    // v55 (Jess guide): the pet sprints to a far peel target (the melee on the hunter / our healer) for its stun / root.
    if (target == FindHunterPetPeelTarget(botAI))
        ai::pvp::hunter::PetDashTo(pet, target);
    return true;
}

bool PetControlOnMeleeAction::isUseful()
{
    if (getMSTime() < nextTryMs)
        return false;

    Pet* pet = bot->GetPet();
    Unit* melee = pet ? FindHunterPetPeelTarget(botAI) : nullptr;
    return melee && FindReadyPetControlSpell(pet, melee) != 0;
}

bool PetControlOnMeleeAction::Execute(Event /*event*/)
{
    Pet* pet = bot->GetPet();
    Unit* melee = pet ? FindHunterPetPeelTarget(botAI) : nullptr;
    uint32 const spellId = melee ? FindReadyPetControlSpell(pet, melee) : 0;
    if (!spellId)
        return false;

    if (pet->CastSpell(melee, spellId, false) != SPELL_CAST_OK)
    {
        nextTryMs = getMSTime() + PET_CONTROL_RETRY_MS;  // a cast the core refuses is not retried every tick
        return false;
    }

    // A direct creature cast starts no cooldown (see CastGnawAction): start it like the pet-cast opcode does.
    pet->AddSpellCooldown(spellId, 0, 0);
    return true;
}

bool HunterPetGrowlOffAction::Execute(Event /*event*/)
{
    Pet* pet = bot->GetPet();
    if (!pet || pet->getPetType() != HUNTER_PET || !ShouldHunterPetGrowlBeOff(botAI))
        return false;

    bool toggled = false;
    for (auto const& [spellId, petSpell] : pet->m_spells)
    {
        if (petSpell.state == PETSPELL_REMOVED || petSpell.active != ACT_ENABLED)
            continue;

        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        if (!info || !IsHunterPetGrowl(info))
            continue;

        pet->ToggleAutocast(info, false);
        toggled = true;
    }

    return toggled;
}

bool FeignDeathStandUpAction::isUseful() { return bot->HasAuraType(SPELL_AURA_FEIGN_DEATH); }

bool FeignDeathStandUpAction::Execute(Event /*event*/)
{
    bot->RemoveAurasByType(SPELL_AURA_FEIGN_DEATH);
    bot->SetStandState(UNIT_STAND_STATE_STAND);
    return true;
}

bool CastBestialWrathAction::isUseful()
{
    if (!CastBuffUsableWhileControlledAction::isUseful())
        return false;

    // The Beast Within: Bestial Wrath breaks a stun / fear, so under control it is never held.
    return bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || ai::pvp::BurstWindowOpen(botAI);
}

// ---- v54: Tranquilizing Shot discipline (PvP, not legacy) -----------------------------------------------------------

uint32 CastTranquilizingShotAction::PvpBuffToStrip(Unit* target)
{
    if (ai::pvp::OffensiveDispelHeld(botAI))
        return 0;

    if (Aura* magic = ai::pvp::FindOffensiveDispelBuff(botAI, target, "tranquilizing shot", &memory))
        return magic->GetId();

    Aura* enrage = ai::pvp::FindHighValueEnrage(bot, target);
    return enrage && memory.Allows(target, enrage->GetId()) ? enrage->GetId() : 0;
}

bool CastTranquilizingShotAction::isUseful()
{
    if (!CastSpellAction::isUseful())
        return false;

    Unit* target = GetTarget();
    if (!target || !target->IsPlayer() || botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
        return true;

    return PvpBuffToStrip(target) != 0;
}

bool CastTranquilizingShotAction::Execute(Event event)
{
    Unit* target = GetTarget();
    uint32 const buffSpellId = target && target->IsPlayer() && !botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot)
                                   ? PvpBuffToStrip(target)
                                   : 0;
    if (!CastSpellAction::Execute(event))
        return false;

    if (buffSpellId)
        memory.Note(target, buffSpellId);
    return true;
}

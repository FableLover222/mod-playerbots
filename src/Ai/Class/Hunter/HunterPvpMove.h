/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HUNTERPVPMOVE_H
#define PLAYERBOTS_HUNTERPVPMOVE_H

#include "GenericSpellActions.h"
#include "HunterTriggers.h"
#include "Log.h"
#include "MotionMaster.h"
#include "Pet.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PvpTriggers.h"
#include "PvpUtils.h"
#include "ObjectAccessor.h"
#include "ServerFacade.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Trigger.h"
#include <algorithm>
#include <string>

// ---- Hunter PvP v52: constant movement against melee, healer peels, own-CC discipline -------------------------------
// Owner: "the hunter is constantly moving, especially against melee - simple arcs left, right, back - and stops exactly
// when needed". Never for legacy bots; every check needs PvP combat (ai::pvp::hunter::move::Active).
//  - Move threat: the closest enemy melee player (by spec) inside the 8 yd dead zone (any state: no shot inside 5 yd),
//    or free (not rooted / stunned / feared / disoriented / frozen), aiming at the hunter and able to reach it during an
//    Aimed Shot cast (its current run speed - snares count - times the cast, plus 5 yd).
//  - While there is one: "hunter kite" zigzags away (alternating left / right arcs, 7 yd, every 1.8 s; a full-speed
//    melee in contact: wide 5 yd arcs every 1.5 s), staying within 35 yd / line of sight of the kill target, in range
//    of our healer (KeepsArenaHealerRange) and away from the other enemies; it backpedals when that keeps the kill
//    target in the cast arc. Instants (Arcane, Chimera, Kill Shot, Serpent, Silencing, Concussive, Wing Clip, traps,
//    Disengage) fire between / during the steps; Aimed Shot and Steady Shot are held.
//  - No move threat: the hunter stands and hard-casts. A step never starts during a cast (casts are never cut).
//  - v61: the steps only run when they gain distance (MeleeBranch::Kite, see ClassifyMeleeThreat below): no lateral
//    contact arcs and no backpedal any more; a free full-speed melee is fought where the hunter stands.
namespace ai::pvp::hunter::move
{
constexpr float THREAT_SCAN_RANGE = 30.0f;
constexpr float DEAD_ZONE = 8.0f;              // a melee this close: step out (no ranged shot inside 5 yd)
constexpr float CLOSE_BUFFER = 5.0f;           // melee reach plus a reaction margin
constexpr uint32 AIMED_SHOT_PLAN_MS = 2300;    // the cast the movement plans around (hasted Aimed Shot)
constexpr float KILL_TARGET_RANGE = 35.0f;
constexpr float STEP = 7.0f;                   // ~1 s of running: an auto shot / instant fits between steps
constexpr uint32 STEP_INTERVAL_MS = 1800;
constexpr float HEALER_PEEL_RANGE = 35.0f;     // Concussive Shot / Freezing Arrow range
constexpr float HEALER_PEEL_HEALTH = 95.0f;    // any melee on our healer is peeled with the cheap tools
constexpr float FREEZE_PEEL_HEALTH = 75.0f;    // Freezing Arrow on the healer's melee below this
constexpr float FREEZE_PEEL_KILL_TARGET_HEALTH = 50.0f;  // ... on our own kill target only below this
constexpr uint32 HOLD_FIRE_INTERVAL_MS = 1000;

// v55 stop-and-go (Jess guide: "Auto Shot only fires while you are standing"). In this core the auto shot is instant
// but Spell::CheckCast fails it while the player moves (SPELL_FAILED_MOVING) and the ranged swing timer stays at 0
// until the hunter stops - every step that runs over the swing loses that much auto-shot time. So a kite step is sized
// to end before the next swing, and the hunter stands (facing the target) while the swing is due.
constexpr int32 SWING_STAND_WINDOW_MS = 250;    // the swing is this close: stand for it
constexpr int32 SWING_STEP_MARGIN_MS = 200;     // a step ends this long before the swing
constexpr uint32 SWING_STAND_MAX_MS = 700;      // a swing that does not go out (line of sight...) is not waited for
constexpr uint32 SWING_STAND_MAX_CLOSE_MS = 350;  // ... with a free melee inside the dead zone
constexpr float SWING_MIN_STEP = 3.0f;          // a shorter step is not worth the lost swing: wait for the shot first
constexpr float AUTO_SHOT_MIN_RANGE = 5.0f;
constexpr float AUTO_SHOT_MAX_RANGE = 41.0f;    // 35 yd + Hawk Eye
constexpr uint32 SWING_STEP_SLACK_MS = 150;     // the next step decision comes right after the step ends

inline bool Active(PlayerbotAI* botAI) { return !botAI->IsLegacyPvp() && IsInPvpCombat(botAI->GetBot()); }

// `melee` can reach the hunter within `castMs` (rooted / controlled ones cannot).
inline bool CanCloseWithin(Player* bot, Unit* melee, uint32 castMs)
{
    if (IsHardControlled(melee))
        return false;

    float const reach = melee->GetSpeed(MOVE_RUN) * float(castMs) / float(IN_MILLISECONDS) + CLOSE_BUFFER;
    return bot->GetDistance(melee) <= reach;
}

// The closest enemy melee player the hunter must move from (see the header comment), or nullptr.
inline Unit* FindMoveThreat(PlayerbotAI* botAI, uint32 castMs = AIMED_SHOT_PLAN_MS)
{
    Player* bot = botAI->GetBot();
    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();

    Unit* closest = nullptr;
    float closestDistance = THREAT_SCAN_RANGE;
    for (ObjectGuid const& guid : enemies)
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsInWorld() || enemy->GetMapId() != bot->GetMapId() ||
            !enemy->IsHostileTo(bot) || !PlayerbotAI::IsMelee(enemy, true))
            continue;

        float const distance = bot->GetDistance(enemy);
        if (distance > closestDistance)
            continue;

        bool const deadZone = distance <= DEAD_ZONE;
        if (!deadZone && !(IsTargeting(enemy, bot) && CanCloseWithin(bot, enemy, castMs)))
            continue;

        closest = enemy;
        closestDistance = distance;
    }

    return closest;
}

// Aimed Shot / Steady Shot (cast-time shots) may start: no move threat for a cast of `castMs`.
inline bool HardcastSafe(PlayerbotAI* botAI, uint32 castMs) { return !FindMoveThreat(botAI, castMs); }

// ---- v61: kite only when it gains distance; fight a free full-speed melee in contact ----------------------------------
// Owner report (open world, BM vs warrior): the hunter backpedalled from a full-speed warrior (back speed 4.5 yd/s
// against 7) in v52 / v55 lateral contact arcs, never auto-attacked in melee and never shot, while its pet nearly killed
// the warrior. Moving from a melee that runs as fast as the hunter gains nothing and costs every swing / shot. Now:
//  - Kite (face away, run forwards; v55 stop-and-go on the auto-shot swing) only when the melee is rooted / stunned /
//    feared / incapacitated, or the hunter is clearly faster (Wing Clip, Concussive, Frost Trap, Hamstring on our side
//    removed...: current run speeds compared, snares included).
//  - A free full-speed melee: no step at all. In melee reach the hunter faces it and auto-attacks, Raptor Strike /
//    Mongoose Bite, Kill Command / pet as usual; the gap tools (Wing Clip 38, Disengage 37.5, Frost Trap 40.6, Scatter,
//    pet root / Intimidation, Deterrence) keep their own triggers above it. Wing Clip turns it into a kite.
//  - Deterrence up and a free melee: stand facing it (the parry / deflect work from the front only; a run exposes the
//    back and gains nothing), the pet keeps hitting, Mend Pet / traps go out. A slowed one: run forwards (real distance).
constexpr float SPEED_EDGE = 1.1f;  // the hunter's run speed above the melee's by this factor: a kite gains distance

enum class MeleeBranch
{
    None,            // no move threat
    Kite,            // the melee is controlled / slower: run forwards, shoot between the steps
    Fight,           // a free full-speed melee: stand, melee it in reach / shoot it outside 5 yd, gap tools first
    DeterrenceHold   // Deterrence up, a free melee: stand and face it
};

inline char const* MeleeBranchName(MeleeBranch branch)
{
    switch (branch)
    {
        case MeleeBranch::Kite:
            return "kite";
        case MeleeBranch::Fight:
            return "fight";
        case MeleeBranch::DeterrenceHold:
            return "deterrence-hold";
        default:
            return "none";
    }
}

// Running away from `melee` gains distance: it is rooted / stunned / feared / incapacitated, or slower than the hunter.
inline bool KiteGainsDistance(Player* bot, Unit* melee)
{
    if (IsHardControlled(melee))
        return true;

    float const mine = bot->GetSpeed(MOVE_RUN);
    float const theirs = melee->GetSpeed(MOVE_RUN);
    return mine > theirs * SPEED_EDGE;
}

// What the hunter does about its move threat (`melee` receives it, nullptr with None). PvP only (Active).
inline MeleeBranch ClassifyMeleeThreat(PlayerbotAI* botAI, Unit*& melee)
{
    melee = Active(botAI) ? FindMoveThreat(botAI) : nullptr;
    if (!melee)
        return MeleeBranch::None;

    Player* bot = botAI->GetBot();
    if (KiteGainsDistance(bot, melee))
        return MeleeBranch::Kite;

    return bot->HasAura(SPELL_DETERRENCE) ? MeleeBranch::DeterrenceHold : MeleeBranch::Fight;
}

// The free full-speed melee in the hunter's melee reach (Fight / DeterrenceHold), or nullptr.
inline Unit* FindContactMelee(PlayerbotAI* botAI, MeleeBranch* branchOut = nullptr)
{
    Unit* melee = nullptr;
    MeleeBranch const branch = ClassifyMeleeThreat(botAI, melee);
    if (branchOut)
        *branchOut = branch;

    if (branch != MeleeBranch::Fight && branch != MeleeBranch::DeterrenceHold)
        return nullptr;

    Player* bot = botAI->GetBot();
    if (!bot->IsWithinMeleeRange(melee) || !bot->IsWithinLOSInMap(melee) || !bot->IsValidAttackTarget(melee) ||
        HasTeamBreakableControl(bot, melee))
        return nullptr;

    return melee;
}

// The hunter's kill target can take Auto Shot / instants now: alive, 5-41 yd, in line of sight. A hunter with a melee
// in contact keeps shooting such a kill target (the auto-shot minimum range is to the shot target) instead of turning
// its auto attack onto the melee.
inline bool KillTargetShootable(Player* bot, Unit* target)
{
    if (!target || !target->IsAlive() || !target->IsInWorld() || !target->IsInMap(bot))
        return false;

    float const distance = bot->GetDistance(target);
    return distance >= AUTO_SHOT_MIN_RANGE && distance <= AUTO_SHOT_MAX_RANGE && bot->IsWithinLOSInMap(target);
}

// The contact melee the hunter should auto-attack / Raptor Strike (Fight only): the kill target itself, or any contact
// melee while the kill target cannot be shot. nullptr otherwise.
inline Unit* FindMeleeSwingTarget(PlayerbotAI* botAI)
{
    MeleeBranch branch = MeleeBranch::None;
    Unit* melee = FindContactMelee(botAI, &branch);
    if (!melee || branch != MeleeBranch::Fight)
        return nullptr;

    Player* bot = botAI->GetBot();
    if (bot->HasUnitFlag(UNIT_FLAG_PACIFIED))
        return nullptr;

    Unit* kill = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (kill && kill != melee && KillTargetShootable(bot, kill))
        return nullptr;

    return melee;
}

// PvP movement debug ("debug move" strategy, non-combat set): one line per branch change.
inline void LogMeleeBranch(PlayerbotAI* botAI, MeleeBranch branch, Unit* melee, uint8& last, char const* what)
{
    if (uint8(branch) == last)
        return;

    last = uint8(branch);
    if (!botAI->HasStrategy("debug move", BOT_STATE_NON_COMBAT))
        return;

    Player* bot = botAI->GetBot();
    LOG_INFO("playerbots", "hunter pvp move [{}] {}: branch {} vs {} dist {:.1f} speed {:.1f}/{:.1f} deterrence {}",
             what, bot->GetName(), MeleeBranchName(branch), melee ? melee->GetName() : "-",
             melee ? bot->GetDistance(melee) : 0.0f, bot->GetSpeed(MOVE_RUN), melee ? melee->GetSpeed(MOVE_RUN) : 0.0f,
             bot->HasAura(SPELL_DETERRENCE) ? 1 : 0);
}

// The cast time of the bot's `spell` (0 when unknown).
inline uint32 CastTimeOf(PlayerbotAI* botAI, std::string const& spell)
{
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info ? uint32(std::max<int32>(0, int32(info->CalcCastTime(botAI->GetBot())))) : 0;
}

// PvP (not legacy): a cast-time shot must wait while the hunter has to keep moving.
inline bool HoldHardcast(PlayerbotAI* botAI, std::string const& spell)
{
    if (!Active(botAI))
        return false;

    uint32 const castMs = CastTimeOf(botAI, spell);
    return castMs > 0 && !HardcastSafe(botAI, std::max(castMs, uint32(500)));
}

// The enemy melee player on our healer to peel (any health below HEALER_PEEL_HEALTH), not hard-controlled, or nullptr.
inline Unit* FindHealerMelee(PlayerbotAI* botAI, float range = HEALER_PEEL_RANGE, float health = HEALER_PEEL_HEALTH)
{
    if (!Active(botAI))
        return nullptr;

    Unit* melee = FindMeleeOnPressuredHealer(botAI, range, health);
    return melee && !IsHardControlled(melee) ? melee : nullptr;
}

// Freezing Arrow on the melee beating our healer: healer below FREEZE_PEEL_HEALTH, nothing ticking on the melee (a
// tick breaks the trap), DR allows; our own kill target only while the healer is below FREEZE_PEEL_KILL_TARGET_HEALTH.
inline Unit* FindFreezingArrowHealerMelee(PlayerbotAI* botAI)
{
    if (!Active(botAI))
        return nullptr;

    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "freezing arrow")->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    Player* bot = botAI->GetBot();
    if (!info || bot->HasSpellCooldown(spellId))
        return nullptr;

    Unit* melee = FindHealerMelee(botAI, HEALER_PEEL_RANGE, FREEZE_PEEL_HEALTH);
    if (!melee || !DrAllowsSpell(melee, info) || melee->HasAuraType(SPELL_AURA_PERIODIC_DAMAGE) ||
        melee->HasAuraType(SPELL_AURA_PERIODIC_LEECH) || melee->HasAuraType(SPELL_AURA_PERIODIC_DAMAGE_PERCENT) ||
        IsDamageImmuneTurtle(melee))
        return nullptr;

    if (melee == botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get())
    {
        Unit* victim = melee->GetVictim();
        if (!victim || victim->GetHealthPct() >= FREEZE_PEEL_KILL_TARGET_HEALTH)
            return nullptr;
    }

    return melee;
}

// Our auto shot / pet is hitting an enemy that our side holds in a damage-breakable control or a fear (Psychic Scream,
// Freezing Trap, Scatter...) and that is not low enough to finish (IsPoorPvpTarget's 25% exception).
inline bool HittingTeamControl(Player* bot, Unit* target)
{
    return target && target->IsAlive() && HasTeamBreakableControl(bot, target) &&
           target->GetHealthPct() >= BREAKABLE_CC_FINISH_HEALTH;
}

inline Unit* AutoShotTarget(Player* bot)
{
    Spell* autoShot = bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL);
    return autoShot ? autoShot->m_targets.GetUnitTarget() : nullptr;
}

// The unit our Auto Shot is shooting when the next swing can actually go out once the hunter stands: alive, 5-41 yd,
// in line of sight, not pacified (Deterrence) - or nullptr.
inline Unit* LiveAutoShotTarget(Player* bot)
{
    Unit* target = AutoShotTarget(bot);
    if (!target || !target->IsAlive() || !target->IsInWorld() || !target->IsInMap(bot) ||
        bot->HasUnitFlag(UNIT_FLAG_PACIFIED))
        return nullptr;

    float const distance = bot->GetDistance(target);
    if (distance < AUTO_SHOT_MIN_RANGE || distance > AUTO_SHOT_MAX_RANGE || !bot->IsWithinLOSInMap(target))
        return nullptr;

    return target;
}

// v55 Disengage toward the team (Jess guide: "turn your back to your teammates, jump and Disengage"): Disengage leaps
// backwards, so the hunter faces away from the landing direction. The landing direction is the straight line away
// from the melee turned toward our healer (else the centre of the group members in range) by at most 70 degrees - never
// over or past the melee. No member farther than DISENGAGE_TEAM_MIN_RANGE: straight away.
constexpr float DISENGAGE_TEAM_RANGE = 60.0f;
constexpr float DISENGAGE_TEAM_MIN_RANGE = 8.0f;
constexpr float DISENGAGE_MAX_TURN = 1.22f;  // 70 degrees

inline float DisengageFacing(Player* bot, Unit* melee)
{
    float const away = melee->GetAngle(bot);
    float const straight = Position::NormalizeOrientation(away + static_cast<float>(M_PI));

    Unit* anchor = nullptr;
    float sumX = 0.0f;
    float sumY = 0.0f;
    uint32 count = 0;
    for (Player* member : GroupMembersInRange(bot, DISENGAGE_TEAM_RANGE, false))
    {
        if (!member->IsAlive())
            continue;

        if (PlayerbotAI::IsHeal(member, true) && (!anchor || bot->GetDistance(member) < bot->GetDistance(anchor)))
            anchor = member;

        sumX += member->GetPositionX();
        sumY += member->GetPositionY();
        ++count;
    }

    float toTeam = 0.0f;
    if (anchor && bot->GetExactDist2d(anchor) > DISENGAGE_TEAM_MIN_RANGE)
        toTeam = bot->GetAngle(anchor);
    else if (count)
    {
        float const x = sumX / float(count);
        float const y = sumY / float(count);
        if (bot->GetExactDist2d(x, y) <= DISENGAGE_TEAM_MIN_RANGE)
            return straight;
        toTeam = bot->GetAngle(x, y);
    }
    else
        return straight;

    float diff = Position::NormalizeOrientation(toTeam - away);
    if (diff > static_cast<float>(M_PI))
        diff -= 2.0f * static_cast<float>(M_PI);
    diff = std::clamp(diff, -DISENGAGE_MAX_TURN, DISENGAGE_MAX_TURN);

    return Position::NormalizeOrientation(away + diff + static_cast<float>(M_PI));
}

// Milliseconds until the next ranged swing (<= 0: due now).
inline int32 RangedSwingDueMs(Player* bot) { return bot->getAttackTimer(RANGED_ATTACK); }

// v55 (Jess guide): Auto Shot at a shadow priest in Dispersion - stop it; the ranged swing timer keeps running, so the
// shot is stored and goes out with the Chimera Shot when Dispersion ends.
inline bool AutoShotWasted(Unit* target)
{
    return target && target->IsAlive() && target->HasAura(SPELL_DISPERSION);
}

inline bool HoldFireDue(PlayerbotAI* botAI)
{
    if (!Active(botAI))
        return false;

    Player* bot = botAI->GetBot();
    if (HittingTeamControl(bot, AutoShotTarget(bot)) || AutoShotWasted(AutoShotTarget(bot)))
        return true;

    // The pet: only when the pet finder has nowhere else to send it ("pvp hunter pet target" retargets otherwise).
    Pet* pet = bot->GetPet();
    return pet && pet->IsAlive() && HittingTeamControl(bot, pet->GetVictim()) && !FindHunterPetPvpTarget(botAI);
}
}  // namespace ai::pvp::hunter::move

// An enemy melee player beats on our healer: Concussive Shot / Wing Clip on it ("concussive shot on melee" / "wing clip
// on melee" fall back to that melee when none is on the hunter).
class PvpHunterPeelHealerTrigger : public Trigger
{
public:
    PvpHunterPeelHealerTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp hunter peel healer") {}

    bool IsActive() override { return ai::pvp::hunter::move::FindHealerMelee(botAI) != nullptr; }
};

class PvpFreezingArrowHealerMeleeTrigger : public Trigger
{
public:
    PvpFreezingArrowHealerMeleeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp freezing arrow on healer melee") {}

    bool IsActive() override { return ai::pvp::hunter::move::FindFreezingArrowHealerMelee(botAI) != nullptr; }
};

class CastFreezingArrowOnHealerMeleeAction : public CastSpellAction
{
public:
    CastFreezingArrowOnHealerMeleeAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "freezing arrow") {}

    std::string const getName() override { return "freezing arrow on healer melee"; }
    Unit* GetTarget() override { return ai::pvp::hunter::move::FindFreezingArrowHealerMelee(botAI); }
    bool isUseful() override { return GetTarget() && CastSpellAction::isUseful(); }
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

// Auto Shot / the pet on an enemy in our own breakable CC (Psychic Scream...): stop.
class PvpHunterHoldFireTrigger : public Trigger
{
public:
    PvpHunterHoldFireTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp hunter hold fire") {}

    bool IsActive() override { return ai::pvp::hunter::move::HoldFireDue(botAI); }
};

// Stops Auto Shot at the controlled enemy and pulls the pet back (/petfollow) when it has nothing else to attack.
class HunterHoldFireAction : public Action
{
public:
    HunterHoldFireAction(PlayerbotAI* botAI) : Action(botAI, "pvp hunter hold fire") {}

    bool isUseful() override
    {
        return getMSTime() >= nextMs && ai::pvp::hunter::move::HoldFireDue(botAI);
    }

    bool Execute(Event /*event*/) override
    {
        using namespace ai::pvp::hunter::move;
        nextMs = getMSTime() + HOLD_FIRE_INTERVAL_MS;

        bool done = false;
        if (HittingTeamControl(bot, AutoShotTarget(bot)) || AutoShotWasted(AutoShotTarget(bot)))
        {
            bot->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
            done = true;
        }

        Pet* pet = bot->GetPet();
        if (pet && pet->IsAlive() && HittingTeamControl(bot, pet->GetVictim()) && !FindHunterPetPvpTarget(botAI))
        {
            botAI->PetFollow();
            done = true;
        }

        return done;
    }

private:
    uint32 nextMs = 0;
};

// v61: a free full-speed melee in the hunter's melee reach (Fight / DeterrenceHold, see ClassifyMeleeThreat).
class PvpHunterMeleeContactTrigger : public Trigger
{
public:
    PvpHunterMeleeContactTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp hunter melee contact") {}

    bool IsActive() override { return ai::pvp::hunter::move::FindContactMelee(botAI) != nullptr; }
};

// v61: never stand idle in melee reach. Fight: face the contact melee and switch the auto attack on it (the generic
// AttackAction picks melee or ranged mode once, at target selection, so a hunter that targeted the melee at range never
// swung once it arrived). Deterrence: only face it (parry / deflect work from the front). Fires only when something is
// off (facing, auto attack), so it costs one tick per change.
class HunterMeleeContactAction : public Action
{
public:
    HunterMeleeContactAction(PlayerbotAI* botAI) : Action(botAI, "hunter melee contact") {}

    bool isUseful() override
    {
        using namespace ai::pvp::hunter::move;
        MeleeBranch branch = MeleeBranch::None;
        Unit* melee = FindContactMelee(botAI, &branch);
        // A flag carrier keeps running to its capture (that movement is not ours to stop); a Disengage leap
        // (controlled motion) and a cast in progress are never cut.
        if (!melee || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || bot->IsNonMeleeSpellCast(false, false, true) ||
            bot->GetMotionMaster()->GetMotionSlotType(MOTION_SLOT_CONTROLLED) != NULL_MOTION_TYPE ||
            PlayerHasFlag::IsCapturingFlag(bot))
            return false;

        bool const facing = bot->HasInArc(CAST_ANGLE_IN_FRONT, melee);
        if (branch == MeleeBranch::DeterrenceHold)
            return !facing;

        Unit* swing = FindMeleeSwingTarget(botAI);
        if (!swing)
            return false;  // the kill target can be shot: Auto Shot / instants on it

        return !facing || bot->GetVictim() != swing || !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING);
    }

    bool Execute(Event /*event*/) override
    {
        using namespace ai::pvp::hunter::move;
        MeleeBranch branch = MeleeBranch::None;
        Unit* melee = FindContactMelee(botAI, &branch);
        if (!melee)
            return false;

        LogMeleeBranch(botAI, branch, melee, lastBranch, "contact");

        Unit* face = branch == MeleeBranch::Fight ? FindMeleeSwingTarget(botAI) : melee;
        if (!face)
            return false;

        if (bot->isMoving())
            bot->StopMoving();
        if (!bot->HasInArc(CAST_ANGLE_IN_FRONT, face))
            ServerFacade::instance().SetFacingTo(bot, face);

        if (branch == MeleeBranch::DeterrenceHold)
            return true;

        if (bot->GetVictim() != face || !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
        {
            bot->SetSelection(face->GetGUID());
            bot->Attack(face, true);
        }

        return true;
    }

private:
    uint8 lastBranch = 0;  // MeleeBranch, for the debug line
};

// v61: Mongoose Bite / Raptor Strike on the contact melee the hunter auto-attacks (FindMeleeSwingTarget), whatever the
// kill target value says ("enemy within melee" only looks at the current target).
class CastMongooseBiteOnMeleeAction : public CastSpellAction
{
public:
    CastMongooseBiteOnMeleeAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "mongoose bite") {}

    std::string const getName() override { return "mongoose bite on melee"; }
    Unit* GetTarget() override { return ai::pvp::hunter::move::FindMeleeSwingTarget(botAI); }
    bool isUseful() override { return GetTarget() && CastSpellAction::isUseful(); }
};

class CastRaptorStrikeOnMeleeAction : public CastSpellAction
{
public:
    CastRaptorStrikeOnMeleeAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "raptor strike") {}

    std::string const getName() override { return "raptor strike on melee"; }
    Unit* GetTarget() override { return ai::pvp::hunter::move::FindMeleeSwingTarget(botAI); }

    // Raptor Strike goes out with the next swing: only on the unit the auto attack is already swinging at.
    bool isUseful() override
    {
        Unit* target = GetTarget();
        return target && bot->GetVictim() == target && bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING) &&
               CastSpellAction::isUseful();
    }
};

#endif

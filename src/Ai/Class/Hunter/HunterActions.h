/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HUNTERACTIONS_H
#define PLAYERBOTS_HUNTERACTIONS_H

#include "AiObject.h"
#include "Event.h"
#include "GenericSpellActions.h"
#include "MovementActions.h"
#include "PvpOffensiveDispel.h"
#include "Unit.h"

class PlayerbotAI;
class Unit;

// ---- PvP actions (targets come from the PvP finders in HunterTriggers.h) ----

// Freezing Arrow on the spot of the enemy player our Scatter Shot disoriented.
class CastFreezingArrowOnScatteredAction : public CastSpellAction
{
public:
    CastFreezingArrowOnScatteredAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "freezing arrow") {}

    std::string const getName() override { return "freezing arrow on scattered"; }
    Unit* GetTarget() override;
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

// Viper Sting on an enemy healer that is not the current target.
class CastViperStingOnHealerAction : public CastSpellAction
{
public:
    CastViperStingOnHealerAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "viper sting") {}

    std::string const getName() override { return "viper sting on healer"; }
    Unit* GetTarget() override;
};

// Wing Clip on the enemy player in melee on the hunter (the current target may be someone else).
class CastWingClipOnMeleeAction : public CastSpellAction
{
public:
    CastWingClipOnMeleeAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "wing clip") {}

    std::string const getName() override { return "wing clip on melee"; }
    Unit* GetTarget() override;
    bool isUseful() override;
};

// Disengage away from a slowed / controlled enemy player in melee (leaps away from what the hunter faces).
class CastDisengageFromMeleeAction : public CastSpellAction
{
public:
    CastDisengageFromMeleeAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "disengage") {}

    std::string const getName() override { return "disengage from melee"; }
    Unit* GetTarget() override;
    bool isUseful() override;
    bool Execute(Event event) override;

private:
    uint32 freeContactSinceMs = 0;  // v61: a free full-speed melee in contact since (PvP, not legacy)
};

class CastMastersCallAction : public CastSpellAction
{
public:
    CastMastersCallAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "master's call") {}

    std::string const GetTargetName() override { return "self target"; }
};

// PvP round 2: Scare Beast on a druid in beast form attacking us (FindPvpScareBeastTarget).
class CastScareBeastPvpAction : public CastSpellAction
{
public:
    CastScareBeastPvpAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "scare beast") {}

    std::string const getName() override { return "scare beast on feral"; }
    Unit* GetTarget() override;
    bool isUseful() override;
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

// PvP: Concussive Shot on the unslowed melee player closing on the hunter (outside the 5 yd minimum range).
class CastConcussiveShotOnMeleeAction : public CastSpellAction
{
public:
    CastConcussiveShotOnMeleeAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "concussive shot") {}

    std::string const getName() override { return "concussive shot on melee"; }
    Unit* GetTarget() override;
    bool isUseful() override;
};

// PvP: step away at an angle (keeping line of sight to the kill target) from a rooted / snared / controlled enemy
// player near the hunter, one 8 yd step at most every 1.8 s so shots land between steps.
class HunterKiteAction : public MovementAction
{
public:
    HunterKiteAction(PlayerbotAI* botAI) : MovementAction(botAI, "hunter kite") {}

    bool Execute(Event event) override;
    bool isUseful() override;

private:
    // v55 stop-and-go: what the auto-shot swing allows now (HunterPvpMove.h).
    enum class SwingPlan
    {
        Step,   // step (at most `maxStep` yards: it ends before the swing)
        Stand,  // the swing is due: stand for it
        Face    // stand, and turn to the auto-shot target first
    };

    SwingPlan PlanSwing(Unit* melee, float& maxStep);
    bool ZigzagStep(float maxStep);  // v52 (PvP, not legacy): HunterPvpMove.h

    uint32 nextStepMs = 0;
    uint32 swingStandSinceMs = 0;
    float zigzagSide = 1.0f;
    uint8 lastBranch = 0;  // v61: ai::pvp::hunter::move::MeleeBranch, for the "debug move" line
};

// ---- PvP round 4 (targets from the finders in HunterTriggers.h; never for legacy bots) ----

// Scatter Shot on the melee player on the hunter while Disengage is unavailable.
class CastScatterShotOnMeleeAction : public CastSpellAction
{
public:
    CastScatterShotOnMeleeAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "scatter shot") {}

    std::string const getName() override { return "scatter shot on melee"; }
    Unit* GetTarget() override;
    bool isUseful() override;
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

// Freezing Arrow on the enemy healer while our kill target is low.
// v49 (PvP, not legacy): Flare on the spot of a stealthed / invisible enemy player closing on the hunter or a group
// member (FindPvpFlareTarget). Flare is ground-targeted: cast at the player's position.
class CastFlareOnStealthAction : public Action
{
public:
    CastFlareOnStealthAction(PlayerbotAI* botAI) : Action(botAI, "flare on stealth") {}

    bool isUseful() override;
    bool Execute(Event event) override;
};

class CastFreezingArrowOnHealerAction : public CastSpellAction
{
public:
    CastFreezingArrowOnHealerAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "freezing arrow") {}

    std::string const getName() override { return "freezing arrow on healer"; }
    Unit* GetTarget() override;
    bool isUseful() override;
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

// Sends the pet to FindHunterPetPvpTarget (peel melee / kill target / enemy healer), at most every 1.5 s.
class HunterPetAttackPvpAction : public Action
{
public:
    HunterPetAttackPvpAction(PlayerbotAI* botAI) : Action(botAI, "hunter pet attack pvp") {}

    bool isUseful() override;
    bool Execute(Event event) override;

private:
    uint32 nextCommandMs = 0;
};

// The pet casts its ready root / stun (Pin, Web, Venom Web Spray, Ravage, Sonic Blast...) on the melee on the hunter.
// A pet spell through PlayerbotAI::CastSpell only toggles its autocast, so the pet casts it directly.
class PetControlOnMeleeAction : public Action
{
public:
    PetControlOnMeleeAction(PlayerbotAI* botAI) : Action(botAI, "pet control on melee") {}

    bool isUseful() override;
    bool Execute(Event event) override;

private:
    uint32 nextTryMs = 0;
};

// v48: turns the pet's Growl autocast off mid-fight (ShouldHunterPetGrowlBeOff: PvP, or a PvE group with a real tank).
class HunterPetGrowlOffAction : public Action
{
public:
    HunterPetGrowlOffAction(PlayerbotAI* botAI) : Action(botAI, "hunter pet growl off") {}

    bool Execute(Event event) override;
};

// Stand up right after Feign Death dropped the incoming casts.
class FeignDeathStandUpAction : public Action
{
public:
    FeignDeathStandUpAction(PlayerbotAI* botAI) : Action(botAI, "feign death stand up") {}

    bool isUseful() override;
    bool Execute(Event event) override;
};

// Buff and Out of Combat Spells

class CastTrueshotAuraAction : public CastBuffSpellAction
{
public:
    CastTrueshotAuraAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "trueshot aura") {}
};

class CastAspectOfTheDragonhawkAction : public CastBuffSpellAction
{
public:
    CastAspectOfTheDragonhawkAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "aspect of the dragonhawk") {}
};

class CastAspectOfTheHawkAction : public CastBuffSpellAction
{
public:
    CastAspectOfTheHawkAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "aspect of the hawk") {}
    bool isUseful() override;
};

class CastAspectOfTheMonkeyAction : public CastBuffSpellAction
{
public:
    CastAspectOfTheMonkeyAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "aspect of the monkey") {}
};

class CastAspectOfTheWildAction : public CastBuffSpellAction
{
public:
    CastAspectOfTheWildAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "aspect of the wild") {}
};

class CastAspectOfTheCheetahAction : public CastBuffSpellAction
{
public:
    CastAspectOfTheCheetahAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "aspect of the cheetah") {}
};

class CastAspectOfThePackAction : public CastBuffSpellAction
{
public:
    CastAspectOfThePackAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "aspect of the pack") {}
};

class CastAspectOfTheViperAction : public CastBuffSpellAction
{
public:
    CastAspectOfTheViperAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "aspect of the viper") {}
};

// Cooldown Spells

class CastRapidFireAction : public CastBuffSpellAction
{
public:
    CastRapidFireAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "rapid fire") {}
};

class CastDeterrenceAction : public CastBuffSpellAction
{
public:
    CastDeterrenceAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "deterrence") {}
};

class CastReadinessAction : public CastBuffSpellAction
{
public:
    CastReadinessAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "readiness") {}
    // v49 (PvP, not legacy): only the defensive or the burst reset (ReadinessPvpDefensiveDue / ReadinessPvpBurstDue) -
    // the "rapid fire" node's alternative spent it ~20 s into every v47 bench match just to recast Rapid Fire.
    bool isUseful() override;
};

class CastDisengageAction : public CastSpellAction
{
public:
    CastDisengageAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "disengage") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

// CC Spells

class CastScareBeastAction : public CastSpellAction
{
public:
    CastScareBeastAction(PlayerbotAI* botAI) :
        CastSpellAction(botAI, "scare beast") {}
};

class CastScareBeastCcAction : public CastSpellAction
{
public:
    // The spell must be "scare beast": with "scare beast on cc" as spell name the can-cast check resolved no
    // spell id and the action was never possible.
    CastScareBeastCcAction(PlayerbotAI* botAI) :
        CastSpellAction(botAI, "scare beast") {}
    std::string const getName() override { return "scare beast on cc"; }
    Value<Unit*>* GetTargetValue() override;
    bool Execute(Event event) override;
};

class CastFreezingTrap : public CastDebuffSpellAction
{
public:
    CastFreezingTrap(PlayerbotAI* botAI) :
        CastDebuffSpellAction(botAI, "freezing trap") {}
    Value<Unit*>* GetTargetValue() override;
};

class CastWyvernStingAction : public CastDebuffSpellAction
{
public:
    CastWyvernStingAction(PlayerbotAI* botAI) :
        CastDebuffSpellAction(botAI, "wyvern sting", true) {}
};

class CastSilencingShotAction : public CastSpellAction
{
public:
    CastSilencingShotAction(PlayerbotAI* botAI) :
        CastSpellAction(botAI, "silencing shot") {}
};

class CastSilencingShotOnEnemyHealerAction : public CastSpellOnEnemyHealerAction
{
public:
    CastSilencingShotOnEnemyHealerAction(PlayerbotAI* botAI) :
        CastSpellOnEnemyHealerAction(botAI, "silencing shot") {}
};

class CastConcussiveShotAction : public CastSnareSpellAction
{
public:
    CastConcussiveShotAction(PlayerbotAI* botAI) :
        CastSnareSpellAction(botAI, "concussive shot") {}
};

class CastIntimidationAction : public CastBuffSpellAction
{
public:
    CastIntimidationAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "intimidation", false, 5000) {}
    std::string const GetTargetName() override
    {
        return "pet target";
    }
};

// Threat Spells

class CastDistractingShotAction : public CastSpellAction
{
public:
    CastDistractingShotAction(PlayerbotAI* botAI) :
        CastSpellAction(botAI, "distracting shot") {}
};

class CastMisdirectionOnMainTankAction : public BuffOnMainTankAction
{
public:
    CastMisdirectionOnMainTankAction(PlayerbotAI* botAI) :
        BuffOnMainTankAction(botAI, "misdirection", true) {}
};

class CastFeignDeathAction : public CastBuffSpellAction
{
public:
    CastFeignDeathAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "feign death") {}
};

// Pet Spells

class FeedPetAction : public Action
{
public:
    FeedPetAction(PlayerbotAI* botAI) : Action(botAI, "feed pet") {}
    bool Execute(Event event) override;
};

class CastCallPetAction : public CastBuffSpellAction
{
public:
    CastCallPetAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "call pet") {}
};

class CastMendPetAction : public CastAuraSpellAction
{
public:
    CastMendPetAction(PlayerbotAI* botAI) : CastAuraSpellAction(botAI, "mend pet") {}
    std::string const GetTargetName() override
    {
        return "pet target";
    }
};

class CastRevivePetAction : public CastBuffSpellAction
{
public:
    CastRevivePetAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "revive pet") {}
};

class CastKillCommandAction : public CastBuffSpellAction
{
public:
    CastKillCommandAction(PlayerbotAI* botAI) :
        CastBuffSpellAction(botAI, "kill command", false, 5000) {}
    std::string const GetTargetName() override
    {
        return "pet target";
    }
};

// The core lets Bestial Wrath (19574) be cast while stunned/feared (it is a CC break with The Beast Within),
// but the generic can-cast check refused every cast under loss of control.
class CastBestialWrathAction : public CastBuffUsableWhileControlledAction
{
public:
    CastBestialWrathAction(PlayerbotAI* botAI) :
        CastBuffUsableWhileControlledAction(botAI, "bestial wrath") {}
    // v47: in PvP held for the burst window (ai::pvp::BurstWindowOpen); never held as a CC break.
    bool isUseful() override;
    std::string const GetTargetName() override
    {
        return "pet target";
    }
};

// Direct Damage Spells

class CastAutoShotAction : public CastSpellAction
{
public:
    CastAutoShotAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "auto shot") {}
    ActionThreatType getThreatType() override
    {
        return ActionThreatType::None;
    }
    bool isUseful() override;
};

// PvE: Survival only, at most 435 armor penetration rating. PvP (not legacy): every spec - the instant shot keeps the
// damage going while the hunter kites (Steady / Aimed Shot cast bars die to movement).
class CastArcaneShotAction : public CastSpellAction
{
public:
    CastArcaneShotAction(PlayerbotAI* botAI) :
        CastSpellAction(botAI, "arcane shot") {}
    bool isUseful() override;
};

class CastAimedShotAction : public CastSpellAction
{
public:
    CastAimedShotAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "aimed shot") {}
    bool isUseful() override;  // v52: held while the hunter must keep moving (PvP)
};

class CastChimeraShotAction : public CastSpellAction
{
public:
    CastChimeraShotAction(PlayerbotAI* botAI) :
        CastSpellAction(botAI, "chimera shot") {}
};

class CastSteadyShotAction : public CastSpellAction
{
public:
    CastSteadyShotAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "steady shot") {}
    bool isUseful() override;  // v52: held while the hunter must keep moving (PvP)
};

class CastKillShotAction : public CastSpellAction
{
public:
    CastKillShotAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "kill shot") {}
};

// DoT/Debuff Spells

class CastHuntersMarkAction : public CastDebuffSpellAction
{
public:
    CastHuntersMarkAction(PlayerbotAI* botAI) :
        CastDebuffSpellAction(botAI, "hunter's mark") {}
    // Bypasses the TTL check. v48 (PvP, not legacy): the v47 bench recast it 13 times a match (a global cooldown each)
    // because a Holy Paladin Cleansed it within ~2 s every time. A recast on the same target while its 5 min mark would
    // still run (it was dispelled) waits 15 s, then 30 s, then 60 s; a new target waits 10 s after the last mark.
    bool isUseful() override;
    bool Execute(Event event) override;

private:
    ObjectGuid lastTarget;
    uint32 lastCastMs = 0;
    uint8 strips = 0;
};

// v54 (PvP, not legacy, enemy player): only on a buff the offensive dispel rules take, backing off from a buff it already
// went for on that target (PvpOffensiveDispel.h). PvE unchanged.
class CastTranquilizingShotAction : public CastSpellAction
{
public:
    CastTranquilizingShotAction(PlayerbotAI* botAI) :
        CastSpellAction(botAI, "tranquilizing shot") {}

    bool isUseful() override;
    bool Execute(Event event) override;

private:
    uint32 PvpBuffToStrip(Unit* target);  // 0 = none

    ai::pvp::OffensiveDispelMemory memory;
};

class CastViperStingAction : public CastDebuffSpellAction
{
public:
    CastViperStingAction(PlayerbotAI* botAI) :
        CastDebuffSpellAction(botAI, "viper sting", true) {}
    bool isUseful() override;
};

class CastSerpentStingAction : public CastDebuffSpellAction
{
public:
    CastSerpentStingAction(PlayerbotAI* botAI) :
        CastDebuffSpellAction(botAI, "serpent sting", true) {}
    bool isUseful() override
    {
        // Bypass TTL check
        return CastAuraSpellAction::isUseful();
    }
};

class CastScorpidStingAction : public CastDebuffSpellAction
{
public:
    CastScorpidStingAction(PlayerbotAI* botAI) :
        CastDebuffSpellAction(botAI, "scorpid sting", true) {}
    bool isUseful() override
    {
        // Bypass TTL check
        return CastAuraSpellAction::isUseful();
    }
};

class CastSerpentStingOnAttackerAction : public CastDebuffSpellOnAttackerAction
{
public:
    CastSerpentStingOnAttackerAction(PlayerbotAI* botAI)
        : CastDebuffSpellOnAttackerAction(botAI, "serpent sting", true) {}
    bool isUseful() override
    {
        // Bypass TTL check
        return CastAuraSpellAction::isUseful();
    }
};

class CastImmolationTrapAction : public CastSpellAction
{
public:
    CastImmolationTrapAction(PlayerbotAI* botAI) :
        CastSpellAction(botAI, "immolation trap") {}
    bool isUseful() override;
};

// v49 (PvP, not legacy): never for a Survival hunter - the fire traps share Black Arrow's cooldown.
class CastExplosiveTrapAction : public CastSpellAction
{
public:
    CastExplosiveTrapAction(PlayerbotAI* botAI) :
        CastSpellAction(botAI, "explosive trap") {}
    bool isUseful() override;
};

class CastBlackArrowAction : public CastDebuffSpellAction
{
public:
    CastBlackArrowAction(PlayerbotAI* botAI) :
        CastDebuffSpellAction(botAI, "black arrow", true) {}
    bool isUseful() override
    {
        if (botAI->HasStrategy("trap weave", BOT_STATE_COMBAT))
            return false;
        // Bypass TTL check
        return CastAuraSpellAction::isUseful();
    }
};

class CastExplosiveShotBaseAction : public CastDebuffSpellAction
{
public:
    CastExplosiveShotBaseAction(PlayerbotAI* botAI)
        : CastDebuffSpellAction(botAI, "explosive shot", true, 0.0f) {}
};

// Rank 4
class CastExplosiveShotRank4Action : public CastExplosiveShotBaseAction
{
public:
    CastExplosiveShotRank4Action(PlayerbotAI* botAI) :
        CastExplosiveShotBaseAction(botAI) {}
    bool Execute(Event /*event*/) override
    {
        return botAI->CastSpell(60053, GetTarget());
    }
    bool isUseful() override
    {
        Unit* target = GetTarget();
        if (!target)
            return false;

        return !target->HasAura(60053);
    }
};

// Rank 3
class CastExplosiveShotRank3Action : public CastExplosiveShotBaseAction
{
public:
    CastExplosiveShotRank3Action(PlayerbotAI* botAI) :
        CastExplosiveShotBaseAction(botAI) {}
    bool Execute(Event /*event*/) override
    {
        return botAI->CastSpell(60052, GetTarget());
    }
    bool isUseful() override
    {
        Unit* target = GetTarget();
        if (!target)
            return false;

        return !target->HasAura(60052);
    }
};

// Rank 2
class CastExplosiveShotRank2Action : public CastExplosiveShotBaseAction
{
public:
    CastExplosiveShotRank2Action(PlayerbotAI* botAI) :
        CastExplosiveShotBaseAction(botAI) {}
    bool Execute(Event /*event*/) override
    {
        return botAI->CastSpell(60051, GetTarget());
    }
    bool isUseful() override
    {
        Unit* target = GetTarget();
        if (!target)
            return false;

        return !target->HasAura(60051);
    }
};

// Rank 1
class CastExplosiveShotRank1Action : public CastExplosiveShotBaseAction
{
public:
    CastExplosiveShotRank1Action(PlayerbotAI* botAI) :
        CastExplosiveShotBaseAction(botAI) {}
    bool Execute(Event /*event*/) override
    {
        return botAI->CastSpell(53301, GetTarget());
    }
    bool isUseful() override
    {
        Unit* target = GetTarget();
        if (!target)
            return false;

        return !target->HasAura(53301);
    }
};

// Melee Spells

class CastWingClipAction : public CastSpellAction
{
public:
    CastWingClipAction(PlayerbotAI* botAI) :
        CastSpellAction(botAI, "wing clip") {}
    bool isUseful() override;
    std::vector<NextAction> getPrerequisites() override;
};

class CastRaptorStrikeAction : public CastSpellAction
{
public:
    CastRaptorStrikeAction(PlayerbotAI* botAI) :
        CastSpellAction(botAI, "raptor strike") {}
};

class CastMongooseBiteAction : public CastSpellAction
{
public:
    CastMongooseBiteAction(PlayerbotAI* botAI) :
        CastSpellAction(botAI, "mongoose bite") {}
};

// AoE Spells

class CastMultiShotAction : public CastSpellAction
{
public:
    CastMultiShotAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "multi-shot") {}
};

// v49: VolleyPvpAllowed in PvP (never in an arena; in a battleground only free and on a cluster of 3+ players).
class CastVolleyAction : public CastSpellAction
{
public:
    CastVolleyAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "volley") {}
    bool isUseful() override;
    ActionThreatType getThreatType() override
    {
        return ActionThreatType::Aoe;
    }
};

#endif

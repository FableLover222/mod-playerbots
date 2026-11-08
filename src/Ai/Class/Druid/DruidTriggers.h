/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_DRUIDTRIGGERS_H
#define PLAYERBOTS_DRUIDTRIGGERS_H

#include "CureTriggers.h"
#include "GenericTriggers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "RtiTriggers.h"
#include "SharedDefines.h"
#include "Trigger.h"
#include <set>

inline constexpr uint32 AURA_OMEN_OF_CLARITY = 16864;
inline constexpr uint32 SPELL_TREE_OF_LIFE = 33891;

class PlayerbotAI;

class MarkOfTheWildOnPartyTrigger : public BuffOnPartyTrigger
{
public:
    MarkOfTheWildOnPartyTrigger(PlayerbotAI* botAI)
        : BuffOnPartyTrigger(botAI, "mark of the wild", 8 * IN_MILLISECONDS) {}
};

class MarkOfTheWildTrigger : public BuffTrigger
{
public:
    MarkOfTheWildTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "mark of the wild", 8 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class ThornsOnPartyTrigger : public BuffOnPartyTrigger
{
public:
    ThornsOnPartyTrigger(PlayerbotAI* botAI) : BuffOnPartyTrigger(botAI, "thorns", 4 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class ThornsOnMainTankTrigger : public BuffOnMainTankTrigger
{
public:
    ThornsOnMainTankTrigger(PlayerbotAI* botAI) : BuffOnMainTankTrigger(botAI, "thorns", false, 4 * IN_MILLISECONDS) {}
};

class ThornsTrigger : public BuffTrigger
{
public:
    ThornsTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "thorns", 4 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class ClearcastingTrigger : public HasAuraTrigger
{
public:
    ClearcastingTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "clearcasting") {}
};

class PredatorsSwiftnessTrigger : public HasAuraTrigger
{
public:
    PredatorsSwiftnessTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "predator's swiftness") {}
};

class NaturesSwiftnessActiveTrigger : public HasAuraTrigger
{
public:
    NaturesSwiftnessActiveTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "nature's swiftness") {}
    bool IsActive() override { return botAI->HasAura("nature's swiftness", bot); }
};

class RakeTrigger : public DebuffTrigger
{
public:
    RakeTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "rake", 1, true) {}
    bool IsActive() override { return !botAI->HasAura("prowl", bot) && DebuffTrigger::IsActive(); }
};

class InsectSwarmTrigger : public DebuffTrigger
{
public:
    InsectSwarmTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "insect swarm", 1, true) {}
};

class InsectSwarmOnAttackerTrigger : public DebuffOnAttackerTrigger
{
public:
    InsectSwarmOnAttackerTrigger(PlayerbotAI* botAI) : DebuffOnAttackerTrigger(botAI, "insect swarm", true) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class MoonfireTrigger : public DebuffTrigger
{
public:
    MoonfireTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "moonfire", 1, true) {}
};

class MoonfireOnAttackerTrigger : public DebuffOnAttackerTrigger
{
public:
    MoonfireOnAttackerTrigger(PlayerbotAI* botAI) : DebuffOnAttackerTrigger(botAI, "moonfire", true) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class FaerieFireTrigger : public DebuffTrigger
{
public:
    FaerieFireTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "faerie fire", 1, false, 25.0f) {}
};

class FaerieFireFeralTrigger : public DebuffTrigger
{
public:
    FaerieFireFeralTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "faerie fire (feral)") {}

    bool IsActive() override
    {
        if (!bot->IsInCombat())
            return false;

        // Bear: every cast generates immediate threat/damage for free — spam it
        if (botAI->HasAnyAuraOf(bot, "bear form", "dire bear form", nullptr))
        {
            Unit* target = GetTarget();
            return target && target->IsAlive() && target->IsInWorld();
        }

        if (!botAI->HasAura("cat form", bot))
            return false;

        if (botAI->HasAura("prowl", bot))
            return false;

        // Cat with Omen of Clarity: spam to fish for Clearcasting procs
        if (bot->HasAura(AURA_OMEN_OF_CLARITY))
        {
            Unit* target = GetTarget();
            return target && target->IsAlive() && target->IsInWorld();
        }

        // Cat without Omen of Clarity: apply as a normal debuff, don't reapply
        return DebuffTrigger::IsActive();
    }
};

class BashInterruptSpellTrigger : public InterruptSpellTrigger
{
public:
    BashInterruptSpellTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "bash") {}
};

class BerserkTrigger : public BoostTrigger
{
public:
    BerserkTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "berserk") {}
};

class BerserkActiveTrigger : public HasAuraTrigger
{
public:
    BerserkActiveTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "berserk") {}
};

class SavageRoarTrigger : public BuffTrigger
{
public:
    SavageRoarTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "savage roar") {}
};

class NaturesGraspTrigger : public BuffTrigger
{
public:
    NaturesGraspTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "nature's grasp") {}
};

class EntanglingRootsTrigger : public RtiCcTrigger
{
public:
    EntanglingRootsTrigger(PlayerbotAI* botAI) : RtiCcTrigger(botAI, "entangling roots") {}
};

class EntanglingRootsKiteTrigger : public DebuffTrigger
{
public:
    EntanglingRootsKiteTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "entangling roots") {}

    bool IsActive() override;
};

class HibernateTrigger : public RtiCcTrigger
{
public:
    HibernateTrigger(PlayerbotAI* botAI) : RtiCcTrigger(botAI, "hibernate") {}
};

class CycloneTrigger : public RtiCcTrigger
{
public:
    CycloneTrigger(PlayerbotAI* botAI) : RtiCcTrigger(botAI, "cyclone") {}
};

class CurePoisonTrigger : public NeedCureTrigger
{
public:
    CurePoisonTrigger(PlayerbotAI* botAI) : NeedCureTrigger(botAI, "cure poison", DISPEL_POISON) {}
};

class PartyMemberCurePoisonTrigger : public PartyMemberNeedCureTrigger
{
public:
    PartyMemberCurePoisonTrigger(PlayerbotAI* botAI) : PartyMemberNeedCureTrigger(botAI, "cure poison", DISPEL_POISON)
    {
    }
};

class BearFormTrigger : public BuffTrigger
{
public:
    BearFormTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "bear form") {}

    bool IsActive() override;
};

class TreeFormTrigger : public BuffTrigger
{
public:
    TreeFormTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "tree of life") {}

    bool IsActive() override;
};

class CatFormTrigger : public BuffTrigger
{
public:
    CatFormTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "cat form") {}

    bool IsActive() override;
};

class AquaticFormTrigger : public Trigger
{
public:
    AquaticFormTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aquatic form") {}

    bool IsActive() override;
};

class EclipseSolarTrigger : public HasAuraTrigger
{
public:
    EclipseSolarTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "eclipse (solar)") {}
};

class EclipseLunarTrigger : public HasAuraTrigger
{
public:
    EclipseLunarTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "eclipse (lunar)") {}
};

class BashInterruptEnemyHealerSpellTrigger : public InterruptEnemyHealerTrigger
{
public:
    BashInterruptEnemyHealerSpellTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "bash") {}
};

class NaturesSwiftnessTrigger : public BuffTrigger
{
public:
    NaturesSwiftnessTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "nature's swiftness") {}
};

class DruidPartyMemberRemoveCurseTrigger : public PartyMemberNeedCureTrigger
{
public:
    DruidPartyMemberRemoveCurseTrigger(PlayerbotAI* botAI)
        : PartyMemberNeedCureTrigger(botAI, "druid remove curse", DISPEL_CURSE)
    {
    }
};

class StarfallTrigger : public SpellNoCooldownTrigger
{
public:
    StarfallTrigger(PlayerbotAI* botAI) : SpellNoCooldownTrigger(botAI, "starfall") {}
    // v47 PvP (not legacy): 2+ enemy players within 30 yd, or 1 and none of them in our breakable control; not while a
    // control cast on the druid is about to land; burst window open.
    bool IsActive() override;
};

class ForceOfNatureTrigger : public BoostTrigger
{
public:
    ForceOfNatureTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "force of nature") {}
    bool IsActive() override;  // v47: also waits for the PvP burst window
};

class MangleBearTrigger : public DebuffTrigger
{
public:
    MangleBearTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "mangle (bear)") {}

    bool IsActive() override
    {
        if (!bot->IsInCombat() || !botAI->HasAnyAuraOf(bot, "bear form", "dire bear form", nullptr))
            return false;
        Unit* target = GetTarget();
        return target && target->IsAlive() && target->IsInWorld();
    }
};

class LacerateTrigger : public DebuffTrigger
{
public:
    LacerateTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "lacerate") {}

    bool IsActive() override
    {
        if (!bot->IsInCombat() || !botAI->HasAnyAuraOf(bot, "bear form", "dire bear form", nullptr))
            return false;

        Unit* target = GetTarget();
        if (!target || !target->IsAlive() || !target->IsInWorld())
            return false;

        Aura* lacerate = botAI->GetAura("lacerate", target, false, false);
        if (!lacerate)
            return true;

        if (lacerate->GetStackAmount() < 5)
            return true;

        return lacerate->GetDuration() <= 6000;
    }
};

class DemoralizeRoarTrigger : public DebuffTrigger
{
public:
    DemoralizeRoarTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "demoralizing roar") {}

    bool IsActive() override
    {
        return DebuffTrigger::IsActive()
            && !botAI->HasAura("curse of weakness",  GetTarget(), false, false)
            && !botAI->HasAura("demoralizing shout", GetTarget(), false, false)
            && !botAI->HasAura("vindication",        GetTarget(), false, false);
    }
};

class MangleCatTrigger : public DebuffTrigger
{
public:
    MangleCatTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "mangle (cat)", 1, false, 0.0f) {}
    bool IsActive() override
    {
        if (botAI->HasAura("prowl", bot))
            return false;
        return DebuffTrigger::IsActive() && !botAI->HasAura("mangle (bear)", GetTarget(), false, false, -1, true)
            && !botAI->HasAura("trauma", GetTarget(), false, false, -1, true);
    }
};

class FerociousBiteTimeTrigger : public Trigger
{
public:
    FerociousBiteTimeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "ferocious bite time") {}
    bool IsActive() override
    {
        Unit* target = AI_VALUE(Unit*, "current target");
        if (!target)
            return false;

        uint8 cp = AI_VALUE2(uint8, "combo", "current target");
        if (cp < 5)
            return false;

        Aura* roar = botAI->GetAura("savage roar", bot);
        bool roarCheck = !roar || roar->GetDuration() > 10000;
        if (!roarCheck)
            return false;

        Aura* rip = botAI->GetAura("rip", target, true);
        bool ripCheck = !rip || rip->GetDuration() > 10000;
        if (!ripCheck)
            return false;

        return true;
    }
};

class FerociousBiteExecuteTrigger : public Trigger
{
public:
    FerociousBiteExecuteTrigger(PlayerbotAI* botAI) : Trigger(botAI, "ferocious bite execute") {}
    bool IsActive() override
    {
        Unit* target = AI_VALUE(Unit*, "current target");
        if (!target || !target->IsAlive())
            return false;

        if (!botAI->HasSpell("ferocious bite"))
            return false;

        if (AI_VALUE2(uint8, "combo", "current target") < 1)
            return false;

        if (target->GetHealthPct() >= 25.0f)
            return false;

        if (target->GetHealth() >= 20000)
            return false;

        return true;
    }
};

class HurricaneChannelCheckTrigger : public Trigger
{
public:
    HurricaneChannelCheckTrigger(PlayerbotAI* botAI, uint32 minEnemies = 3)
        : Trigger(botAI, "hurricane channel check"), minEnemies(minEnemies)
    {
    }

    bool IsActive() override;

protected:
    uint32 minEnemies;
    static const std::set<uint32> HURRICANE_SPELL_IDS;
};

class NoHealerDpsStrategyTrigger : public Trigger
{
public:
    NoHealerDpsStrategyTrigger(PlayerbotAI* botAI) : Trigger(botAI, "no healer dps strategy") {}

    bool IsActive() override
    {
        return !botAI->HasStrategy("healer dps", BOT_STATE_COMBAT);
    }
};

// Blanketing and healer dps compete for a druid in tree form, so healer dps does not take effect
// for a grouped resto druid with tree form.
class HealerShouldAttackAndNotBlanketingTrigger : public HealerShouldAttackTrigger
{
public:
    HealerShouldAttackAndNotBlanketingTrigger(PlayerbotAI* botAI) : HealerShouldAttackTrigger(botAI) {}

    std::string const getName() override { return "healer should attack and not blanketing"; }
    bool IsActive() override;
};

class BlanketHotTrigger : public Trigger
{
public:
    BlanketHotTrigger(PlayerbotAI* botAI, std::string const& name, std::string const& spell)
        : Trigger(botAI, name), _spell(spell) {}

    Unit* GetTarget() override;
    bool IsActive() override;

private:
    std::string _spell;
};

class ProwlTrigger : public Trigger
{
public:
    ProwlTrigger(PlayerbotAI* botAI) : Trigger(botAI, "prowl") {}

    bool IsActive() override;
};

// ---- PvP: every trigger below is gated by ai::pvp::IsInPvpCombat, PvE rotations are unchanged ----

// Feral: rooted or snared in Cat Form with the target out of reach: shift out and back in (a druid form clears
// movement impairing effects).
class PvpPowershiftTrigger : public Trigger
{
public:
    PvpPowershiftTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp powershift") {}

    bool IsActive() override;
};

// Restoration: the group member most enemy players aim at (the bot included) for a rolling Lifebloom, or nullptr
// when nobody in range is targeted or the bot's Lifebloom on it needs no refresh.
Unit* FindPvpLifebloomTarget(PlayerbotAI* botAI);

class PvpLifebloomTrigger : public Trigger
{
public:
    PvpLifebloomTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp lifebloom") {}

    bool IsActive() override;
};

// ---- PvP round 2, Balance / Restoration (every finder checks ai::pvp::IsInPvpCombat) ----

// Barkskin in PvP is worth its 60 s cooldown only under pressure: an enemy player in melee on / aiming at the druid
// below 70% health, or the druid stunned / feared / incapacitated below 85% (Barkskin is usable while controlled).
bool DruidPvpBarkskinNeeded(PlayerbotAI* botAI);

class PvpBarkskinTrigger : public Trigger
{
public:
    PvpBarkskinTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp barkskin") {}

    bool IsActive() override { return DruidPvpBarkskinNeeded(botAI); }
};

// Enemy weapon-melee player hitting the druid, not slowed / rooted / controlled, no damage-over-time on it (it would
// break the root), root DR at full or half, no Nature's Grasp waiting on the druid -> Entangling Roots, then the
// existing "enemy too close for spell" -> flee walks out (Icy Veins Resto: control melee with Roots).
Unit* FindDruidPvpRootTarget(PlayerbotAI* botAI);

class PvpRootMeleeTrigger : public Trigger
{
public:
    PvpRootMeleeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp roots melee") {}

    bool IsActive() override { return FindDruidPvpRootTarget(botAI) != nullptr; }
};

// ---- Feral PvP round 2 (all gated by ai::pvp::IsInPvpCombat) --------------------------------------------------------

// Prowling next to an unstunned player target (opener-stun DR permitting): Pounce instead of Ravage / Shred.
class PvpPounceTrigger : public Trigger
{
public:
    PvpPounceTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp pounce") {}

    bool IsActive() override;
};

// Feared in Cat / Bear Form with Berserk ready: Berserk clears the fear.
class PvpBerserkFearTrigger : public Trigger
{
public:
    PvpBerserkFearTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp berserk fear") {}

    bool IsActive() override;
};

// Player target that restealths (rogue, druid) without Faerie Fire: Faerie Fire (Feral) keeps it out of stealth.
class PvpFaerieFireStealtherTrigger : public Trigger
{
public:
    PvpFaerieFireStealtherTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp faerie fire stealther") {}

    bool IsActive() override;
};
// ---- end Feral PvP round 2 ------------------------------------------------------------------------------------------

// Balance in PvP (not legacy): Cyclone on the enemy melee beating one of our members while we burst someone else,
// else on the enemy healer nobody on our side aims at (DR / immunity aware, never our burst target).
Unit* FindPvpCycloneTarget(PlayerbotAI* botAI);

class PvpCycloneTrigger : public Trigger
{
public:
    PvpCycloneTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp cyclone") {}

    bool IsActive() override { return FindPvpCycloneTarget(botAI) != nullptr; }
};

// ---- Caster comp fixes (5v5 telemetry: Balance cast 3.25 Abolish Poison vs ~1.1 Wrath + Starfire per match) ------
// "cure poison" / "party member cure poison" (Abolish Poison), split by priority in PvP:
//  - `PvpLowPriority` false (the registered "cure poison" / "party member cure poison", ACTION_DISPEL-level nodes):
//    outside PvP the plain cure; in PvP only a poison that takes control (Wyvern Sting, ...) - instant cleanse.
//  - `PvpLowPriority` true ("pvp cure poison" / "pvp party member cure poison", below the Balance nukes / the heals):
//    every other poison, held per ai::pvp::ShouldHoldCure (member below 60%, or a melee reapplying it).
// Both stand down while Abolish Poison already ticks on the target (it removes a poison every 2 s for 8 s).
template <class CureTrigger, bool PvpLowPriority>
class AbolishPoisonAwareTrigger : public ai::pvp::PvpHeldCure<CureTrigger>
{
public:
    explicit AbolishPoisonAwareTrigger(PlayerbotAI* botAI) : ai::pvp::PvpHeldCure<CureTrigger>(botAI) {}

    bool IsActive() override
    {
        if (this->botAI->IsLegacyPvp())  // A/B bench: v22 had the plain cure only
            return !PvpLowPriority && CureTrigger::IsActive();

        Unit* target = this->GetTarget();
        if (!target || this->botAI->HasAura("abolish poison", target))
            return false;

        if (!ai::pvp::IsInPvpCombat(this->bot))
            return !PvpLowPriority && CureTrigger::IsActive();

        bool const control =
            ai::pvp::HasDispellableControl(target, SpellInfo::GetDispelMask(DispelType(this->dispelType)));
        if (control == PvpLowPriority)
            return false;

        return ai::pvp::PvpHeldCure<CureTrigger>::IsActive();
    }
};
// ---- end caster comp fixes ------------------------------------------------------------------------------------------

#endif

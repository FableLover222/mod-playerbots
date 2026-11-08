/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PRIESTTRIGGERS_H
#define PLAYERBOTS_PRIESTTRIGGERS_H

#include "CureTriggers.h"
#include "PvpUtils.h"
#include "SharedDefines.h"
#include "Trigger.h"
#include <set>

class PlayerbotAI;

DEBUFF_CHECKISOWNER_TRIGGER(HolyFireTrigger, "holy fire");
DEBUFF_CHECKISOWNER_TRIGGER(ShadowWordPainTrigger, "shadow word: pain");
DEBUFF_ENEMY_TRIGGER(ShadowWordPainOnAttackerTrigger, "shadow word: pain");
DEBUFF_CHECKISOWNER_TRIGGER(VampiricTouchTrigger, "vampiric touch");
DEBUFF_ENEMY_TRIGGER(VampiricTouchOnAttackerTrigger, "vampiric touch");
BUFF_TRIGGER(VampiricEmbraceTrigger, "vampiric embrace");
CURE_TRIGGER(DispelMagicTrigger, "dispel magic", DISPEL_MAGIC);
CURE_PARTY_TRIGGER(DispelMagicPartyMemberTrigger, "dispel magic", DISPEL_MAGIC);
CURE_TRIGGER(CureDiseaseTrigger, "cure disease", DISPEL_DISEASE);
CURE_PARTY_TRIGGER(PartyMemberCureDiseaseTrigger, "cure disease", DISPEL_DISEASE);
BUFF_TRIGGER_A(InnerFireTrigger, "inner fire");
BUFF_TRIGGER_A(ShadowformTrigger, "shadowform");
// PvP healer: only while a group member is below half health (a bursting partner gets "pvp power infusion").
BOOST_TRIGGER_A(PowerInfusionTrigger, "power infusion");
BUFF_TRIGGER(InnerFocusTrigger, "inner focus");
CC_TRIGGER(ShackleUndeadTrigger, "shackle undead");
INTERRUPT_TRIGGER(SilenceTrigger, "silence");
INTERRUPT_HEALER_TRIGGER(SilenceEnemyHealerTrigger, "silence");
DEBUFF_CHECKISOWNER_TRIGGER(DevouringPlagueTrigger, "devouring plague");
BUFF_TRIGGER(TouchOfWeaknessTrigger, "touch of weakness");
DEBUFF_TRIGGER(HexOfWeaknessTrigger, "hex of weakness");
BUFF_TRIGGER(ShadowguardTrigger, "shadowguard");
DEFLECT_TRIGGER(FeedbackTrigger, "feedback");
SNARE_TRIGGER(ChastiseTrigger, "chastise");
BOOST_TRIGGER_A(ShadowfiendTrigger, "shadowfiend");

class ShadowProtectionTrigger : public BuffTrigger
{
public:
    ShadowProtectionTrigger(PlayerbotAI* botAI)
        : BuffTrigger(botAI, "shadow protection", 8 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class ShadowProtectionOnPartyTrigger : public BuffOnPartyTrigger
{
public:
    ShadowProtectionOnPartyTrigger(PlayerbotAI* botAI)
        : BuffOnPartyTrigger(botAI, "shadow protection", 8 * IN_MILLISECONDS) {}
};

class PowerWordFortitudeOnPartyTrigger : public BuffOnPartyTrigger
{
public:
    PowerWordFortitudeOnPartyTrigger(PlayerbotAI* botAI)
        : BuffOnPartyTrigger(botAI, "power word: fortitude", 8 * IN_MILLISECONDS) {}
};

class PowerWordFortitudeTrigger : public BuffTrigger
{
public:
    PowerWordFortitudeTrigger(PlayerbotAI* botAI)
        : BuffTrigger(botAI, "power word: fortitude", 8 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class DivineSpiritOnPartyTrigger : public BuffOnPartyTrigger
{
public:
    DivineSpiritOnPartyTrigger(PlayerbotAI* botAI)
        : BuffOnPartyTrigger(botAI, "divine spirit", 8 * IN_MILLISECONDS) {}
};

class DivineSpiritTrigger : public BuffTrigger
{
public:
    DivineSpiritTrigger(PlayerbotAI* botAI)
        : BuffTrigger(botAI, "divine spirit", 8 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class FearWardOnMainTankTrigger : public BuffOnMainTankTrigger
{
public:
    FearWardOnMainTankTrigger(PlayerbotAI* botAI)
        : BuffOnMainTankTrigger(botAI, "fear ward", false, 2 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class BindingHealTrigger : public PartyMemberLowHealthTrigger
{
public:
    BindingHealTrigger(PlayerbotAI* botAI);

    bool IsActive() override;
};

// ---- PvP (every trigger here checks ai::pvp::IsInPvpCombat) ----

// PvP targets shared by the triggers and actions below (nullptr = nothing to do).
Unit* FindPvpShieldTarget(PlayerbotAI* botAI);         // group member focused by enemy players, shieldable
Unit* FindPvpOffensiveDispelTarget(PlayerbotAI* botAI); // enemy player with a high-value magic buff in range
Unit* FindPvpMassDispelTarget(PlayerbotAI* botAI);      // enemy player in Divine Shield / Ice Block in range
Unit* FindPvpPsychicHorrorTarget(PlayerbotAI* botAI);   // enemy player in melee on a hurt priest

// A group member (or the priest) attacked by enemy players without Power Word: Shield / Weakened Soul.
class PvpShieldPressuredTrigger : public Trigger
{
public:
    PvpShieldPressuredTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp shield pressured member") {}

    bool IsActive() override;
};

// Enemy players in melee on the priest: two of them, or one while the priest is hurt -> Psychic Scream.
class PvpPsychicScreamTrigger : public Trigger
{
public:
    PvpPsychicScreamTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp psychic scream") {}

    bool IsActive() override;
};

// Fear Ward ready, not on the priest, and an enemy Warlock / Priest / Warrior nearby.
class PvpFearWardTrigger : public Trigger
{
public:
    PvpFearWardTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp fear ward") {}

    bool IsActive() override;
};

class PvpOffensiveDispelTrigger : public Trigger
{
public:
    PvpOffensiveDispelTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp offensive dispel") {}

    bool IsActive() override;
};

// Mass Dispel removes Divine Shield and Ice Block in 3.3.5.
class PvpMassDispelImmunityTrigger : public Trigger
{
public:
    PvpMassDispelImmunityTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp mass dispel immunity") {}

    bool IsActive() override;
};

// Shadow: Psychic Horror (horror + disarm) on the enemy player beating on the priest.
class PvpPsychicHorrorTrigger : public Trigger
{
public:
    PvpPsychicHorrorTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp psychic horror") {}

    bool IsActive() override;
};

// Shadow: stunned or feared and hurt -> Dispersion (usable while stunned / fleeing).
class PvpDispersionControlledTrigger : public Trigger
{
public:
    PvpDispersionControlledTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp dispersion controlled") {}

    bool IsActive() override;
};

// ---- PvP round 2 (every trigger here checks ai::pvp::IsInPvpCombat) ----

// Ranged caster partner (not a healer) within 30 yd whose target is an enemy player below 60% health, without
// Power Infusion / Heroism / Bloodlust / Arcane Power -> Power Infusion on it (Disc: offensive PI in the kill window).
Unit* FindPvpPowerInfusionTarget(PlayerbotAI* botAI);

class PvpPowerInfusionTrigger : public Trigger
{
public:
    PvpPowerInfusionTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp power infusion") {}

    bool IsActive() override { return FindPvpPowerInfusionTarget(botAI) != nullptr; }
};

// Healer: the most hurt group member is below 35% and Inner Focus is ready -> Inner Focus before the emergency heal
// (free cast, +25% crit with Improved Inner Focus / Brilliance).
class PvpInnerFocusEmergencyTrigger : public Trigger
{
public:
    PvpInnerFocusEmergencyTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp inner focus emergency") {}

    bool IsActive() override;
};

// The priest below 45% with an enemy player attacking or aiming at it -> Desperate Prayer (instant self heal) before
// the generic critical-health threshold.
class PvpDesperatePrayerTrigger : public Trigger
{
public:
    PvpDesperatePrayerTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp desperate prayer") {}

    bool IsActive() override;
};

class MindSearChannelCheckTrigger : public Trigger
{
public:
    MindSearChannelCheckTrigger(PlayerbotAI* botAI, uint32 minEnemies = 2)
        : Trigger(botAI, "mind sear channel check"), minEnemies(minEnemies) {}

    bool IsActive() override;

protected:
    uint32 minEnemies;
    static const std::set<uint32> MIND_SEAR_SPELL_IDS;
};

// ---- PvP round 3 (arena telemetry v24) -------------------------------------------------------------------------

// "cure disease" / "party member cure disease" (Abolish Disease) that also stands down while Abolish Disease already
// ticks on the target: it removes a disease every 3 s for 12 s, and the bench priest recast it up to 4 times in 5 s on
// one target. That part is a plain bug fix; the ai::pvp::PvpHeldCure part only acts in PvP.
template <class CureTrigger>
class AbolishDiseaseAwareTrigger : public ai::pvp::PvpHeldCure<CureTrigger>
{
public:
    explicit AbolishDiseaseAwareTrigger(PlayerbotAI* botAI) : ai::pvp::PvpHeldCure<CureTrigger>(botAI) {}

    bool IsActive() override
    {
        if (this->botAI->IsLegacyPvp())  // A/B bench: v22 recast Abolish Disease while it ticked
            return CureTrigger::IsActive();

        Unit* target = this->GetTarget();
        return target && !this->botAI->HasAura("abolish disease", target) &&
               ai::pvp::PvpHeldCure<CureTrigger>::IsActive();
    }
};
// ---- end PvP round 3 ---------------------------------------------------------------------------------------------

#endif

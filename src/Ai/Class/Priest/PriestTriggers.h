/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PRIESTTRIGGERS_H
#define PLAYERBOTS_PRIESTTRIGGERS_H

#include "CureTriggers.h"
#include "PvpOffensiveDispel.h"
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
// enemy player with a high-value magic buff in range (v54: see PvpOffensiveDispel.h; `memory` = the action's backoff)
Unit* FindPvpOffensiveDispelTarget(PlayerbotAI* botAI, ai::pvp::OffensiveDispelMemory const* memory = nullptr,
                                   uint32* buffSpellId = nullptr);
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

// ---- v47 Icy Veins audit, Shadow (PvP only, not legacy) -----------------------------------------------------------

// A group member (the priest included) below 30% that no healer of ours can heal now (dead, controlled, silenced,
// out of reach / line of sight): Shadow drops Shadowform and casts Flash Heal on it.
Unit* FindPvpShadowEmergencyHealTarget(PlayerbotAI* botAI);
// Enemy to hit with Shadow Word: Death right before a breakable control lands (current target first).
Unit* FindPvpShadowWordDeathBreakTarget(PlayerbotAI* botAI);

class PvpShadowEmergencyHealTrigger : public Trigger
{
public:
    PvpShadowEmergencyHealTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp shadow emergency heal") {}

    bool IsActive() override { return FindPvpShadowEmergencyHealTarget(botAI) != nullptr; }
};

// A Polymorph / Fear / Hex / Seduction cast at the priest lands in 0.1-0.8 s: Shadow Word: Death now. Its backlash
// (32409) is a one-tick periodic aura that ticks 1 s after the hit, i.e. after the control landed, and breaks it.
class PvpShadowWordDeathCcBreakTrigger : public Trigger
{
public:
    PvpShadowWordDeathCcBreakTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp shadow word death cc break") {}

    bool IsActive() override;
};

// Improved Shadowform: Fade in Shadowform removes movement impairing effects. Snared / rooted with an enemy melee
// player within 10 yd -> Fade.
class PvpFadeSnareTrigger : public Trigger
{
public:
    PvpFadeSnareTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp fade snare") {}

    bool IsActive() override;
};
// ---- end v47 Icy Veins audit ---------------------------------------------------------------------------------------

// v48 (PvP, not legacy; Disc): "party member to heal" below 70% while Power Word: Shield cannot go on it (shielded or
// Weakened Soul) and Penance is on cooldown: Flash Heal, above "pvp healer enemy too close" flee (20.5). In the v47
// bench (vs Holy Paladin + Unholy DK) Flash Heal (below that flee, at 20 / 15) was not in the priest's top 15 casts and
// the priest died first in every match, the hunter at 78% on average.
class PvpDiscFlashHealTrigger : public Trigger
{
public:
    PvpDiscFlashHealTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp disc flash heal") {}

    bool IsActive() override;
};

// v52 (PvP, not legacy; Disc): Pain Suppression on the priest itself under enemy players below 45% (two or more aiming
// at it: below 60%). Bench v48: it went out at "critical health" only - the priest died with the hunter at 87%.
// v54: 50% (two aiming: 65%; a melee on the priest under a healing reduction: 60%).
class PvpPainSuppressionSelfTrigger : public Trigger
{
public:
    PvpPainSuppressionSelfTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp pain suppression self") {}

    bool IsActive() override;
};

// v54 (PvP, not legacy; healer priest): an enemy melee player is on the priest (ai::pvp::FindPressuringMelee), the priest
// is below 95% and no lower partner is below 50%. Drives the self heals of DiscPriestStrategy: Power Word: Shield,
// Penance, (Flash Heal), Prayer of Mending, Renew on the priest itself - all above the offensive dispel and the flee.
class PvpDiscSelfPressureTrigger : public Trigger
{
public:
    PvpDiscSelfPressureTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp disc self pressure") {}

    bool IsActive() override;
};

// Old-AI out-of-combat re-buffs (Fortitude, Divine Spirit, Inner Fire, Shadow Protection) stand down while an enemy
// player is within PRIEST_REBUFF_ENEMY_RANGE or a PvP fight runs: the priest spent its first seconds re-buffing (and
// dropped Shadowform to do it), then got Pounced and stun-locked (feral vs priest bench). Not for legacy bots.
constexpr float PRIEST_REBUFF_ENEMY_RANGE = 30.0f;
bool PriestEnemyPlayerNear(PlayerbotAI* botAI);

template <class BuffTriggerT>
class PriestRebuffHold : public BuffTriggerT
{
public:
    using BuffTriggerT::BuffTriggerT;

    bool IsActive() override
    {
        if (!this->botAI->IsLegacyPvp() && PriestEnemyPlayerNear(this->botAI))
            return false;

        return BuffTriggerT::IsActive();
    }
};

#endif

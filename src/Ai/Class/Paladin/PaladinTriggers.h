/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PALADINTRIGGERS_H
#define PLAYERBOTS_PALADINTRIGGERS_H

#include "CureTriggers.h"
#include "GenericTriggers.h"
#include "SharedDefines.h"
#include "Unit.h"

class PlayerbotAI;

class HolyShieldTrigger : public BuffTrigger
{
public:
    HolyShieldTrigger(PlayerbotAI* botAI);
};

BUFF_TRIGGER(RighteousFuryTrigger, "righteous fury");

BUFF_TRIGGER(RetributionAuraTrigger, "retribution aura");
BUFF_TRIGGER(SanctityAuraTrigger, "sanctity aura");

class CrusaderAuraTrigger : public BuffTrigger
{
public:
    CrusaderAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "crusader aura") {}

    bool IsActive() override;
};

class SealTrigger : public BuffTrigger
{
public:
    SealTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "seal") {}

    bool IsActive() override;
};

// judgements
DEBUFF_TRIGGER(JudgementTrigger, "judgement");
DEBUFF_TRIGGER(JudgementOfLightTrigger, "judgement of light");
DEBUFF_TRIGGER(JudgementOfWisdomTrigger, "judgement of wisdom");

DEBUFF_TRIGGER(ConsecrationTrigger, "consecration");

// repentance triggers
INTERRUPT_HEALER_TRIGGER(RepentanceOnHealerTrigger, "repentance on enemy healer");
SNARE_TRIGGER(RepentanceSnareTrigger, "repentance on snare target");
INTERRUPT_TRIGGER(RepentanceInterruptTrigger, "repentance");

class HammerOfJusticeInterruptSpellTrigger : public InterruptSpellTrigger
{
public:
    HammerOfJusticeInterruptSpellTrigger(PlayerbotAI* botAI)
        : InterruptSpellTrigger(botAI, "hammer of justice") {}
};

class HammerOfJusticeSnareTrigger : public SnareTargetTrigger
{
public:
    HammerOfJusticeSnareTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "hammer of justice") {}
};

class ArtOfWarTrigger : public HasAuraTrigger
{
public:
    ArtOfWarTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "the art of war") {}
};

class ShadowResistanceAuraTrigger : public BuffTrigger
{
public:
    ShadowResistanceAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "shadow resistance aura") {}
};

class FrostResistanceAuraTrigger : public BuffTrigger
{
public:
    FrostResistanceAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "frost resistance aura") {}
};

class FireResistanceAuraTrigger : public BuffTrigger
{
public:
    FireResistanceAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "fire resistance aura") {}
};

class DevotionAuraTrigger : public BuffTrigger
{
public:
    DevotionAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "devotion aura") {}
};

BUFF_TRIGGER(ConcentrationAuraTrigger, "concentration aura");

class CleanseCureDiseaseTrigger : public NeedCureTrigger
{
public:
    CleanseCureDiseaseTrigger(PlayerbotAI* botAI) : NeedCureTrigger(botAI, "cleanse", DISPEL_DISEASE) {}
};

class CleanseCurePartyMemberDiseaseTrigger : public PartyMemberNeedCureTrigger
{
public:
    CleanseCurePartyMemberDiseaseTrigger(PlayerbotAI* botAI)
        : PartyMemberNeedCureTrigger(botAI, "cleanse", DISPEL_DISEASE) {}
};

class CleanseCurePoisonTrigger : public NeedCureTrigger
{
public:
    CleanseCurePoisonTrigger(PlayerbotAI* botAI) : NeedCureTrigger(botAI, "cleanse", DISPEL_POISON) {}
};

class CleanseCurePartyMemberPoisonTrigger : public PartyMemberNeedCureTrigger
{
public:
    CleanseCurePartyMemberPoisonTrigger(PlayerbotAI* botAI)
        : PartyMemberNeedCureTrigger(botAI, "cleanse", DISPEL_POISON) {}
};

class CleanseCureMagicTrigger : public NeedCureTrigger
{
public:
    CleanseCureMagicTrigger(PlayerbotAI* botAI) : NeedCureTrigger(botAI, "cleanse", DISPEL_MAGIC) {}
};

class CleanseCurePartyMemberMagicTrigger : public PartyMemberNeedCureTrigger
{
public:
    CleanseCurePartyMemberMagicTrigger(PlayerbotAI* botAI)
        : PartyMemberNeedCureTrigger(botAI, "cleanse", DISPEL_MAGIC) {}
};

class HammerOfJusticeEnemyHealerTrigger : public InterruptEnemyHealerTrigger
{
public:
    HammerOfJusticeEnemyHealerTrigger(PlayerbotAI* botAI)
        : InterruptEnemyHealerTrigger(botAI, "hammer of justice") {}
};

class DivineFavorTrigger : public BuffTrigger
{
public:
    DivineFavorTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "divine favor") {}
};

class DivineShieldLowHealthTrigger : public Trigger
{
public:
    DivineShieldLowHealthTrigger(PlayerbotAI* botAI) : Trigger(botAI, "divine shield low health") {}

    bool IsActive() override;
};

class NotSensingUndeadTrigger : public BuffTrigger
{
public:
    NotSensingUndeadTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "not sensing undead") {}

    bool IsActive() override;
};

class TurnUndeadTrigger : public HasCcTargetTrigger
{
public:
    TurnUndeadTrigger(PlayerbotAI* botAI) : HasCcTargetTrigger(botAI, "turn undead") {}
};

DEBUFF_TRIGGER(AvengerShieldTrigger, "avenger's shield");

class BeaconOfLightOnMainTankTrigger : public BuffOnMainTankTrigger
{
public:
    BeaconOfLightOnMainTankTrigger(PlayerbotAI* botAI)
        : BuffOnMainTankTrigger(botAI, "beacon of light", true) {}
};

class SacredShieldOnMainTankTrigger : public BuffOnMainTankTrigger
{
public:
    SacredShieldOnMainTankTrigger(PlayerbotAI* botAI)
        : BuffOnMainTankTrigger(botAI, "sacred shield", false) {}
};

class HandOfFreedomOnPartyTrigger : public Trigger
{
public:
    HandOfFreedomOnPartyTrigger(PlayerbotAI* botAI) : Trigger(botAI, "hand of freedom on party", 1) {}

    Unit* GetTarget() override;
    std::string const GetTargetName() override { return "party member snared target"; }
    bool IsActive() override;
};

// Targets shared by the PvP triggers and their actions; null when nothing should be cast.
Unit* FindHandOfSacrificeTarget(PlayerbotAI* botAI);
Unit* FindPvpBeaconTarget(PlayerbotAI* botAI);
Unit* FindPvpSacredShieldTarget(PlayerbotAI* botAI);

// A party member (never the paladin) below 45% in PvP, or a tank, while the paladin itself is healthy.
class HandOfSacrificeOnPartyTrigger : public Trigger
{
public:
    HandOfSacrificeOnPartyTrigger(PlayerbotAI* botAI) : Trigger(botAI, "hand of sacrifice on party") {}

    bool IsActive() override;
};

class DivineShieldStunnedTrigger : public Trigger
{
public:
    DivineShieldStunnedTrigger(PlayerbotAI* botAI) : Trigger(botAI, "divine shield stunned") {}

    bool IsActive() override;
};

// Low health under attack while Divine Shield is on cooldown: both cause Forbearance, so the shield goes first.
class DivineProtectionPressureTrigger : public Trigger
{
public:
    DivineProtectionPressureTrigger(PlayerbotAI* botAI) : Trigger(botAI, "divine protection pressure") {}

    bool IsActive() override;
};

// PvP heal push under Concentration Aura: silence and interrupt immunity while someone is low.
class AuraMasteryTrigger : public Trigger
{
public:
    AuraMasteryTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aura mastery") {}

    bool IsActive() override;
};

class BeaconOfLightOnPvpPartnerTrigger : public Trigger
{
public:
    BeaconOfLightOnPvpPartnerTrigger(PlayerbotAI* botAI) : Trigger(botAI, "beacon of light on pvp partner", 2) {}

    bool IsActive() override { return FindPvpBeaconTarget(botAI) != nullptr; }
};

class SacredShieldOnPvpTargetTrigger : public Trigger
{
public:
    SacredShieldOnPvpTargetTrigger(PlayerbotAI* botAI) : Trigger(botAI, "sacred shield on pvp target", 2) {}

    bool IsActive() override { return FindPvpSacredShieldTarget(botAI) != nullptr; }
};

class AvengingWrathTrigger : public BoostTrigger
{
public:
    AvengingWrathTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "avenging wrath") {}

    // PvP: Avenging Wrath locks out Divine Shield for 30s, so a hurt paladin keeps the bubble instead.
    bool IsActive() override;
};

// ---- PvP (all gated by ai::pvp::IsInPvpCombat) ----

// Art of War proc (instant Flash of Light) while the paladin or a party member is low: heal instead of Exorcism.
class ArtOfWarHealTrigger : public Trigger
{
public:
    ArtOfWarHealTrigger(PlayerbotAI* botAI) : Trigger(botAI, "art of war heal") {}

    bool IsActive() override;
};

// Ret keeps its own Sacred Shield on itself when it has none out on the group.
class SacredShieldOnSelfTrigger : public Trigger
{
public:
    SacredShieldOnSelfTrigger(PlayerbotAI* botAI) : Trigger(botAI, "sacred shield on self", 2) {}

    bool IsActive() override;
};

// Repentance on an enemy healer casting a heal; Hammer of Justice (higher relevance) goes first when ready.
class RepentanceOnHealerPvpTrigger : public InterruptEnemyHealerTrigger
{
public:
    RepentanceOnHealerPvpTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "repentance") {}

    std::string const getName() override { return "repentance on enemy healer pvp"; }
    bool IsActive() override;
};

// Party member (not the paladin) in Cleanse range under magic/poison loss of control (poly, fear, HoJ, root...).
Unit* FindCleanseControlTarget(PlayerbotAI* botAI);

class CleanseControlOnPartyTrigger : public Trigger
{
public:
    CleanseControlOnPartyTrigger(PlayerbotAI* botAI) : Trigger(botAI, "cleanse cc on party") {}

    bool IsActive() override { return FindCleanseControlTarget(botAI) != nullptr; }
};

// Holy: someone is about to die, Divine Favor makes the next Holy Shock / Holy Light a guaranteed crit.
// Ret: Seal of Righteousness is the PvP seal (burst with short cooldowns, no stack ramp on target swaps). Not below
// low mana, where the "low mana" trigger keeps Seal of Wisdom.
class SealOfRighteousnessPvpTrigger : public Trigger
{
public:
    SealOfRighteousnessPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "seal of righteousness pvp") {}

    bool IsActive() override;
};

// Holy: Holy Shock nearly on cooldown in PvP, already for a partner below 70%.
class HolyShockPvpTrigger : public Trigger
{
public:
    HolyShockPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "holy shock pvp") {}

    bool IsActive() override;
};

class DivineFavorEmergencyTrigger : public Trigger
{
public:
    DivineFavorEmergencyTrigger(PlayerbotAI* botAI) : Trigger(botAI, "divine favor emergency") {}

    bool IsActive() override;
};

// ---- PvP round 2, Holy (every finder checks ai::pvp::IsInPvpCombat) ----

// Holy: an enemy player in melee on a group member (or the paladin) below 60%, within Hammer of Justice range, not
// controlled, stun DR at full or half -> Hammer of Justice as a peel (healer bots are not in the bt pvp stun chain).
Unit* FindHolyHojPeelTarget(PlayerbotAI* botAI);

class HolyHojPeelPvpTrigger : public Trigger
{
public:
    HolyHojPeelPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp hammer of justice peel") {}

    bool IsActive() override { return FindHolyHojPeelTarget(botAI) != nullptr; }
};

// Holy in PvP: Divine Plea halves healing for 15 s, so only while nobody in range is below 60% and no enemy player
// is in melee on the paladin.
bool HolyPvpDivinePleaSafe(PlayerbotAI* botAI);

class BlessingNeededTrigger : public Trigger
{
public:
    BlessingNeededTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "blessing needed", 4) {}

    bool IsBuffTrigger() override { return true; }
    bool IsActive() override { return true; }
};

// ---- Retribution PvP round 2 (all gated by ai::pvp::IsInPvpCombat) -------------------------------------------------

// Ret Avenging Wrath: in PvP only with the player target in melee reach (20 s are not spent running after it).
class RetAvengingWrathTrigger : public AvengingWrathTrigger
{
public:
    RetAvengingWrathTrigger(PlayerbotAI* botAI) : AvengingWrathTrigger(botAI) {}

    std::string const getName() override { return "ret avenging wrath"; }
    bool IsActive() override;
};

// Player target below 20% within 30 yd: Hammer of Wrath (instant ranged execute) ahead of the melee rotation.
class HammerOfWrathPvpTrigger : public Trigger
{
public:
    HammerOfWrathPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp hammer of wrath") {}

    bool IsActive() override;
};

// Art of War proc with the player target within 30 yd: instant Exorcism, also while chasing (above "reach melee").
class ArtOfWarExorcismPvpTrigger : public Trigger
{
public:
    ArtOfWarExorcismPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp art of war exorcism") {}

    bool IsActive() override;
};
// ---- end Retribution PvP round 2 ---------------------------------------------------------------------------------

// ---- PvP round 3 (arena telemetry v24; every finder checks ai::pvp::IsInPvpCombat) --------------------------------

// Lay on Hands target in PvP: the paladin itself below 30% when Divine Shield cannot save it (cooldown, Forbearance)
// and its own Lay on Hands is not locked out (Forbearance / Avenging Wrath marker / immune shield marker), else the
// lowest group member in range below 25%. The generic "critical health" Lay on Hands never fired in 64 bench
// matches: Divine Protection / Divine Shield at 45% / 25% put Forbearance on the paladin first.
Unit* FindPvpLayOnHandsTarget(PlayerbotAI* botAI);

// PvP: Divine Shield or the paladin's own Lay on Hands can still be used. Divine Protection's Forbearance would lock
// both out for 2 min, so it waits until neither is available.
bool PaladinPvpStrongerSaveReady(PlayerbotAI* botAI);

class PvpLayOnHandsTrigger : public Trigger
{
public:
    PvpLayOnHandsTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp lay on hands") {}

    bool IsActive() override { return FindPvpLayOnHandsTarget(botAI) != nullptr; }
};
// ---- end PvP round 3 ---------------------------------------------------------------------------------------------

// ---- Hammer of Justice / Repentance as interrupts and CC (PvE + PvP) -------------------------------------------------
// The stock "hammer of justice interrupt" / "... on enemy healer" / "repentance ..." triggers asked
// PlayerbotAI::IsInterruptableSpellCasting, which only accepts interrupt / silence spells: a stun or an incapacitate
// never qualified, so a paladin never cast Hammer of Justice or Repentance (bench: 0 casts in arenas and duels).
namespace ai::paladin
{
constexpr uint8 CONTROL_PICK_CURRENT = 1;   // the current target
constexpr uint8 CONTROL_PICK_HEALER = 2;    // an enemy casting a beneficial spell (heal), current target included only
                                            // with CONTROL_PICK_CURRENT
constexpr uint8 CONTROL_PICK_ATTACKER = 4;  // any other attacker casting

// An enemy in `spell`'s range (Hammer of Justice 10 yd, Repentance 20 yd) casting or channeling, that the control can
// land on: creature type, immunities, PvP diminishing returns and interrupt timing (no fake-cast bait). Healers first,
// then the current target, then other attackers. Nullptr while the spell is unknown (Repentance is a talent) or on
// cooldown.
Unit* FindControlInterruptTarget(PlayerbotAI* botAI, std::string const& spell, uint8 pick);
}  // namespace ai::paladin

class PaladinControlInterruptTrigger : public Trigger
{
public:
    PaladinControlInterruptTrigger(PlayerbotAI* botAI, std::string const name, std::string const spell, uint8 pick)
        : Trigger(botAI, name), controlSpell(spell), pick(pick)
    {
    }

    bool IsActive() override;

private:
    std::string const controlSpell;
    uint8 const pick;
};

// Ret: Repentance (20 yd) stops a cast Hammer of Justice cannot (on cooldown or out of its 10 yd). PvP: never on the
// current target (our own damage would break it at once; the 60 s cooldown is worth more as off-target CC).
class RepentanceInterruptPaladinTrigger : public Trigger
{
public:
    RepentanceInterruptPaladinTrigger(PlayerbotAI* botAI) : Trigger(botAI, "repentance interrupt") {}

    bool IsActive() override;
};

uint8 RepentanceInterruptPick(PlayerbotAI* botAI);

// Ret PvP: Hammer of Justice on the player target as a burst stun (melee reach, target under 50% with its PvP trinket
// spent, or under 30%) or a defensive stun (paladin under 35%): not controlled, not immune, stun DR not exhausted.
// Stands down under "bt pvp" (its team stun chain owns the timing).
class RetHojStunPvpTrigger : public Trigger
{
public:
    RetHojStunPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp hammer of justice stun") {}

    bool IsActive() override;
};

#endif

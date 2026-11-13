/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PALADINACTIONS_H
#define PLAYERBOTS_PALADINACTIONS_H

#include "AiObject.h"
#include "GenericSpellActions.h"
#include "PaladinHelper.h"

// seals
BUFF_ACTION(CastSealOfRighteousnessAction, "seal of righteousness");
BUFF_ACTION(CastSealOfJusticeAction, "seal of justice");
BUFF_ACTION(CastSealOfLightAction, "seal of light");
BUFF_ACTION(CastSealOfWisdomAction, "seal of wisdom");
BUFF_ACTION(CastSealOfCommandAction, "seal of command");
BUFF_ACTION(CastSealOfVengeanceAction, "seal of vengeance");
BUFF_ACTION(CastSealOfCorruptionAction, "seal of corruption");

// judgements
SPELL_ACTION(CastJudgementAction, "judgement");

SPELL_ACTION(CastJudgementOfLightAction, "judgement of light");
SPELL_ACTION(CastJudgementOfWisdomAction, "judgement of wisdom");
SPELL_ACTION(CastJudgementOfJusticeAction, "judgement of justice");

// auras
BUFF_ACTION(CastDevotionAuraAction, "devotion aura");
BUFF_ACTION(CastRetributionAuraAction, "retribution aura");
BUFF_ACTION(CastConcentrationAuraAction, "concentration aura");
BUFF_ACTION(CastShadowResistanceAuraAction, "shadow resistance aura");
BUFF_ACTION(CastFrostResistanceAuraAction, "frost resistance aura");
BUFF_ACTION(CastFireResistanceAuraAction, "fire resistance aura");
BUFF_ACTION(CastCrusaderAuraAction, "crusader aura");
BUFF_ACTION(CastSanctityAuraAction, "sanctity aura");

SPELL_ACTION(CastHolyShockAction, "holy shock");

// consecration
MELEE_ACTION(CastConsecrationAction, "consecration");

// repentance
SNARE_ACTION(CastRepentanceSnareAction, "repentance");
DEBUFF_ACTION(CastRepentanceAction, "repentance");
ENEMY_HEALER_ACTION(CastRepentanceOnHealerAction, "repentance");

// hamme of wrath
SPELL_ACTION(CastHammerOfWrathAction, "hammer of wrath");

// buffs
BUFF_ACTION(CastDivineFavorAction, "divine favor");

// blessings

// fury
BUFF_ACTION(CastRighteousFuryAction, "righteous fury");

class CastDivineStormAction : public CastMeleeSpellAction
{
public:
    CastDivineStormAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "divine storm") {}
};

class CastCrusaderStrikeAction : public CastMeleeSpellAction
{
public:
    CastCrusaderStrikeAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "crusader strike") {}
};

class CastSealSpellAction : public CastBuffSpellAction
{
public:
    CastSealSpellAction(PlayerbotAI* botAI, std::string const name) : CastBuffSpellAction(botAI, name) {}

    bool isUseful() override;
};

class CastHolyLightAction : public CastHealingSpellAction
{
public:
    CastHolyLightAction(PlayerbotAI* botAI) : CastHealingSpellAction(botAI, "holy light") {}
};

class CastHolyShockOnPartyAction : public HealPartyMemberAction
{
public:
    CastHolyShockOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "holy shock", 25.0f, HealingManaEfficiency::LOW) {}
};

class CastHolyLightOnPartyAction : public HealPartyMemberAction
{
public:
    CastHolyLightOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "holy light", 50.0f, HealingManaEfficiency::MEDIUM) {}
};

class CastFlashOfLightAction : public CastHealingSpellAction
{
public:
    CastFlashOfLightAction(PlayerbotAI* botAI) : CastHealingSpellAction(botAI, "flash of light") {}
};

class CastFlashOfLightOnPartyAction : public HealPartyMemberAction
{
public:
    CastFlashOfLightOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "flash of light", 15.0f, HealingManaEfficiency::HIGH) {}
};

class CastLayOnHandsAction : public CastHealingSpellAction
{
public:
    CastLayOnHandsAction(PlayerbotAI* botAI) : CastHealingSpellAction(botAI, "lay on hands") {}

    // Self-cast under Forbearance / the immunity markers failed TARGET_AURASTATE every tick at critical health (bench
    // Ret duels: ~7 failed Lay on Hands a match after Divine Shield, each costing a react delay). PvE and PvP.
    bool isUseful() override
    {
        return !ai::paladin::LayOnHandsLockedOut(bot, GetTarget()) && CastHealingSpellAction::isUseful();
    }
};

class CastLayOnHandsOnPartyAction : public HealPartyMemberAction
{
public:
    CastLayOnHandsOnPartyAction(PlayerbotAI* botAI) : HealPartyMemberAction(botAI, "lay on hands") {}

    bool isUseful() override
    {
        return !ai::paladin::LayOnHandsLockedOut(bot, GetTarget()) && HealPartyMemberAction::isUseful();
    }
};

class CastDivineProtectionAction : public CastBuffSpellAction
{
public:
    CastDivineProtectionAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "divine protection") {}

    // PvP round 3: not while Divine Shield or the paladin's own Lay on Hands is ready (PaladinPvpStrongerSaveReady).
    bool isUseful() override;
};

class CastDivineProtectionOnPartyAction : public HealPartyMemberAction
{
public:
    CastDivineProtectionOnPartyAction(PlayerbotAI* botAI) : HealPartyMemberAction(botAI, "divine protection") {}

    std::string const getName() override { return "divine protection on party"; }
};

class CastDivineShieldAction : public CastBuffUsableWhileControlledAction
{
public:
    CastDivineShieldAction(PlayerbotAI* botAI) : CastBuffUsableWhileControlledAction(botAI, "divine shield") {}

    // Under Forbearance / the Avenging Wrath marker the cast fails CASTER_AURASTATE (bench Ret duels: 11-17 a run).
    bool isUseful() override
    {
        return !ai::paladin::HasImmunityLockout(bot) && CastBuffUsableWhileControlledAction::isUseful();
    }
};

class CastHolyWrathAction : public CastMeleeSpellAction
{
public:
    CastHolyWrathAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "holy wrath") {}
};

class CastHammerOfJusticeAction : public CastMeleeSpellAction
{
public:
    CastHammerOfJusticeAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "hammer of justice") {}
};

class CastHammerOfTheRighteousAction : public CastMeleeSpellAction
{
public:
    CastHammerOfTheRighteousAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "hammer of the righteous") {}
};

class CastPurifyPoisonAction : public CastCureSpellAction
{
public:
    CastPurifyPoisonAction(PlayerbotAI* botAI) : CastCureSpellAction(botAI, "purify") {}
};

class CastPurifyDiseaseAction : public CastCureSpellAction
{
public:
    CastPurifyDiseaseAction(PlayerbotAI* botAI) : CastCureSpellAction(botAI, "purify") {}
};

class CastPurifyPoisonOnPartyAction : public CurePartyMemberAction
{
public:
    CastPurifyPoisonOnPartyAction(PlayerbotAI* botAI) : CurePartyMemberAction(botAI, "purify", DISPEL_POISON) {}

    std::string const getName() override { return "purify poison on party"; }
};

class CastPurifyDiseaseOnPartyAction : public CurePartyMemberAction
{
public:
    CastPurifyDiseaseOnPartyAction(PlayerbotAI* botAI) : CurePartyMemberAction(botAI, "purify", DISPEL_DISEASE) {}

    std::string const getName() override { return "purify disease on party"; }
};

class CastHandOfReckoningAction : public CastSpellAction
{
public:
    CastHandOfReckoningAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "hand of reckoning") {}
};

class CastRighteousDefenseAction : public CastSpellAction
{
public:
    CastRighteousDefenseAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "righteous defense") {}
    virtual Unit* GetTarget() override;
};

class CastCleansePoisonAction : public CastCureSpellAction
{
public:
    CastCleansePoisonAction(PlayerbotAI* botAI) : CastCureSpellAction(botAI, "cleanse") {}
};

class CastCleanseDiseaseAction : public CastCureSpellAction
{
public:
    CastCleanseDiseaseAction(PlayerbotAI* botAI) : CastCureSpellAction(botAI, "cleanse") {}
};

class CastCleanseMagicAction : public CastCureSpellAction
{
public:
    CastCleanseMagicAction(PlayerbotAI* botAI) : CastCureSpellAction(botAI, "cleanse") {}
};

class CastCleansePoisonOnPartyAction : public CurePartyMemberAction
{
public:
    CastCleansePoisonOnPartyAction(PlayerbotAI* botAI) : CurePartyMemberAction(botAI, "cleanse", DISPEL_POISON) {}

    std::string const getName() override { return "cleanse poison on party"; }
};

class CastCleanseDiseaseOnPartyAction : public CurePartyMemberAction
{
public:
    CastCleanseDiseaseOnPartyAction(PlayerbotAI* botAI) : CurePartyMemberAction(botAI, "cleanse", DISPEL_DISEASE) {}

    std::string const getName() override { return "cleanse disease on party"; }
};

class CastCleanseMagicOnPartyAction : public CurePartyMemberAction
{
public:
    CastCleanseMagicOnPartyAction(PlayerbotAI* botAI) : CurePartyMemberAction(botAI, "cleanse", DISPEL_MAGIC) {}

    std::string const getName() override { return "cleanse magic on party"; }
};

BEGIN_SPELL_ACTION(CastAvengersShieldAction, "avenger's shield")
END_SPELL_ACTION()

BEGIN_SPELL_ACTION(CastExorcismAction, "exorcism")
END_SPELL_ACTION()

class CastHolyShieldAction : public CastBuffSpellAction
{
public:
    CastHolyShieldAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "holy shield") {}
};

class CastRedemptionAction : public ResurrectPartyMemberAction
{
public:
    CastRedemptionAction(PlayerbotAI* botAI) : ResurrectPartyMemberAction(botAI, "redemption") {}
};

class CastHammerOfJusticeOnEnemyHealerAction : public CastSpellOnEnemyHealerAction
{
public:
    CastHammerOfJusticeOnEnemyHealerAction(PlayerbotAI* botAI)
        : CastSpellOnEnemyHealerAction(botAI, "hammer of justice") {}
};

namespace ai::paladin
{
Unit* FindControlInterruptTarget(PlayerbotAI* botAI, std::string const& spell, uint8 pick);
}
uint8 RepentanceInterruptPick(PlayerbotAI* botAI);

// Hammer of Justice / Repentance on ai::paladin::FindControlInterruptTarget (see PaladinTriggers.h).
class CastPaladinControlInterruptAction : public CastSpellAction
{
public:
    CastPaladinControlInterruptAction(PlayerbotAI* botAI, std::string const name, std::string const spell, uint8 pick)
        : CastSpellAction(botAI, spell), actionName(name), pick(pick)
    {
    }

    std::string const getName() override { return actionName; }
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
    Unit* GetTarget() override
    {
        return ai::paladin::FindControlInterruptTarget(botAI, spell, pick ? pick : RepentanceInterruptPick(botAI));
    }
    bool isUseful() override { return GetTarget() && CastSpellAction::isUseful(); }

private:
    std::string const actionName;
    uint8 const pick;  // 0: RepentanceInterruptPick
};

// Ret PvP: Hammer of Justice on the current target from up to 10 yd (the melee "hammer of justice" needs 5 yd).
class CastHammerOfJusticeStunAction : public CastSpellAction
{
public:
    CastHammerOfJusticeStunAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "hammer of justice") {}

    std::string const getName() override { return "hammer of justice stun"; }
};

class CastHammerOfJusticeSnareAction : public CastSnareSpellAction
{
public:
    CastHammerOfJusticeSnareAction(PlayerbotAI* botAI) : CastSnareSpellAction(botAI, "hammer of justice") {}
};

class CastSenseUndeadAction : public CastBuffSpellAction
{
public:
    CastSenseUndeadAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "sense undead") {}
};

class CastTurnUndeadAction : public CastBuffSpellAction
{
public:
    CastTurnUndeadAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "turn undead") {}

    Value<Unit*>* GetTargetValue() override;
};

class CastHandOfFreedomOnPartyAction : public CastBuffSpellAction, public PartyMemberActionNameSupport
{
public:
    CastHandOfFreedomOnPartyAction(PlayerbotAI* botAI)
        : CastBuffSpellAction(botAI, "hand of freedom"), PartyMemberActionNameSupport("hand of freedom") {}

    Unit* GetTarget() override;
    Value<Unit*>* GetTargetValue() override;
    std::string const GetTargetName() override { return "party member snared target"; }
    std::string const getName() override { return PartyMemberActionNameSupport::getName(); }
    bool isUseful() override;
};

// 3.3.5 name; "blessing of protection" never resolved to a spell id. In PvP only against physical pressure.
class CastHandOfProtectionOnPartyAction : public CastProtectSpellAction
{
public:
    CastHandOfProtectionOnPartyAction(PlayerbotAI* botAI) : CastProtectSpellAction(botAI, "hand of protection") {}

    std::string const getName() override { return "hand of protection on party"; }
    bool isUseful() override;
};

class CastHandOfSacrificeOnPartyAction : public CastSpellAction
{
public:
    CastHandOfSacrificeOnPartyAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "hand of sacrifice") {}

    Unit* GetTarget() override;
    std::string const getName() override { return "hand of sacrifice on party"; }
    bool isUseful() override;
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

BUFF_ACTION(CastAuraMasteryAction, "aura mastery");

class CastBeaconOfLightOnPvpPartnerAction : public CastSpellAction
{
public:
    CastBeaconOfLightOnPvpPartnerAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "beacon of light") {}

    Unit* GetTarget() override;
    std::string const getName() override { return "beacon of light on pvp partner"; }
    bool isUseful() override;
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

class CastSacredShieldOnPvpTargetAction : public CastSpellAction
{
public:
    CastSacredShieldOnPvpTargetAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "sacred shield") {}

    Unit* GetTarget() override;
    std::string const getName() override { return "sacred shield on pvp target"; }
    bool isUseful() override;
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

class CastDivinePleaAction : public CastBuffSpellAction
{
public:
    CastDivinePleaAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "divine plea") {}

    // PvP Holy: not while a group member is low or a melee is on the paladin (HolyPvpDivinePleaSafe).
    bool isUseful() override;
};

// PvP Holy: Hammer of Justice on the enemy player beating on a hurt group member (FindHolyHojPeelTarget).
class CastHammerOfJusticePeelAction : public CastSpellAction
{
public:
    CastHammerOfJusticePeelAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "hammer of justice") {}

    std::string const getName() override { return "hammer of justice on pvp peel"; }
    Unit* GetTarget() override;
};

class ShieldOfRighteousnessAction : public CastMeleeSpellAction
{
public:
    ShieldOfRighteousnessAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "shield of righteousness") {}
};

class CastBeaconOfLightOnMainTankAction : public BuffOnMainTankAction
{
public:
    CastBeaconOfLightOnMainTankAction(PlayerbotAI* botAI) : BuffOnMainTankAction(botAI, "beacon of light", true) {}
};

class CastSacredShieldOnMainTankAction : public BuffOnMainTankAction
{
public:
    CastSacredShieldOnMainTankAction(PlayerbotAI* botAI) : BuffOnMainTankAction(botAI, "sacred shield", false) {}
};

class CastAvengingWrathAction : public CastBuffSpellAction
{
public:
    CastAvengingWrathAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "avenging wrath") {}
};

class CastDivineIlluminationAction : public CastBuffSpellAction
{
public:
    CastDivineIlluminationAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "divine illumination") {}
};

class CastDivineSacrificeAction : public CastBuffSpellAction
{
public:
    CastDivineSacrificeAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "divine sacrifice") {}
    bool isUseful() override;
};

class CastCancelDivineSacrificeAction : public Action
{
public:
    CastCancelDivineSacrificeAction(PlayerbotAI* botAI) : Action(botAI, "cancel divine sacrifice") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};


// PvP: Cleanse on the party member held by a magic or poison loss of control (FindCleanseControlTarget).
class CastCleanseControlOnPartyAction : public CastSpellAction
{
public:
    CastCleanseControlOnPartyAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "cleanse") {}

    Unit* GetTarget() override;
    std::string const getName() override { return "cleanse cc on party"; }
    bool isUseful() override;
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

// PvP Ret: Sacred Shield kept on the paladin itself.
class CastSacredShieldOnSelfAction : public CastBuffSpellAction
{
public:
    CastSacredShieldOnSelfAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "sacred shield") {}

    std::string const getName() override { return "sacred shield on self"; }
};

// PvP round 3: Lay on Hands on FindPvpLayOnHandsTarget (the paladin when Divine Shield cannot save it, else the lowest
// member in range below 25%).
class CastLayOnHandsOnPvpTargetAction : public CastSpellAction
{
public:
    CastLayOnHandsOnPvpTargetAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "lay on hands") {}

    std::string const getName() override { return "lay on hands on pvp target"; }
    Unit* GetTarget() override;
    bool isUseful() override;
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

#endif

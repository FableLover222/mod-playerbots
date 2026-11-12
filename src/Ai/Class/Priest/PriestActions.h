/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PRIESTACTIONS_H
#define PLAYERBOTS_PRIESTACTIONS_H

#include "GenericSpellActions.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "PvpOffensiveDispel.h"

class PlayerbotAI;

// disc
class CastPowerWordFortitudeAction : public GroupBuffSpellAction
{
public:
    CastPowerWordFortitudeAction(PlayerbotAI* botAI)
        : GroupBuffSpellAction(botAI, "power word: fortitude") {}
};

class CastPowerWordFortitudeOnPartyAction : public GroupBuffOnPartyAction
{
public:
    CastPowerWordFortitudeOnPartyAction(PlayerbotAI* botAI)
        : GroupBuffOnPartyAction(botAI, "power word: fortitude") {}
};
BUFF_ACTION(CastPowerWordShieldAction, "power word: shield");

BUFF_ACTION(CastInnerFireAction, "inner fire");
CURE_ACTION(CastDispelMagicAction, "dispel magic");
CURE_PARTY_ACTION(CastDispelMagicOnPartyAction, "dispel magic", DISPEL_MAGIC);
SPELL_ACTION(CastDispelMagicOnTargetAction, "dispel magic");
CC_ACTION(CastShackleUndeadAction, "shackle undead");
SPELL_ACTION_U(CastManaBurnAction, "mana burn",
               AI_VALUE2(uint8, "mana", "self target") < 50 && AI_VALUE2(uint8, "mana", "current target") >= 20);
BUFF_ACTION(CastLevitateAction, "levitate");
class CastDivineSpiritAction : public GroupBuffSpellAction
{
public:
    CastDivineSpiritAction(PlayerbotAI* botAI)
        : GroupBuffSpellAction(botAI, "divine spirit") {}
};

class CastDivineSpiritOnPartyAction : public GroupBuffOnPartyAction
{
public:
    CastDivineSpiritOnPartyAction(PlayerbotAI* botAI)
        : GroupBuffOnPartyAction(botAI, "divine spirit") {}
};
// disc 2.4.3
SPELL_ACTION(CastMassDispelAction, "mass dispel");

// disc talents
BUFF_ACTION(CastPowerInfusionAction, "power infusion");
BUFF_PARTY_ACTION(CastPowerInfusionOnPartyAction, "power infusion");
BUFF_ACTION(CastInnerFocusAction, "inner focus");
// disc 2.4.3 talents
// Pain Suppression (33206) carries SPELL_ATTR5_ALLOW_WHILE_STUNNED: keep it castable on self while stunned.
class CastPainSuppressionAction : public CastBuffUsableWhileControlledAction
{
public:
    CastPainSuppressionAction(PlayerbotAI* botAI) : CastBuffUsableWhileControlledAction(botAI, "pain suppression") {}
};
PROTECT_ACTION(CastPainSuppressionProtectAction, "pain suppression");

// holy
HEAL_ACTION(CastLesserHealAction, "lesser heal");
HEAL_ACTION(CastHealAction, "heal");
HEAL_ACTION(CastGreaterHealAction, "greater heal");
HEAL_ACTION(CastFlashHealAction, "flash heal");
HEAL_ACTION(CastRenewAction, "renew");
HEAL_PARTY_ACTION(CastLesserHealOnPartyAction, "lesser heal", 50.0f, HealingManaEfficiency::MEDIUM);
HEAL_PARTY_ACTION(CastHealOnPartyAction, "heal", 50.0f, HealingManaEfficiency::MEDIUM);
HEAL_PARTY_ACTION(CastGreaterHealOnPartyAction, "greater heal", 50.0f, HealingManaEfficiency::MEDIUM);
HEAL_PARTY_ACTION(CastPowerWordShieldOnPartyAction, "power word: shield", 15.0f, HealingManaEfficiency::VERY_HIGH);
HEAL_PARTY_ACTION(CastFlashHealOnPartyAction, "flash heal", 15.0f, HealingManaEfficiency::LOW);

// v52 (PvP, not legacy; Disc): the "pvp disc flash heal" Flash Heal. A cast-time spell is refused while the bot moves
// (PlayerbotAI::CanCastSpell), so the PvP flee / regroup steps kept the priest on instants only (bench v48: 0-1.1 Flash
// Heals a match, Shadow Word: Pain 6-10). It stops a movement in progress first - except a kite step away from a
// slowed / rooted melee, which finishes (the next tick casts).
class CastPvpDiscFlashHealAction : public HealPartyMemberAction
{
public:
    CastPvpDiscFlashHealAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "flash heal", 15.0f, HealingManaEfficiency::LOW) {}

    std::string const getName() override { return "pvp disc flash heal"; }
    bool isPossible() override;
};
HEAL_PARTY_ACTION(CastRenewOnPartyAction, "renew", 15.0f, HealingManaEfficiency::VERY_HIGH);

// v54 (PvP, not legacy; Disc under melee pressure, "pvp disc self pressure"): `spell` on the priest itself below
// `belowPct` health. Power Word: Shield waits out Weakened Soul; Prayer of Mending counts any priest's copy.
class CastPvpDiscSelfHealAction : public CastHealingSpellAction
{
public:
    CastPvpDiscSelfHealAction(PlayerbotAI* botAI, std::string const name, std::string const spell, float belowPct,
                              bool isOwner = true)
        : CastHealingSpellAction(botAI, spell, 15.0f, HealingManaEfficiency::HIGH, isOwner),
          actionName(name),
          belowPct(belowPct)
    {
    }

    std::string const getName() override { return actionName; }
    std::string const GetTargetName() override { return "self target"; }
    bool isUseful() override;

private:
    std::string const actionName;
    float const belowPct;
};
// HEAL_PARTY_ACTION(CastPrayerOfMendingAction, "prayer of mending", 10.0f, HealingManaEfficiency::HIGH);
class CastPrayerOfMendingAction : public HealPartyMemberAction
{
public:
    CastPrayerOfMendingAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "prayer of mending", 10.0f, HealingManaEfficiency::HIGH, false)
    {
    }
};

HEAL_PARTY_ACTION(CastBindingHealAction, "binding heal", 15.0f, HealingManaEfficiency::MEDIUM);
HEAL_PARTY_ACTION(CastPrayerOfHealingAction, "prayer of healing", 15.0f, HealingManaEfficiency::MEDIUM);
// AOE_HEAL_ACTION(CastCircleOfHealingAction, "circle of healing", 15.0f, HealingManaEfficiency::HIGH);
class CastCircleOfHealingAction : public HealPartyMemberAction
{
public:
    CastCircleOfHealingAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "circle of healing", 15.0f, HealingManaEfficiency::HIGH)
    {
    }
};
AOE_HEAL_ACTION(CastLightwellAction, "lightwell", 15.0f, HealingManaEfficiency::MEDIUM);

SPELL_ACTION(CastSmiteAction, "smite");
SPELL_ACTION(CastHolyNovaAction, "holy nova");

RESS_ACTION(CastResurrectionAction, "resurrection");

CURE_ACTION(CastCureDiseaseAction, "cure disease");
CURE_PARTY_ACTION(CastCureDiseaseOnPartyAction, "cure disease", DISPEL_DISEASE);
CURE_ACTION(CastAbolishDiseaseAction, "abolish disease");
CURE_PARTY_ACTION(CastAbolishDiseaseOnPartyAction, "abolish disease", DISPEL_DISEASE);

// DEBUFF_CHECKISOWNER_ACTION(CastHolyFireAction, "holy fire");
class CastHolyFireAction : public CastDebuffSpellAction
{
public:
    CastHolyFireAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "holy fire", true, 0.0f) {}
};

// shadow 2.4.3
// BUFF_ACTION(CastShadowfiendAction, "shadowfiend");
SPELL_ACTION(CastShadowWordDeathAction, "shadow word: death");

// shadow
// v52 (PvP, not legacy, healer priests): Shadow Word: Pain waits while a member is below 80% or an enemy melee player is
// on / next to the priest, and is not re-applied on a target within 15 s of the last cast (a Cleanse took it). Bench v48:
// the Disc priest cast it 6-10 times a match - "shadow word: pain on attacker" (shadow aoe, added for every priest in
// arenas) at ACTION_NORMAL + 5 tied the medium-health Flash Heal and beat the Cleanse every time.
class PvpHealerShadowWordPainGate
{
public:
    bool Allows(PlayerbotAI* botAI, Unit* target) const;
    void Cast(Unit* target);

private:
    ObjectGuid lastTarget;
    uint32 lastCastMs = 0;
};

class CastShadowWordPainAction : public CastDebuffSpellAction
{
public:
    CastShadowWordPainAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "shadow word: pain", true) {}

    bool isUseful() override { return gate.Allows(botAI, GetTarget()) && CastDebuffSpellAction::isUseful(); }
    bool Execute(Event event) override
    {
        Unit* target = GetTarget();
        if (!CastDebuffSpellAction::Execute(event))
            return false;
        gate.Cast(target);
        return true;
    }

private:
    PvpHealerShadowWordPainGate gate;
};

class CastShadowWordPainOnAttackerAction : public CastDebuffSpellOnAttackerAction
{
public:
    CastShadowWordPainOnAttackerAction(PlayerbotAI* botAI)
        : CastDebuffSpellOnAttackerAction(botAI, "shadow word: pain") {}

    bool isUseful() override
    {
        return gate.Allows(botAI, GetTarget()) && CastDebuffSpellOnAttackerAction::isUseful();
    }
    bool Execute(Event event) override
    {
        Unit* target = GetTarget();
        if (!CastDebuffSpellOnAttackerAction::Execute(event))
            return false;
        gate.Cast(target);
        return true;
    }

private:
    PvpHealerShadowWordPainGate gate;
};
SPELL_ACTION(CastMindBlastAction, "mind blast");
SPELL_ACTION(CastPsychicScreamAction, "psychic scream");
DEBUFF_ACTION(CastMindSootheAction, "mind soothe");
class CastFadeAction : public CastBuffSpellAction
{
public:
    CastFadeAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "fade") {}
    bool isUseful() override;
};
class CastShadowProtectionAction : public GroupBuffSpellAction
{
public:
    CastShadowProtectionAction(PlayerbotAI* botAI)
        : GroupBuffSpellAction(botAI, "shadow protection") {}
};

class CastShadowProtectionOnPartyAction : public GroupBuffOnPartyAction
{
public:
    CastShadowProtectionOnPartyAction(PlayerbotAI* botAI)
        : GroupBuffOnPartyAction(botAI, "shadow protection") {}
};

// shadow talents
SPELL_ACTION(CastMindFlayAction, "mind flay");
BUFF_ACTION(CastVampiricEmbraceAction, "vampiric embrace");
BUFF_ACTION(CastShadowformAction, "shadowform");
SPELL_ACTION(CastSilenceAction, "silence");
ENEMY_HEALER_ACTION(CastSilenceOnEnemyHealerAction, "silence");
// shadow talents 2.4.3
DEBUFF_CHECKISOWNER_ACTION(CastVampiricTouchAction, "vampiric touch");
DEBUFF_ENEMY_ACTION(CastVampiricTouchOnAttackerAction, "vampiric touch");
// racials
DEBUFF_CHECKISOWNER_ACTION(CastDevouringPlagueAction, "devouring plague");
BUFF_ACTION(CastTouchOfWeaknessAction, "touch of weakness");
DEBUFF_ACTION(CastHexOfWeaknessAction, "hex of weakness");
BUFF_ACTION(CastShadowguardAction, "shadowguard");
HEAL_ACTION(CastDesperatePrayerAction, "desperate prayer");
SPELL_ACTION_U(CastStarshardsAction, "starshards",
               (AI_VALUE2(uint8, "mana", "self target") > 50 && AI_VALUE(Unit*, "current target") &&
                AI_VALUE2(float, "distance", "current target") > 15.0f));
BUFF_ACTION(CastElunesGraceAction, "elune's grace");
BUFF_ACTION(CastFeedbackAction, "feedback");
BUFF_ACTION(CastSymbolOfHopeAction, "symbol of hope");
SPELL_ACTION(CastConsumeMagicAction, "consume magic");
SNARE_ACTION(CastChastiseAction, "chastise");

class CastRemoveShadowformAction : public Action
{
public:
    CastRemoveShadowformAction(PlayerbotAI* botAI) : Action(botAI, "remove shadowform") {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

// Buff prerequisite (Inner Fire, Fortitude, Divine Spirit): never drops Shadowform while an enemy player is near or a PvP
// fight runs (PriestEnemyPlayerNear) - the buff waits instead.
class CastRemoveShadowformForBuffAction : public CastRemoveShadowformAction
{
public:
    CastRemoveShadowformForBuffAction(PlayerbotAI* botAI) : CastRemoveShadowformAction(botAI) {}

    std::string const getName() override { return "remove shadowform for buff"; }
    bool isUseful() override;
};

// Dispersion (47585) carries SPELL_ATTR5_ALLOW_WHILE_STUNNED | ALLOW_WHILE_FLEEING: keep it usable under stun/fear.
class CastDispersionAction : public CastBuffUsableWhileControlledAction
{
public:
    CastDispersionAction(PlayerbotAI* botAI) : CastBuffUsableWhileControlledAction(botAI, "dispersion") {}
};

class CastPenanceOnPartyAction : public HealPartyMemberAction
{
public:
    CastPenanceOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "penance", 25.0f, HealingManaEfficiency::HIGH)
    {
    }
};

class CastHymnOfHopeAction : public CastSpellAction
{
public:
    CastHymnOfHopeAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "hymn of hope") {}

    virtual std::string const GetTargetName() { return "self target"; }
};

class CastDivineHymnAction : public CastSpellAction
{
public:
    CastDivineHymnAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "divine hymn") {}

    virtual std::string const GetTargetName() { return "self target"; }
};

class CastShadowfiendAction : public CastSpellAction
{
public:
    CastShadowfiendAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "shadowfiend") {}

    virtual std::string const GetTargetName() { return "current target"; }
};

class CastPowerWordShieldOnAlmostFullHealthBelowAction : public HealPartyMemberAction
{
public:
    CastPowerWordShieldOnAlmostFullHealthBelowAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "power word: shield", 15.0f, HealingManaEfficiency::HIGH)
    {
    }

    bool isUseful() override;
    Unit* GetTarget() override;
};

class CastPowerWordShieldOnNotFullAction : public HealPartyMemberAction
{
public:
    CastPowerWordShieldOnNotFullAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "power word: shield", 5.0f, HealingManaEfficiency::HIGH)
    {
    }

    bool isUseful() override;
    Unit* GetTarget() override;
};

class CastFearWardOnMainTankAction : public BuffOnMainTankAction
{
public:
    CastFearWardOnMainTankAction(PlayerbotAI* botAI) : BuffOnMainTankAction(botAI, "fear ward") {}
};

class CastMindSearAction : public CastSpellAction
{
public:
    CastMindSearAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "mind sear") {}

    ActionThreatType getThreatType() override { return ActionThreatType::Aoe; }
};

class CastGuardianSpiritOnPartyAction : public HealPartyMemberAction
{
public:
    CastGuardianSpiritOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "guardian spirit", 40.0f, HealingManaEfficiency::MEDIUM)
    {
    }
};

// ---- PvP actions (targets come from the PvP finders in PriestTriggers.h) ----

// Power Word: Shield on the group member enemy players are attacking.
class CastPowerWordShieldOnPressuredAction : public CastSpellAction
{
public:
    CastPowerWordShieldOnPressuredAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "power word: shield") {}

    std::string const getName() override { return "power word: shield on pressured"; }
    Unit* GetTarget() override;
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

// Psychic Scream around the priest (the stock "psychic scream" action needs a current target in range).
class CastPsychicScreamPeelAction : public CastSpellAction
{
public:
    CastPsychicScreamPeelAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "psychic scream") {}

    std::string const getName() override { return "psychic scream peel"; }
    std::string const GetTargetName() override { return "self target"; }
};

BUFF_ACTION(CastFearWardAction, "fear ward");

// Dispel Magic on an enemy player carrying a high-value magic buff. v54 (PvP, not legacy): remembers the buff it went
// for and backs off from it on that target (PvpOffensiveDispel.h).
class CastDispelMagicOnEnemyAction : public CastSpellAction
{
public:
    CastDispelMagicOnEnemyAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "dispel magic") {}

    std::string const getName() override { return "dispel magic on enemy"; }
    Unit* GetTarget() override;
    bool Execute(Event event) override;

private:
    ai::pvp::OffensiveDispelMemory memory;
};

// Mass Dispel on the spot of an enemy player in Divine Shield / Ice Block. Cast at the position: the can-cast check
// against the immune unit itself would always fail.
class CastMassDispelOnImmuneAction : public CastSpellAction
{
public:
    CastMassDispelOnImmuneAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "mass dispel") {}

    std::string const getName() override { return "mass dispel on immune"; }
    Unit* GetTarget() override;
    bool isUseful() override;
    bool isPossible() override;
    bool Execute(Event event) override;
};

// Shadow: Psychic Horror on the enemy player in melee on the priest.
class CastPsychicHorrorOnMeleeAction : public CastSpellAction
{
public:
    CastPsychicHorrorOnMeleeAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "psychic horror") {}

    std::string const getName() override { return "psychic horror on melee"; }
    Unit* GetTarget() override;
};

// PvP: Power Infusion on the caster partner bursting a low enemy player (FindPvpPowerInfusionTarget).
class CastPowerInfusionOnPvpPartnerAction : public CastSpellAction
{
public:
    CastPowerInfusionOnPvpPartnerAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "power infusion") {}

    std::string const getName() override { return "power infusion on pvp partner"; }
    Unit* GetTarget() override;
};

// ---- v47 Icy Veins audit, Shadow (targets from the finders in PriestTriggers.h) ----

// Flash Heal on the critical member no healer of ours can save ("remove shadowform" runs first in the same node).
class CastFlashHealOnPvpCriticalAction : public CastSpellAction
{
public:
    CastFlashHealOnPvpCriticalAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "flash heal") {}

    std::string const getName() override { return "flash heal on pvp critical"; }
    Unit* GetTarget() override;
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

// Shadow Word: Death right before a breakable control lands on the priest. A Mind Flay / Mind Sear channel is dropped
// for it (the generic can-cast check refuses any cast while channeling).
class CastShadowWordDeathCcBreakAction : public CastSpellAction
{
public:
    CastShadowWordDeathCcBreakAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "shadow word: death") {}

    std::string const getName() override { return "shadow word: death cc break"; }
    Unit* GetTarget() override;
    bool isPossible() override;
    bool Execute(Event event) override;
};

// Fade on the priest itself (the stock "fade" action is a group threat drop that never runs against players).
class CastFadeSnareAction : public CastSpellAction
{
public:
    CastFadeSnareAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "fade") {}

    std::string const getName() override { return "fade snare"; }
    std::string const GetTargetName() override { return "self target"; }
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

#endif

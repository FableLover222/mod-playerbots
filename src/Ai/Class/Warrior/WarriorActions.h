/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_WARRIORACTIONS_H
#define PLAYERBOTS_WARRIORACTIONS_H

#include "AiObject.h"
#include "GenericSpellActions.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "ReachTargetActions.h"
#include "UseItemAction.h"

// stances
BUFF_ACTION(CastBattleStanceAction, "battle stance");
BUFF_ACTION(CastDefensiveStanceAction, "defensive stance");
BUFF_ACTION(CastBerserkerStanceAction, "berserker stance");

// shouts
BUFF_ACTION(CastBattleShoutAction, "battle shout");
MELEE_ACTION_U(CastBattleShoutTauntAction, "battle shout", CastSpellAction::isUseful());  // useful to rebuff
// DEBUFF_ACTION_R(CastDemoralizingShoutAction, "demoralizing shout", 8.0f);                 // low range debuff

class CastDemoralizingShoutAction : public CastMeleeDebuffSpellAction
{
public:
    CastDemoralizingShoutAction(PlayerbotAI* botAI) : CastMeleeDebuffSpellAction(botAI, "demoralizing shout") {}
};

class CastDemoralizingShoutWithoutLifeTimeCheckAction : public CastMeleeDebuffSpellAction
{
public:
    CastDemoralizingShoutWithoutLifeTimeCheckAction(PlayerbotAI* botAI)
        : CastMeleeDebuffSpellAction(botAI, "demoralizing shout", false, 0.0f)
    {
    }
};

MELEE_ACTION(CastChallengingShoutAction, "challenging shout");
DEBUFF_ACTION_R(CastIntimidatingShoutAction, "intimidating shout", 8.0f);
// shouts 2.4.3
BUFF_ACTION(CastCommandingShoutAction, "commanding shout");

// arms
MELEE_ACTION(CastHeroicStrikeAction, "heroic strike");
REACH_ACTION(CastChargeAction, "charge", 8.0f);
DEBUFF_CHECKISOWNER_ACTION(CastRendAction, "rend");
// DEBUFF_ENEMY_ACTION(CastRendOnAttackerAction, "rend");

class CastRendOnAttackerAction : public CastDebuffSpellOnMeleeAttackerAction
{
public:
    CastRendOnAttackerAction(PlayerbotAI* botAI) : CastDebuffSpellOnMeleeAttackerAction(botAI, "rend") {}
};

MELEE_ACTION(CastThunderClapAction, "thunder clap");
SNARE_ACTION(CastThunderClapSnareAction, "thunder clap");
SNARE_ACTION(CastHamstringAction, "hamstring");
MELEE_ACTION(CastOverpowerAction, "overpower");
MELEE_ACTION(CastMockingBlowAction, "mocking blow");
// BUFF_ACTION(CastRetaliationAction, "retaliation");
// arms 3.3.5
SPELL_ACTION(CastHeroicThrowAction, "heroic throw");
SNARE_ACTION(CastHeroicThrowSnareAction, "heroic throw");
// DEBUFF_ACTION(CastShatteringThrowAction, "shattering throw");

// arms talents
MELEE_ACTION(CastMortalStrikeAction, "mortal strike");
BUFF_ACTION(CastSweepingStrikesAction, "sweeping strikes");
// arms talents 3.3.5
MELEE_ACTION(CastBladestormAction, "bladestorm");

// fury
MELEE_ACTION(CastCleaveAction, "cleave");
MELEE_ACTION(CastExecuteAction, "execute");
REACH_ACTION(CastInterceptAction, "intercept", 8.0f);
ENEMY_HEALER_ACTION(CastInterceptOnEnemyHealerAction, "intercept");
SNARE_ACTION(CastInterceptOnSnareTargetAction, "intercept");
// PvP: never hard-cast Slam (1.5 s cast, Warcraft Tavern Arms guide); an instant Bloodsurge Slam ("slam!") is fine.
class CastSlamAction : public CastMeleeSpellAction
{
public:
    CastSlamAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "slam") {}

    bool isUseful() override;
};
class CastBerserkerRageAction : public CastSpellAction
{
public:
    CastBerserkerRageAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "berserker rage") {}

    std::string const GetTargetName() override { return "self target"; }
    bool isPossible() override;
    bool isUseful() override;
};
MELEE_ACTION(CastWhirlwindAction, "whirlwind");
MELEE_ACTION(CastPummelAction, "pummel");
ENEMY_HEALER_ACTION(CastPummelOnEnemyHealerAction, "pummel");
// fury 2.4.3
MELEE_ACTION(CastVictoryRushAction, "victory rush");
// fury 3.3.5
BUFF_ACTION(CastEnragedRegenerationAction, "enraged regeneration");
BUFF_ACTION(CastHeroicFuryAction, "heroic fury");

// fury talents
BUFF_ACTION(CastDeathWishAction, "death wish");
BUFF_ACTION(CastRecklessnessAction, "recklessness");
MELEE_ACTION(CastBloodthirstAction, "bloodthirst");
DEBUFF_ACTION_R(CastPiercingHowlAction, "piercing howl", 8.0f);
// fury talents 2.4.3
BUFF_ACTION(CastRampageAction, "rampage");

// protection
MELEE_ACTION_U(CastTauntAction, "taunt", GetTarget() && GetTarget()->GetTarget() != bot->GetGUID());
SNARE_ACTION(CastTauntOnSnareTargetAction, "taunt");
BUFF_ACTION(CastBloodrageAction, "bloodrage");
MELEE_ACTION(CastShieldBashAction, "shield bash");
ENEMY_HEALER_ACTION(CastShieldBashOnEnemyHealerAction, "shield bash");
MELEE_ACTION(CastRevengeAction, "revenge");
BUFF_ACTION(CastShieldBlockAction, "shield block");
DEBUFF_ACTION_U(CastDisarmAction, "disarm",
                GetTarget() && GetTarget()->IsPlayer() ? !PlayerbotAI::IsRanged((Player*)GetTarget())
                                                       : CastDebuffSpellAction::isUseful());
DEBUFF_ENEMY_ACTION(CastDisarmOnAttackerAction, "disarm");
BUFF_ACTION(CastShieldWallAction, "shield wall");
// protection 2.4.3
PROTECT_ACTION(CastInterveneAction, "intervene");
BUFF_ACTION(CastSpellReflectionAction, "spell reflection");

// protection talents
BUFF_ACTION(CastLastStandAction, "last stand");
MELEE_ACTION(CastShieldSlamAction, "shield slam");
MELEE_ACTION(CastConcussionBlowAction, "concussion blow");
// protection talents 2.4.3
MELEE_ACTION(CastDevastateAction, "devastate");
// protection talents 3.3.5
DEBUFF_ACTION_R(CastShockwaveAction, "shockwave", 8.0f);
SNARE_ACTION(CastShockwaveSnareAction, "shockwave");

class CastSunderArmorAction : public CastDebuffSpellAction
{
public:
    CastSunderArmorAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "sunder armor")
    {
        range = ATTACK_DISTANCE;
    }

    bool isUseful() override;
};

class CastVigilanceAction : public CastBuffSpellAction
{
public:
    CastVigilanceAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "vigilance") {}

    Unit* GetTarget() override;
};

class CastRetaliationAction : public CastBuffSpellAction
{
public:
    CastRetaliationAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "retaliation") {}

    bool isUseful() override;
};

class CastShatteringThrowAction : public CastSpellAction
{
public:
    CastShatteringThrowAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "shattering throw") {}

    bool Execute(Event event) override;
    bool isUseful() override;
    bool isPossible() override;
    Unit* GetTarget() override;
};

// ---- PvP ----

// A stance-locked ability used in PvP from any stance: castability is checked without the stance (the core's cast
// check fails in the wrong stance, which kept a stance prerequisite from ever running), and the stance is the
// prerequisite. Afterwards the spec's own stance trigger switches back (Battle for Arms, Berserker for Fury).
class CastPvpStanceSpellAction : public CastSpellAction
{
public:
    CastPvpStanceSpellAction(PlayerbotAI* botAI, std::string const spell, std::string const name,
                             std::string const stance, float minRange = 0.0f, float maxRange = 0.0f)
        : CastSpellAction(botAI, spell), actionName(name), stance(stance), minRange(minRange), maxRange(maxRange)
    {
    }

    std::string const getName() override { return actionName; }
    bool isUseful() override;
    bool isPossible() override;
    std::vector<NextAction> getPrerequisites() override;

protected:
    std::string actionName;
    std::string stance;
    float minRange;
    float maxRange;
};

class CastPvpPummelAction : public CastPvpStanceSpellAction
{
public:
    CastPvpPummelAction(PlayerbotAI* botAI)
        : CastPvpStanceSpellAction(botAI, "pummel", "pvp pummel", "berserker stance") {}
};

class CastPvpPummelOnEnemyHealerAction : public CastPvpStanceSpellAction
{
public:
    CastPvpPummelOnEnemyHealerAction(PlayerbotAI* botAI)
        : CastPvpStanceSpellAction(botAI, "pummel", "pvp pummel on enemy healer", "berserker stance") {}

    Value<Unit*>* GetTargetValue() override;
};

class CastPvpInterceptAction : public CastPvpStanceSpellAction
{
public:
    CastPvpInterceptAction(PlayerbotAI* botAI)
        : CastPvpStanceSpellAction(botAI, "intercept", "pvp intercept", "berserker stance", 8.0f, 25.0f) {}
};

class CastPvpDisarmAction : public CastPvpStanceSpellAction
{
public:
    CastPvpDisarmAction(PlayerbotAI* botAI)
        : CastPvpStanceSpellAction(botAI, "disarm", "pvp disarm", "defensive stance") {}
};

// Hamstring on the current player target (the stock "hamstring" node aims at the "snare target", which only finds
// fleeing or chasing creatures, never a kiting player).
class CastPvpHamstringAction : public CastMeleeSpellAction
{
public:
    CastPvpHamstringAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "hamstring") {}

    std::string const getName() override { return "pvp hamstring"; }
};

// ---- PvP round 2 ----

// Intimidating Shout on the enemy player peeled off a partner (FindIntimidatingShoutPeelTarget), not the kill target.
class CastIntimidatingShoutPeelAction : public CastSpellAction
{
public:
    CastIntimidatingShoutPeelAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "intimidating shout") {}

    std::string const getName() override { return "intimidating shout on peel"; }
    Unit* GetTarget() override;
    bool isUseful() override;
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

// An enemy just stealthed / Vanished next to the bot: the self-centred AoE FindAntiStealthAoe picks (WarriorTriggers.h).
class CastPvpAntiStealthAoeAction : public Action
{
public:
    CastPvpAntiStealthAoeAction(PlayerbotAI* botAI) : Action(botAI, "pvp anti stealth aoe") {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

// Piercing Howl is a self-centred area slow: cast on the bot, whoever the current target is or wherever it stands.
class CastPvpPiercingHowlAction : public CastSpellAction
{
public:
    CastPvpPiercingHowlAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "piercing howl") {}

    std::string const getName() override { return "pvp piercing howl"; }
    std::string const GetTargetName() override { return "self target"; }
    ActionThreatType getThreatType() override { return ActionThreatType::Aoe; }
};

// ---- Arms PvP round 4 ----

// Rend on the current target without the group-DPS life-time estimate (meaningless on a player being healed).
class CastPvpRendAction : public CastDebuffSpellAction
{
public:
    CastPvpRendAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "rend", true, 0.0f) { range = ATTACK_DISTANCE; }

    std::string const getName() override { return "pvp rend"; }
};

// ---- Arms PvP round 5 (owner's Arms PvP rotation) ----

// Disarm (Defensive Stance as the prerequisite) on the enemy melee player bursting next to the bot
// (FindPvpDisarmBurstTarget); Battle Stance comes back through the "battle stance" trigger.
class CastPvpDisarmBurstAction : public CastPvpStanceSpellAction
{
public:
    CastPvpDisarmBurstAction(PlayerbotAI* botAI)
        : CastPvpStanceSpellAction(botAI, "disarm", "pvp disarm burst", "defensive stance") {}

    Unit* GetTarget() override;
};

// Intimidating Shout as a self-peel under 40% health (FindPvpIntimidatingShoutSelfTarget).
class CastPvpIntimidatingShoutSelfAction : public CastSpellAction
{
public:
    CastPvpIntimidatingShoutSelfAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "intimidating shout") {}

    std::string const getName() override { return "pvp intimidating shout self"; }
    Unit* GetTarget() override;
    bool isUseful() override;
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
};

// Drink the healing potion FindPvpHealingPotion picks (ready, allowed in this arena); the stock "healing potion"
// action takes the first potion in the bags whatever its cooldown.
class UsePvpHealingPotionAction : public UseItemAction
{
public:
    UsePvpHealingPotionAction(PlayerbotAI* botAI) : UseItemAction(botAI, "pvp healing potion") {}

    bool Execute(Event event) override;
    bool isPossible() override;
    bool isUseful() override;
};

#endif

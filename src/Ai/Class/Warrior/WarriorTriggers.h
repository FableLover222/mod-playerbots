/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_WARRIORTRIGGERS_H
#define PLAYERBOTS_WARRIORTRIGGERS_H

#include "GenericTriggers.h"
#include "PlayerbotAI.h"

class BattleShoutTrigger : public BuffTrigger
{
public:
    BattleShoutTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "battle shout") {}
    bool IsActive() override;
};

BUFF_TRIGGER(BattleStanceTrigger, "battle stance");
BUFF_TRIGGER(DefensiveStanceTrigger, "defensive stance");
BUFF_TRIGGER(BerserkerStanceTrigger, "berserker stance");
BUFF_TRIGGER(ShieldBlockTrigger, "shield block");
BUFF_TRIGGER(CommandingShoutTrigger, "commanding shout");
DEBUFF_TRIGGER(DisarmDebuffTrigger, "disarm");
DEBUFF_TRIGGER(SunderArmorDebuffTrigger, "sunder armor");
DEBUFF_TRIGGER(MortalStrikeDebuffTrigger, "mortal strike");
// DEBUFF_ENEMY_TRIGGER(RendDebuffOnAttackerTrigger, "rend");

class RendDebuffOnAttackerTrigger : public DebuffOnMeleeAttackerTrigger
{
public:
    RendDebuffOnAttackerTrigger(PlayerbotAI* botAI) : DebuffOnMeleeAttackerTrigger(botAI, "rend") {}
};

CAN_CAST_TRIGGER(RevengeAvailableTrigger, "revenge");
CAN_CAST_TRIGGER(OverpowerAvailableTrigger, "overpower");
BUFF_TRIGGER(RampageAvailableTrigger, "rampage");
BUFF_TRIGGER_A(BloodrageBuffTrigger, "bloodrage");
CAN_CAST_TRIGGER(VictoryRushTrigger, "victory rush");
HAS_AURA_TRIGGER(SwordAndBoardTrigger, "sword and board");
SNARE_TRIGGER(ConcussionBlowTrigger, "concussion blow");
SNARE_TRIGGER(HamstringTrigger, "hamstring");
SNARE_TRIGGER(MockingBlowTrigger, "mocking blow");
SNARE_TRIGGER(ThunderClapSnareTrigger, "thunder clap");
DEBUFF_TRIGGER(ThunderClapTrigger, "thunder clap");
SNARE_TRIGGER(TauntSnareTrigger, "taunt");
SNARE_TRIGGER(InterceptSnareTrigger, "intercept");
CD_TRIGGER(InterceptCanCastTrigger, "intercept");
SNARE_TRIGGER(ShockwaveSnareTrigger, "shockwave");
DEBUFF_TRIGGER(ShockwaveTrigger, "shockwave");
BOOST_TRIGGER(DeathWishTrigger, "death wish");
BOOST_TRIGGER(RecklessnessTrigger, "recklessness");
BUFF_TRIGGER(BloodthirstBuffTrigger, "bloodthirst");
BUFF_TRIGGER(WhirlwindTrigger, "whirlwind");
BUFF_TRIGGER(BerserkerRageBuffTrigger, "berserker rage");
INTERRUPT_HEALER_TRIGGER(ShieldBashInterruptEnemyHealerSpellTrigger, "shield bash");
INTERRUPT_TRIGGER(ShieldBashInterruptSpellTrigger, "shield bash");
INTERRUPT_HEALER_TRIGGER(PummelInterruptEnemyHealerSpellTrigger, "pummel");
INTERRUPT_TRIGGER(PummelInterruptSpellTrigger, "pummel");
INTERRUPT_HEALER_TRIGGER(InterceptInterruptEnemyHealerSpellTrigger, "intercept");
INTERRUPT_TRIGGER(InterceptInterruptSpellTrigger, "intercept");
DEFLECT_TRIGGER(SpellReflectionTrigger, "spell reflection");
// PvP: a Sudden Death Execute waits behind a ready Mortal Strike (the healing debuff matters more); PvE unchanged.
HAS_AURA_TRIGGER_A(SuddenDeathTrigger, "sudden death");
HAS_AURA_TRIGGER(SlamInstantTrigger, "slam!");
HAS_AURA_TRIGGER(TasteForBloodTrigger, "taste for blood");

class RendDebuffTrigger : public DebuffTrigger
{
public:
    RendDebuffTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "rend", 1, true) {}
};

class VigilanceTrigger : public BuffTrigger
{
public:
    VigilanceTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "vigilance", 5 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class ShatteringThrowTrigger : public Trigger
{
public:
    ShatteringThrowTrigger(PlayerbotAI* botAI) : Trigger(botAI, "shattering throw trigger") {}

    bool IsActive() override;
};

// ---- PvP: every trigger below is gated by ai::pvp::IsInPvpCombat, PvE rotations are unchanged ----

// Arms: interrupt the current target. Pummel needs Berserker Stance, the action dances there and back. Arms lives in
// Battle Stance in PvP, so the swap (and its rage loss) is only taken for a healer-spec player casting a heal with
// enough cast time left for swap + Pummel to land; already in Berserker Stance, any interruptible cast qualifies.
class PvpPummelTrigger : public Trigger
{
public:
    PvpPummelTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp pummel") {}

    bool IsActive() override;
};

// Arms: Pummel the enemy healer in melee reach while it casts a heal.
class PvpPummelOnEnemyHealerTrigger : public Trigger
{
public:
    PvpPummelOnEnemyHealerTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp pummel on enemy healer") {}

    bool IsActive() override;
};

// Arms: Intercept a player target 8-25 yd away (Charge is out-of-combat only), leashed to our healer.
class PvpInterceptTrigger : public Trigger
{
public:
    PvpInterceptTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp intercept") {}

    bool IsActive() override;
};

// Player target in melee reach without any movement slow: keep Hamstring on it.
class PvpHamstringTrigger : public Trigger
{
public:
    PvpHamstringTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp hamstring") {}

    bool IsActive() override;
};

// Weapon-melee player target hitting us or a hurt group member: Disarm it (Defensive Stance, the action dances).
class PvpDisarmTrigger : public Trigger
{
public:
    PvpDisarmTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp disarm") {}

    bool IsActive() override;
};

// ---- PvP round 2 (all gated by ai::pvp::IsInPvpCombat) ----

// Peel: the enemy player meleeing our healer or a hurt partner within Intimidating Shout reach of the bot (not the
// bot's own kill target, which it keeps hitting), fear DR permitting. nullptr when there is nothing to peel.
Unit* FindIntimidatingShoutPeelTarget(PlayerbotAI* botAI);

class PvpIntimidatingShoutPeelTrigger : public Trigger
{
public:
    PvpIntimidatingShoutPeelTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp intimidating shout peel") {}

    bool IsActive() override { return FindIntimidatingShoutPeelTarget(botAI) != nullptr; }
};

// Two or more unslowed enemy players around the bot: Piercing Howl slows them all.
class PvpPiercingHowlTrigger : public Trigger
{
public:
    PvpPiercingHowlTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp piercing howl") {}

    bool IsActive() override;
};

// Shield equipped (Battle/Defensive Stance) and an enemy magic cast at the bot about to land: Spell Reflection.
class PvpSpellReflectionTrigger : public Trigger
{
public:
    PvpSpellReflectionTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp spell reflection") {}

    bool IsActive() override;
};

// class SlamTrigger : public HasAuraTrigger
// {
// public:
//     SlamTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "slam!") {}
// };

#endif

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
// Mortal Strike is the Arms main attack: on cooldown, not only when its 10 s healing debuff is gone (that cast it
// ~2/min with a 6 s cooldown).
class MortalStrikeDebuffTrigger : public SpellCanBeCastTrigger
{
public:
    MortalStrikeDebuffTrigger(PlayerbotAI* botAI) : SpellCanBeCastTrigger(botAI, "mortal strike") {}
};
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
// Bloodthirst is the Fury main attack: on cooldown, not only when its self-heal buff is gone.
class BloodthirstBuffTrigger : public SpellCanBeCastTrigger
{
public:
    BloodthirstBuffTrigger(PlayerbotAI* botAI) : SpellCanBeCastTrigger(botAI, "bloodthirst") {}
};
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

// Owner request 2026-11-14: an enemy player (a rogue's Vanish) went into stealth next to the bot. Returns the AoE to
// pull it out (Piercing Howl, Thunder Clap when the stance allows it, Demoralizing Shout; area spells ignore stealth)
// or 0: last seen <= 3 s ago, last position + 2.5 yd/s since inside the radius, at most 2 tries 1.5 s apart per
// disappearance. Also keeps the per-bot "last seen" memory, so call it every tick. NoteAntiStealthTry counts a try.
uint32 FindAntiStealthAoe(PlayerbotAI* botAI);
void NoteAntiStealthTry(Player* bot);

class PvpAntiStealthAoeTrigger : public Trigger
{
public:
    PvpAntiStealthAoeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp anti stealth aoe") {}

    bool IsActive() override { return FindAntiStealthAoe(botAI) != 0; }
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

// ---- Arms PvP round 4 (Warcraft Tavern guide + bench telemetry). Every trigger below is false outside PvP combat
// and for a legacy-PvP bench bot (PlayerbotAI::IsLegacyPvp), and false whenever its action cannot succeed (spell
// unknown, cooldown, rage, stance, range), so a failing action never holds a high-relevance slot. ----

// Battle Stance and an enemy player target in melee reach without the bot's Rend: keep the bleed up (Taste for Blood
// turns a Rend tick into an Overpower window). Skipped in the execute range, where Execute is the better GCD.
class PvpRendTrigger : public Trigger
{
public:
    PvpRendTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp rend") {}

    bool IsActive() override;
};

// Overpower castable on the current target right now (dodge or Taste for Blood window, Battle Stance, rage).
class PvpOverpowerTrigger : public Trigger
{
public:
    PvpOverpowerTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp overpower") {}

    bool IsActive() override;
};

// Retaliation (Battle Stance, ready): two or more enemy melee players hitting the bot, or one while it is under 60%.
bool PvpRetaliationWanted(PlayerbotAI* botAI);

class PvpRetaliationTrigger : public Trigger
{
public:
    PvpRetaliationTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp retaliation") {}

    bool IsActive() override { return PvpRetaliationWanted(botAI); }
};

// The bot is under fear, sap or incapacitate (Gouge, Repentance...) and every control on it is one Berserker Rage
// breaks (mechanics read from its immunity effects, as the core's cast check does), so the cast goes through.
bool PvpBerserkerRageBreaksControl(PlayerbotAI* botAI);

// The above, and Berserker Rage is known and ready: break it.
class PvpBerserkerRageTrigger : public Trigger
{
public:
    PvpBerserkerRageTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp berserker rage") {}

    bool IsActive() override;
};

// PvP: an enemy player within 30 yd (line of sight) under Divine Shield or Ice Block (or Hand of Protection), when
// Shattering Throw is ready and affordable and the bot is in Battle Stance; nullptr otherwise.
Unit* FindPvpShatteringThrowTarget(PlayerbotAI* botAI);

// ---- Arms PvP round 5 (owner's Arms PvP rotation). Same contract as round 4: false outside PvP combat, for a
// legacy-PvP bench bot, and whenever the action cannot go through. ----

class Item;

// An enemy weapon-melee player in melee reach (current target first) under an offensive burst buff (Recklessness,
// Death Wish, Bladestorm, Avenging Wrath, Shadow Dance, Adrenaline Rush, Killing Spree, Hysteria, Bloodlust /
// Heroism), not disarmed, not controlled, disarm DR open, not immune; Disarm known, ready and affordable with the
// rage kept through the swap to Defensive Stance. nullptr otherwise.
Unit* FindPvpDisarmBurstTarget(PlayerbotAI* botAI);

class PvpDisarmBurstTrigger : public Trigger
{
public:
    PvpDisarmBurstTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp disarm burst") {}

    bool IsActive() override { return FindPvpDisarmBurstTarget(botAI) != nullptr; }
};

// Gap closer: the enemy player target is 10-25 yd away, Charge cannot be cast (cooldown, in combat without
// Juggernaut, not in Battle Stance), Intercept is ready and affordable with the rage kept through the Berserker swap.
class PvpInterceptGapCloserTrigger : public Trigger
{
public:
    PvpInterceptGapCloserTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp intercept gap closer") {}

    bool IsActive() override;
};

// Self-peel: the bot is under 40% health and an enemy player (current target first, else one meleeing the bot) is in
// Intimidating Shout range, uncontrolled, fear DR open, not immune; the shout is ready and affordable.
Unit* FindPvpIntimidatingShoutSelfTarget(PlayerbotAI* botAI);

class PvpIntimidatingShoutLowHealthTrigger : public Trigger
{
public:
    PvpIntimidatingShoutLowHealthTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp intimidating shout low health") {}

    bool IsActive() override { return FindPvpIntimidatingShoutSelfTarget(botAI) != nullptr; }
};

// In combat, rage under 20 and health at least 30% (the stock trigger wants 65%); Bloodrage known and ready.
class PvpBloodrageTrigger : public Trigger
{
public:
    PvpBloodrageTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp bloodrage") {}

    bool IsActive() override;
};

// Dwarf: Stoneform under 50% health in combat (the racials strategy only uses it to cleanse poison/disease/bleed).
class PvpStoneformTrigger : public Trigger
{
public:
    PvpStoneformTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp stoneform") {}

    bool IsActive() override;
};

// A healing potion in the bags the bot can drink right now (item and category cooldown, arena flag); nullptr if none.
Item* FindPvpHealingPotion(PlayerbotAI* botAI);

// Under 30% health in combat with a usable healing potion (the "potions" strategy is not added in arenas and fires
// at 25% behind the healthstone elsewhere).
class PvpHealingPotionTrigger : public Trigger
{
public:
    PvpHealingPotionTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp healing potion") {}

    bool IsActive() override;
};

// class SlamTrigger : public HasAuraTrigger
// {
// public:
//     SlamTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "slam!") {}
// };

#endif

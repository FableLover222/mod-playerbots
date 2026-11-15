/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ROGUETRIGGERS_H
#define PLAYERBOTS_ROGUETRIGGERS_H

#include "GenericTriggers.h"

class PlayerbotAI;

class KickInterruptSpellTrigger : public InterruptSpellTrigger
{
public:
    KickInterruptSpellTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "kick") {}
};

class SliceAndDiceTrigger : public BuffTrigger
{
public:
    SliceAndDiceTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "slice and dice") {}

    // Not on 1 combo point (a 9 s Slice and Dice that ate a finisher ~3.5 times a minute).
    bool IsActive() override;
};

class HungerForBloodTrigger : public BuffTrigger
{
public:
    HungerForBloodTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "hunger for blood") {}

    // Known, and a bleed on the target (AURA_STATE_BLEEDING): without one Hunger for Blood was pushed and IMPOSSIBLE
    // every tick, and never cast in Assassination (no Rupture there).
    bool IsActive() override;
};

class AdrenalineRushTrigger : public BoostTrigger
{
public:
    AdrenalineRushTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "adrenaline rush") {}

    // Known and off cooldown (pushed and IMPOSSIBLE on every tick of the cooldown before).
    bool IsActive() override;
};

class BladeFlurryTrigger : public BoostTrigger
{
public:
    BladeFlurryTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "blade flurry") {}

    // Known and off cooldown.
    bool IsActive() override;
};

class RiposteAvailableTrigger : public SpellCanBeCastTrigger
{
public:
    RiposteAvailableTrigger(PlayerbotAI* botAI) : SpellCanBeCastTrigger(botAI, "riposte") {}
};

class RuptureTrigger : public DebuffTrigger
{
public:
    RuptureTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "rupture", 1, true) {}
};

class ExposeArmorTrigger : public DebuffTrigger
{
public:
    ExposeArmorTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "expose armor") {}
    virtual bool IsActive() override;
};

class KickInterruptEnemyHealerSpellTrigger : public InterruptEnemyHealerTrigger
{
public:
    KickInterruptEnemyHealerSpellTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "kick") {}
};

class InStealthTrigger : public HasAuraTrigger
{
public:
    InStealthTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "stealth") {}
};

class NoStealthTrigger : public HasNoAuraTrigger
{
public:
    NoStealthTrigger(PlayerbotAI* botAI) : HasNoAuraTrigger(botAI, "stealth") {}
};

class UnstealthTrigger : public BuffTrigger
{
public:
    UnstealthTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "stealth", 3) {}

    bool IsActive() override;
};

class StealthTrigger : public Trigger
{
public:
    StealthTrigger(PlayerbotAI* botAI) : Trigger(botAI, "stealth") {}

    bool IsActive() override;
};

class SapTrigger : public HasCcTargetTrigger
{
public:
    SapTrigger(PlayerbotAI* botAI) : HasCcTargetTrigger(botAI, "sap") {}

    bool IsPossible();
};

class SprintTrigger : public BuffTrigger
{
public:
    SprintTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "sprint", 3) {}

    bool IsPossible();
    bool IsActive() override;
};

class MainHandWeaponNoEnchantTrigger : public BuffTrigger
{
public:
    MainHandWeaponNoEnchantTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "main hand", 1) {}
    virtual bool IsActive();
};

class OffHandWeaponNoEnchantTrigger : public BuffTrigger
{
public:
    OffHandWeaponNoEnchantTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "off hand", 1) {}
    virtual bool IsActive();
};

// Old-AI PvP, out of combat: the main hand lacks the PvP poison (PvpMainHandPoison: Wound, Instant vs a rogue /
// hunter) and no enemy player is close enough to catch the 3 s application.
class PvpMainHandPoisonTrigger : public Trigger
{
public:
    PvpMainHandPoisonTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp main hand poison", 3) {}
    bool IsActive() override;
};

class TricksOfTheTradeOnMainTankTrigger : public BuffOnMainTankTrigger
{
public:
    TricksOfTheTradeOnMainTankTrigger(PlayerbotAI* botAI) : BuffOnMainTankTrigger(botAI, "tricks of the trade", true) {}
};

// ---- PvP: every trigger below is gated by ai::pvp::IsInPvpCombat, PvE rotations are unchanged ----

// Stealthed (or Shadow Dance) next to an unstunned player: open with Cheap Shot instead of Garrote/Ambush.
class PvpOpenerTrigger : public Trigger
{
public:
    PvpOpenerTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp opener") {}

    bool IsActive() override;
};

// A player casts a control spell or a cast-time nuke at the bot, or magic DoTs stack on it: Cloak of Shadows.
class PvpCloakOfShadowsTrigger : public Trigger
{
public:
    PvpCloakOfShadowsTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp cloak of shadows") {}

    bool IsActive() override;
};

// Weapon-damage players hitting a hurt bot: Evasion before the low-health fallback.
class PvpEvasionTrigger : public Trigger
{
public:
    PvpEvasionTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp evasion") {}

    bool IsActive() override;
};

// Weapon-damage player target pressing us or a hurt group member: Dismantle it.
class PvpDismantleTrigger : public Trigger
{
public:
    PvpDismantleTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp dismantle") {}

    bool IsActive() override;
};

// Player target 10-25 yd away: Shadowstep onto it.
class PvpShadowstepTrigger : public Trigger
{
public:
    PvpShadowstepTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp shadowstep") {}

    bool IsActive() override;
};

// Subtlety burst: Shadow Dance in melee reach of an unstunned player with energy for Cheap Shot.
class PvpShadowDanceTrigger : public Trigger
{
public:
    PvpShadowDanceTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp shadow dance") {}

    bool IsActive() override;
};

// Two of the cooldowns Preparation resets (Evasion, Sprint, Vanish, Shadowstep) are spent.
class PvpPreparationTrigger : public Trigger
{
public:
    PvpPreparationTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp preparation") {}

    bool IsActive() override;
};

// ---- PvP round 2 (all gated by ai::pvp::IsInPvpCombat) ----

// Subtlety (knows Hemorrhage): Hemorrhage is the combo builder on a player in melee, out of stealth.
class PvpHemorrhageTrigger : public Trigger
{
public:
    PvpHemorrhageTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp hemorrhage") {}

    bool IsActive() override;
};

// 4+ combo points on a player without our Rupture: Rupture a rogue / druid (no restealth) or a still healthy target.
class PvpRuptureTrigger : public Trigger
{
public:
    PvpRuptureTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp rupture") {}

    bool IsActive() override;
};

// Stealthed or in Shadow Dance, no combo points on the player target yet: Premeditation before the opener.
class PvpPremeditationTrigger : public Trigger
{
public:
    PvpPremeditationTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp premeditation") {}

    bool IsActive() override;
};

// Shadow Dance with the player target stunned (our Cheap Shot): Ambush.
class PvpAmbushTrigger : public Trigger
{
public:
    PvpAmbushTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp ambush") {}

    bool IsActive() override;
};

// Defensive Vanish: low and hit by players, or a control cast about to land with Cloak of Shadows on cooldown.
class PvpVanishTrigger : public Trigger
{
public:
    PvpVanishTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp vanish") {}

    bool IsActive() override;
};

// ---- PvP round 3 (arena telemetry v24) -------------------------------------------------------------------------

// Keep Stealth: inside an arena, or in a battleground / PvP combat with an enemy player within 40 yd. The "unstealth"
// trigger (stealthed, moving, no attackers) and the non-combat "often -> unstealth" node otherwise dropped Stealth
// while the rogue walked in, so the "pvp opener" (Cheap Shot from stealth) never fired in 64 bench matches.
bool RogueKeepsStealthForPvp(PlayerbotAI* botAI);
// ---- end PvP round 3 ---------------------------------------------------------------------------------------------

// ---- PvP round 4 (TuanHA routine ideas, WotLK subset; all gated by ai::pvp::IsInPvpCombat) -----------------------

// 5 combo points on a player in melee whose stun DR allows Kidney Shot: stun it, chained onto an expiring stun
// (<= 0.5 s left), never over another control with > 1 s left. Off while mod-bot-tactics' "bt pvp" owns the stuns.
class PvpKidneyShotTrigger : public Trigger
{
public:
    PvpKidneyShotTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp kidney shot") {}

    bool IsActive() override;
};

// Gouge target (FindRogueGougeTarget): an enemy player in melee casting while Kick is on cooldown, or one beating on a
// group member under 40% health that is not the rogue's current target (the Gouge holds while the rogue hits on).
Unit* FindRogueGougeTarget(PlayerbotAI* botAI);

class PvpGougeTrigger : public Trigger
{
public:
    PvpGougeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp gouge") {}

    bool IsActive() override { return FindRogueGougeTarget(botAI) != nullptr; }
};
// ---- end PvP round 4 ---------------------------------------------------------------------------------------------

// ---- PvE rotation (2026-11-11). Every trigger below is off in PvP combat (ai::pvp::IsInPvpCombat) and on players:
// the PvP rotation keeps its own triggers. All need a creature target in melee reach and the spell known and ready.

// Combat: Killing Spree on cooldown; not on a dying target, not during Adrenaline Rush (two energy cooldowns), not
// near a crowd-controlled mob (it jumps to every enemy within 10 yd) and not with the energy near the cap.
class RoguePveKillingSpreeTrigger : public Trigger
{
public:
    RoguePveKillingSpreeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pve killing spree") {}
    bool IsActive() override;
};

// Combat: Adrenaline Rush on cooldown in a boss fight (dungeon / raid boss or a big elite), not during Killing Spree
// and not near the energy cap.
class RoguePveAdrenalineRushTrigger : public Trigger
{
public:
    RoguePveAdrenalineRushTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pve adrenaline rush") {}
    bool IsActive() override;
};

// Combat: Blade Flurry (+20% attack speed in 3.3.5) on cooldown in a boss fight or with a second enemy in reach; never
// near a crowd-controlled mob (the extra hits break it).
class RoguePveBladeFlurryTrigger : public Trigger
{
public:
    RoguePveBladeFlurryTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pve blade flurry") {}
    bool IsActive() override;
};

// Assassination: 4+ combo points and no Rupture of ours on a target that lives 12+ s: Rupture (damage, and the bleed
// Hunger for Blood needs).
class RoguePveRuptureTrigger : public Trigger
{
public:
    RoguePveRuptureTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pve rupture") {}
    bool IsActive() override;
};

// Subtlety: Shadow Dance on cooldown with energy for Ambush, on a target that lives 8+ s.
class RoguePveShadowDanceTrigger : public Trigger
{
public:
    RoguePveShadowDanceTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pve shadow dance") {}
    bool IsActive() override;
};

// Subtlety: inside Shadow Dance with energy for Ambush: Ambush is the builder.
class RoguePveShadowDanceAmbushTrigger : public Trigger
{
public:
    RoguePveShadowDanceAmbushTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pve shadow dance ambush") {}
    bool IsActive() override;
};

// Subtlety: no Hemorrhage debuff on a target that lives 8+ s: Hemorrhage above the Backstab builder.
class RoguePveHemorrhageTrigger : public Trigger
{
public:
    RoguePveHemorrhageTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pve hemorrhage") {}
    bool IsActive() override;
};
// ---- end PvE rotation --------------------------------------------------------------------------------------------

#endif

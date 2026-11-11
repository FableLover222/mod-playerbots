/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_DKTRIGGERS_H
#define PLAYERBOTS_DKTRIGGERS_H

#include "GenericTriggers.h"

class PlayerbotAI;

BUFF_TRIGGER(HornOfWinterTrigger, "horn of winter");
BUFF_TRIGGER(BoneShieldTrigger, "bone shield");
BUFF_TRIGGER(ImprovedIcyTalonsTrigger, "improved icy talons");
// DEBUFF_CHECKISOWNER_TRIGGER(PlagueStrikeDebuffTrigger, "blood plague");
class PlagueStrikeDebuffTrigger : public DebuffTrigger
{
public:
    PlagueStrikeDebuffTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "blood plague", 1, true, .0f) {}
};

class PlagueStrike3sDebuffTrigger : public DebuffTrigger
{
public:
    PlagueStrike3sDebuffTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "blood plague", 1, true, .0f, 3000) {}
};

// DEBUFF_CHECKISOWNER_TRIGGER(IcyTouchDebuffTrigger, "frost fever");
class IcyTouchDebuffTrigger : public DebuffTrigger
{
public:
    IcyTouchDebuffTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "frost fever", 1, true, .0f) {}
};

class IcyTouch3sDebuffTrigger : public DebuffTrigger
{
public:
    IcyTouch3sDebuffTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "frost fever", 1, true, .0f, 3000) {}
};

BUFF_TRIGGER(UnbreakableArmorTrigger, "unbreakable armor");
class PlagueStrikeDebuffOnAttackerTrigger : public DebuffOnMeleeAttackerTrigger
{
public:
    PlagueStrikeDebuffOnAttackerTrigger(PlayerbotAI* botAI)
        : DebuffOnMeleeAttackerTrigger(botAI, "blood plague", true, .0f)
    {
    }
};

class IcyTouchDebuffOnAttackerTrigger : public DebuffOnMeleeAttackerTrigger
{
public:
    IcyTouchDebuffOnAttackerTrigger(PlayerbotAI* botAI) : DebuffOnMeleeAttackerTrigger(botAI, "frost fever", true, .0f)
    {
    }
};

class DKPresenceTrigger : public BuffTrigger
{
public:
    DKPresenceTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "blood presence") {}

    bool IsActive() override;
};

class BloodTapTrigger : public BuffTrigger
{
public:
    BloodTapTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "blood tap") {}
};

class RaiseDeadTrigger : public BuffTrigger
{
public:
    RaiseDeadTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "raise dead") {}
};

class RuneStrikeTrigger : public SpellCanBeCastTrigger
{
public:
    RuneStrikeTrigger(PlayerbotAI* botAI) : SpellCanBeCastTrigger(botAI, "rune strike") {}
};

class DeathCoilTrigger : public SpellCanBeCastTrigger
{
public:
    DeathCoilTrigger(PlayerbotAI* botAI) : SpellCanBeCastTrigger(botAI, "death coil") {}
};

class PestilenceGlyphTrigger : public SpellTrigger
{
public:
    PestilenceGlyphTrigger(PlayerbotAI* botAI) : SpellTrigger(botAI, "pestilence") {}
    virtual bool IsActive() override;
};

class BloodStrikeTrigger : public DebuffTrigger
{
public:
    BloodStrikeTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "blood strike", 1, true) {}
};

class HowlingBlastTrigger : public DebuffTrigger
{
public:
    HowlingBlastTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "howling blast", 1, true) {}
};

class MindFreezeInterruptSpellTrigger : public InterruptSpellTrigger
{
public:
    MindFreezeInterruptSpellTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "mind freeze") {}
};

class StrangulateInterruptSpellTrigger : public InterruptSpellTrigger
{
public:
    StrangulateInterruptSpellTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "strangulate") {}
};

class KillingMachineTrigger : public BoostTrigger
{
public:
    KillingMachineTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "killing machine") {}
};

class MindFreezeOnEnemyHealerTrigger : public InterruptEnemyHealerTrigger
{
public:
    MindFreezeOnEnemyHealerTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "mind freeze") {}
};

class ChainsOfIceSnareTrigger : public SnareTargetTrigger
{
public:
    ChainsOfIceSnareTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "chains of ice") {}
};

// In PvP the 2-minute silence waits for a kill window on the current target.
class StrangulateOnEnemyHealerTrigger : public InterruptEnemyHealerTrigger
{
public:
    StrangulateOnEnemyHealerTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "strangulate") {}

    bool IsActive() override;
};

// An enemy casts a harmful magic spell at the DK, or magic DoTs stack up (PvP, or below medium health in PvE).
class AntiMagicShellTrigger : public Trigger
{
public:
    AntiMagicShellTrigger(PlayerbotAI* botAI) : Trigger(botAI, "anti magic shell") {}

    bool IsActive() override;
};

class IceboundFortitudeStunnedTrigger : public Trigger
{
public:
    IceboundFortitudeStunnedTrigger(PlayerbotAI* botAI) : Trigger(botAI, "icebound fortitude stunned") {}

    bool IsActive() override;
};

// An enemy casts a fear, charm or sleep at the DK.
class LichborneIncomingCcTrigger : public Trigger
{
public:
    LichborneIncomingCcTrigger(PlayerbotAI* botAI) : Trigger(botAI, "lichborne incoming cc") {}

    bool IsActive() override;
};

// PvP: low health with enough runic power for the Lichborne + Death Coil self-heal.
class LichborneLowHealthTrigger : public Trigger
{
public:
    LichborneLowHealthTrigger(PlayerbotAI* botAI) : Trigger(botAI, "lichborne low health") {}

    bool IsActive() override;
};

class LichborneHealTrigger : public Trigger
{
public:
    LichborneHealTrigger(PlayerbotAI* botAI) : Trigger(botAI, "lichborne heal") {}

    bool IsActive() override;
};

constexpr uint32 SPELL_GHOUL_GNAW = 47481;

// Target for the ghoul's Gnaw: a caster within its reach, or in PvP a low player kill target. Null when the ghoul
// cannot Gnaw now.
Unit* FindGnawTarget(PlayerbotAI* botAI);

class GnawTrigger : public Trigger
{
public:
    GnawTrigger(PlayerbotAI* botAI) : Trigger(botAI, "gnaw") {}

    bool IsActive() override;
};

// ---- PvP round 4 (IsInPvpCombat, never for legacy bots) ----
// The bot's ghoul (permanent pet or Raise Dead guardian: the minion that knows Gnaw), alive; nullptr otherwise.
Creature* FindPvpGhoul(Player* bot);
// Where the ghoul should be: the enemy healer (closest to it, within 40 yd of the DK), else the DK's kill target.
Unit* FindGhoulPvpTarget(PlayerbotAI* botAI);

// The ghoul's victim differs from FindGhoulPvpTarget: retarget it (rate-limited in the action).
class GhoulTargetPvpTrigger : public Trigger
{
public:
    GhoulTargetPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp ghoul target") {}

    bool IsActive() override;
};

// PvP: the player kill target runs or casts out of melee reach.
class DeathGripKillTargetTrigger : public Trigger
{
public:
    DeathGripKillTargetTrigger(PlayerbotAI* botAI) : Trigger(botAI, "death grip kill target") {}

    bool IsActive() override;
};

class HighBloodRuneTrigger : public Trigger
{
public:
    HighBloodRuneTrigger(PlayerbotAI* botAI) : Trigger(botAI, "high blood rune") {}
    bool IsActive() override;
};

class HighFrostRuneTrigger : public Trigger
{
public:
    HighFrostRuneTrigger(PlayerbotAI* botAI) : Trigger(botAI, "high frost rune") {}
    bool IsActive() override;
};

class HighUnholyRuneTrigger : public Trigger
{
public:
    HighUnholyRuneTrigger(PlayerbotAI* botAI) : Trigger(botAI, "high unholy rune") {}
    bool IsActive() override;
};

class NoRuneTrigger : public Trigger
{
public:
    NoRuneTrigger(PlayerbotAI* botAI) : Trigger(botAI, "no rune") {}
    bool IsActive() override;
};

class FreezingFogTrigger : public HasAuraTrigger
{
public:
    FreezingFogTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "freezing fog") {}
};

class DesolationTrigger : public BuffTrigger
{
public:
    DesolationTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "desolation", 1, false, true, 10000) {}
    bool IsActive() override;
};

class DeathAndDecayCooldownTrigger : public SpellCooldownTrigger
{
public:
    DeathAndDecayCooldownTrigger(PlayerbotAI* botAI) : SpellCooldownTrigger(botAI, "death and decay") {}
    bool IsActive() override;
};

class ArmyOfTheDeadTrigger : public BoostTrigger
{
public:
    ArmyOfTheDeadTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "army of the dead") {}
};

class HysteriaNoCooldownTrigger : public SpellNoCooldownTrigger
{
public:
    HysteriaNoCooldownTrigger(PlayerbotAI* botAI) : SpellNoCooldownTrigger(botAI, "hysteria") {}
};


// ---- PvP (all gated by ai::pvp::IsInPvpCombat) ----

// Killing Machine proc (51124, not the passive talent): the next Frost Strike / Icy Touch / Howling Blast crits.
class KillingMachineProcTrigger : public Trigger
{
public:
    KillingMachineProcTrigger(PlayerbotAI* botAI) : Trigger(botAI, "killing machine proc") {}

    bool IsActive() override;
};

// The player kill target moves out of melee reach (within Chains of Ice range) and is not slowed yet.
class ChainsOfIceKillTargetTrigger : public Trigger
{
public:
    ChainsOfIceKillTargetTrigger(PlayerbotAI* botAI) : Trigger(botAI, "chains of ice kill target") {}

    bool IsActive() override;
};

// Two or more enemy players beating on the DK within Hungering Cold's radius.
class HungeringColdPvpTrigger : public Trigger
{
public:
    HungeringColdPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "hungering cold pvp") {}

    bool IsActive() override;
};

// Kill window on a player in melee: Deathchill for a guaranteed Obliterate / Frost Strike crit.
class DeathchillKillWindowTrigger : public Trigger
{
public:
    DeathchillKillWindowTrigger(PlayerbotAI* botAI) : Trigger(botAI, "deathchill kill window") {}

    bool IsActive() override;
};

// A low group member next to the DK is taking magic burst (magic DoTs or a harmful magic cast at them).
class AntiMagicZoneOnPartyTrigger : public Trigger
{
public:
    AntiMagicZoneOnPartyTrigger(PlayerbotAI* botAI) : Trigger(botAI, "anti magic zone on party") {}

    bool IsActive() override;
};

// ---- PvP round 2 (all gated by ai::pvp::IsInPvpCombat) ----

// The player kill target in melee casts something interruptible and Mind Freeze is up (the stock "mind freeze"
// trigger sits at ACTION_HIGH + 1, below the rotation).
class MindFreezePvpTrigger : public Trigger
{
public:
    MindFreezePvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp mind freeze") {}

    bool IsActive() override;
};

// The player kill target casts something interruptible within 30 yd and Mind Freeze cannot answer (out of melee or
// on cooldown): Death Grip (the pull interrupts), else Strangulate.
class DeathGripInterruptPvpTrigger : public Trigger
{
public:
    DeathGripInterruptPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp death grip interrupt") {}

    bool IsActive() override;
};

// Kited: the player kill target is out of melee but within 30 yd, 40+ runic power and no Gargoyle to save it for.
class DeathCoilKitedPvpTrigger : public Trigger
{
public:
    DeathCoilKitedPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp death coil kited") {}

    bool IsActive() override;
};

// ---- PvP round 3 (arena telemetry v24) -------------------------------------------------------------------------

// Death and Decay is worth its blood + frost + unholy rune: always outside PvP; in PvP only with two or more enemy
// players within 10 yd of the current target (the v24 bench Unholy DK put it down 4 times per 2v2 match while
// casting Scourge Strike only 71 times in 64 matches).
bool DeathAndDecayWorthIt(PlayerbotAI* botAI);

// PvP Unholy: the player target in melee carries the bot's Frost Fever and Blood Plague and the runes for Scourge
// Strike are ready -> Scourge Strike above the rune dumps (Icy Touch / Blood Strike / Plague Strike on "high X rune",
// ACTION_NORMAL + 1..3), which otherwise ate every frost and unholy rune.
class PvpScourgeStrikeTrigger : public Trigger
{
public:
    PvpScourgeStrikeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp scourge strike") {}

    bool IsActive() override;
};
// ---- end PvP round 3 ---------------------------------------------------------------------------------------------

// PvE + PvP: the current target, else another attacker in reach, casts something `spell` stops (Mind Freeze in melee,
// Strangulate at 30 yd): interruptible cast, unit not immune, spell known / off cooldown / affordable.
Unit* FindDkInterruptTarget(PlayerbotAI* botAI, std::string const& spell);

// Fires on FindDkInterruptTarget; Strangulate only when Mind Freeze cannot answer the same cast.
class DkInterruptTrigger : public Trigger
{
public:
    DkInterruptTrigger(PlayerbotAI* botAI, std::string const name, std::string const spell)
        : Trigger(botAI, name), interruptSpell(spell)
    {
    }

    bool IsActive() override;

private:
    std::string const interruptSpell;
};

#endif

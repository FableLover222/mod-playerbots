/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HUNTERTRIGGERS_H
#define PLAYERBOTS_HUNTERTRIGGERS_H

#include "CureTriggers.h"
#include "GenericTriggers.h"
#include "PlayerbotAI.h"
#include "Trigger.h"
#include <set>

class PlayerbotAI;

// Buff and Out of Combat Triggers

class HunterAspectOfTheDragonhawkTrigger : public BuffTrigger
{
public:
    HunterAspectOfTheDragonhawkTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "aspect of the dragonhawk") {}
    bool IsActive() override;
};

class HunterAspectOfTheWildTrigger : public BuffTrigger
{
public:
    HunterAspectOfTheWildTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "aspect of the wild") {}
};

class HunterAspectOfTheViperTrigger : public BuffTrigger
{
public:
    HunterAspectOfTheViperTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "aspect of the viper") {}
    bool IsActive() override;
};

class HunterAspectOfThePackTrigger : public BuffTrigger
{
public:
    HunterAspectOfThePackTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "aspect of the pack") {}
    bool IsActive() override;
};

class TrueshotAuraTrigger : public BuffTrigger
{
public:
    TrueshotAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "trueshot aura") {}
};

class NoTrackTrigger : public BuffTrigger
{
public:
    NoTrackTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "no track") {}
    bool IsActive() override;
};

class HunterLowAmmoTrigger : public AmmoCountTrigger
{
public:
    HunterLowAmmoTrigger(PlayerbotAI* botAI) : AmmoCountTrigger(botAI, "ammo", 1, 30) {}

    bool IsActive() override;
};

class HunterNoAmmoTrigger : public AmmoCountTrigger
{
public:
    HunterNoAmmoTrigger(PlayerbotAI* botAI) : AmmoCountTrigger(botAI, "ammo", 1, 10) {}
};

class HunterHasAmmoTrigger : public AmmoCountTrigger
{
public:
    HunterHasAmmoTrigger(PlayerbotAI* botAI) : AmmoCountTrigger(botAI, "ammo", 1, 10) {}

    bool IsActive() override;
};

// Cooldown Triggers

class RapidFireTrigger : public BoostTrigger
{
public:
    RapidFireTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "rapid fire") {}
    // v55 (PvP, not legacy): the opener on the kill target - only once it is in shooting range and worth it.
    bool IsActive() override;
};

class BestialWrathTrigger : public BuffTrigger
{
public:
    BestialWrathTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "bestial wrath") {}
};

// PvE: on cooldown. PvP (not legacy): only when the pet's victim is a player worth the 3 s stun (melee on the hunter,
// a player mid-cast, or a low kill target) and the pet is in melee range of it.
class IntimidationTrigger : public BuffTrigger
{
public:
    IntimidationTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "intimidation") {}

    bool IsActive() override;
};

class KillCommandTrigger : public BuffTrigger
{
public:
    KillCommandTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "kill command") {}
    bool IsActive() override;
};

class LockAndLoadTrigger : public BuffTrigger
{
public:
    LockAndLoadTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "lock and load") {}

    bool IsActive() override
    {
        // checkDuration=true skips the permanent passive talent aura, which is also named "Lock and Load";
        // without it the trigger was always active for a talented Survival hunter.
        return botAI->HasAura("lock and load", botAI->GetBot(), false, false, -1, true);
    }
};

// CC Triggers

class FreezingTrapTrigger : public HasCcTargetTrigger
{
public:
    FreezingTrapTrigger(PlayerbotAI* botAI) : HasCcTargetTrigger(botAI, "freezing trap") {}
};

class ConcussiveShotOnSnareTargetTrigger : public SnareTargetTrigger
{
public:
    ConcussiveShotOnSnareTargetTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "concussive shot") {}
};

class ScareBeastTrigger : public HasCcTargetTrigger
{
public:
    ScareBeastTrigger(PlayerbotAI* botAI) : HasCcTargetTrigger(botAI, "scare beast") {}
};

class SilencingShotTrigger : public InterruptSpellTrigger
{
public:
    SilencingShotTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "silencing shot") {}
};

class SilencingShotOnEnemyHealerTrigger : public InterruptEnemyHealerTrigger
{
public:
    SilencingShotOnEnemyHealerTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "silencing shot") {}
};

// DoT/Debuff Triggers

class HuntersMarkTrigger : public DebuffTrigger
{
public:
    HuntersMarkTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "hunter's mark", 1, true, 0.5f) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class ExplosiveShotTrigger : public DebuffTrigger
{
public:
    ExplosiveShotTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "explosive shot", 1, true) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class BlackArrowTrigger : public DebuffTrigger
{
public:
    BlackArrowTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "black arrow", 1, true) {}
    bool IsActive() override;
};

class HunterNoStingsActiveTrigger : public DebuffTrigger
{
public:
    HunterNoStingsActiveTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "no stings") {}
    bool IsActive() override;
};

class SerpentStingOnAttackerTrigger : public DebuffOnAttackerTrigger
{
public:
    SerpentStingOnAttackerTrigger(PlayerbotAI* botAI) : DebuffOnAttackerTrigger(botAI, "serpent sting", true) {}
    bool IsActive() override;
};

// Damage/Combat Triggers

class AutoShotTrigger : public Trigger
{
public:
    AutoShotTrigger(PlayerbotAI* botAI) : Trigger(botAI, "auto shot") {}
};

class MisdirectionOnMainTankTrigger : public BuffOnMainTankTrigger
{
public:
    MisdirectionOnMainTankTrigger(PlayerbotAI* botAI) : BuffOnMainTankTrigger(botAI, "misdirection", true) {}
};

class TargetRemoveEnrageTrigger : public TargetAuraDispelTrigger
{
public:
    TargetRemoveEnrageTrigger(PlayerbotAI* botAI) : TargetAuraDispelTrigger(botAI, "tranquilizing shot", DISPEL_ENRAGE) {}

    bool IsActive() override;  // v54: PvP - high-value enrages only
};

// PvE: any magic buff on the target. PvP: only a high-value one (ai::pvp::IsHighValueBuff), not every raid buff.
class TargetRemoveMagicTrigger : public TargetAuraDispelTrigger
{
public:
    TargetRemoveMagicTrigger(PlayerbotAI* botAI) : TargetAuraDispelTrigger(botAI, "tranquilizing shot", DISPEL_MAGIC) {}

    bool IsActive() override;
};

// ---- PvP (every trigger here checks ai::pvp::IsInPvpCombat) ----

// PvP targets shared by the triggers and actions below (nullptr = nothing to do).
Unit* FindScatteredForFreezingArrow(PlayerbotAI* botAI);  // enemy player disoriented by our Scatter Shot
Unit* FindPvpViperStingTarget(PlayerbotAI* botAI);         // enemy healer / caster with mana, no Viper Sting

// Our Scatter Shot on an enemy player -> follow up with Freezing Arrow on its spot (Scatter has its own DR).
class ScatterFreezingArrowTrigger : public Trigger
{
public:
    ScatterFreezingArrowTrigger(PlayerbotAI* botAI) : Trigger(botAI, "scatter freezing arrow") {}

    bool IsActive() override;
};

// An enemy player in melee on the hunter, not controlled -> Wing Clip / Disengage.
class HunterPvpMeleeTrigger : public Trigger
{
public:
    HunterPvpMeleeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "hunter pvp melee") {}

    bool IsActive() override;
};

// An enemy player near the hunter is rooted / snared / controlled -> run out of its reach.
class HunterKiteTrigger : public Trigger
{
public:
    HunterKiteTrigger(PlayerbotAI* botAI) : Trigger(botAI, "hunter kite melee") {}

    bool IsActive() override;
};

// An enemy player is on the hunter (within 25 yd, auto-attacking it) and not hard-controlled: Concussive Shot while
// it closes (5 yd minimum range), Disengage once it is slowed inside 8 yd.
class HunterMeleeClosingPvpTrigger : public Trigger
{
public:
    HunterMeleeClosingPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp hunter melee closing") {}

    bool IsActive() override;
};

// Rooted or snared with an enemy player on the hunter and the pet up -> Master's Call.
class MastersCallPvpTrigger : public Trigger
{
public:
    MastersCallPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp master's call") {}

    bool IsActive() override;
};

class ViperStingPvpTrigger : public Trigger
{
public:
    ViperStingPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp viper sting") {}

    bool IsActive() override;
};

class ImmolationTrapNoCdTrigger : public SpellNoCooldownTrigger
{
public:
    ImmolationTrapNoCdTrigger(PlayerbotAI* botAI) : SpellNoCooldownTrigger(botAI, "immolation trap") {}
};

BEGIN_TRIGGER(HuntersPetDeadTrigger, Trigger)
END_TRIGGER()

BEGIN_TRIGGER(HuntersPetLowHealthTrigger, Trigger)
END_TRIGGER()

BEGIN_TRIGGER(HuntersPetMediumHealthTrigger, Trigger)
END_TRIGGER()

BEGIN_TRIGGER(HunterPetNotHappy, Trigger)
END_TRIGGER()

class VolleyChannelCheckTrigger : public Trigger
{
public:
    VolleyChannelCheckTrigger(PlayerbotAI* botAI, uint32 minEnemies = 2)
        : Trigger(botAI, "volley channel check"), minEnemies(minEnemies)
    {
    }

    bool IsActive() override;

protected:
    uint32 minEnemies;
    static const std::set<uint32> VOLLEY_SPELL_IDS;
};

// ---- PvP round 2 (every trigger here checks ai::pvp::IsInPvpCombat) ----

// Player kill target in shooting range without any healing reduction: Aimed Shot (its 50% healing debuff).
// v49 (not legacy): on cooldown whatever the target carries - the guides fire it on cooldown for its damage too.
class AimedShotPvpTrigger : public Trigger
{
public:
    AimedShotPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp aimed shot") {}

    bool IsActive() override;
};

// v48 (PvP, not legacy): Chimera Shot ready and the kill target in range carrying our sting (or the sting was just
// dispelled). A default action (5.5) before, it starved under the PvP trigger actions: 1.6 casts a match in the v47
// bench against a Cleansing Holy Paladin.
class ChimeraShotPvpTrigger : public Trigger
{
public:
    ChimeraShotPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp chimera shot") {}

    bool IsActive() override;
};

// v48: the hunter pet's Growl autocast should be off: PvP (not legacy; players cannot be taunted, it only burns focus)
// or a PvE group with a real tank (the pet would pull aggro off it). Off-by-name: "Growl" pet spells.
bool ShouldPetGrowlBeOff(PlayerbotAI* botAI);

class HunterPetGrowlOffTrigger : public Trigger
{
public:
    HunterPetGrowlOffTrigger(PlayerbotAI* botAI) : Trigger(botAI, "hunter pet growl off", 2) {}

    bool IsActive() override;
};

// Druid in a beast form (Cat / Bear) on the hunter or a partner, not the kill target: Scare Beast it.
Unit* FindPvpScareBeastTarget(PlayerbotAI* botAI);

class ScareBeastPvpTrigger : public Trigger
{
public:
    ScareBeastPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp scare beast") {}

    bool IsActive() override;
};

// A polymorph / fear / cyclone / hex cast at the hunter about to land, a 2 s+ nuke landing on a hunter under 60%, or
// two+ enemy players on a hunter under 30%: Feign Death (its apply interrupts every cast aimed at the hunter).
class FeignDeathPvpTrigger : public Trigger
{
public:
    FeignDeathPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp feign death") {}

    bool IsActive() override;
};

// ---- PvP round 4: pet control, defensives, trap chain, Feign Death stand-up (never for legacy bots) ----------------

// Enemy melee player on the hunter (10 yd, auto-attacking it) the pet should root / stun: not already hard controlled
// and not held in our side's breakable control. v48: else the melee player beating our healer below 60%.
Unit* FindHunterPetPeelTarget(PlayerbotAI* botAI);
// v48: an uncontrolled enemy melee player (by spec) auto-attacking a healer of our group within `range` yards of the
// hunter whose health is below `healthPct`, in line of sight; nullptr when none (or not PvP / legacy).
Unit* FindMeleeOnPressuredHealer(PlayerbotAI* botAI, float range, float healthPct);
// A ready root / stun among the pet's own spells (Pin, Web, Venom Web Spray, Ravage, Sonic Blast...) whose DR still
// allows it on `target`; 0 when none.
uint32 FindReadyPetControlSpell(Unit* pet, Unit* target);
// Where the hunter's pet should be: the melee on the hunter while the pet has a ready root / stun, otherwise the kill
// target, or the enemy healer when the kill target is in our breakable CC / immune. nullptr = leave the pet be.
Unit* FindHunterPetPvpTarget(PlayerbotAI* botAI);
// The bot has carried a Feign Death aura for at least `minMs` (the casts it dropped were interrupted on apply).
bool FeignDeathOlderThan(Player* bot, int32 minMs);

// The pet's victim differs from FindHunterPetPvpTarget: retarget it (rate-limited in the action).
class HunterPetTargetPvpTrigger : public Trigger
{
public:
    HunterPetTargetPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp hunter pet target") {}

    bool IsActive() override;
};

// The pet is in range of the melee on the hunter with a ready root / stun.
class PetControlOnMeleePvpTrigger : public Trigger
{
public:
    PetControlOnMeleePvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp pet control on melee") {}

    bool IsActive() override;
};

// Melee player on the hunter within Scatter Shot range while Disengage is unavailable: Scatter Shot (the "scatter
// freezing arrow" follow-up then traps it). v48: else the melee player beating our healer below 45%.
Unit* FindScatterShotPeelTarget(PlayerbotAI* botAI);

class ScatterShotOnMeleePvpTrigger : public Trigger
{
public:
    ScatterShotOnMeleePvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp scatter shot on melee") {}

    bool IsActive() override;
};

// Our player kill target is low: Freezing Arrow on the enemy healer (no damage over time on it, DR allows).
Unit* FindFreezingArrowHealerTarget(PlayerbotAI* botAI);

class FreezingArrowOnHealerPvpTrigger : public Trigger
{
public:
    FreezingArrowOnHealerPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp freezing arrow on healer") {}

    bool IsActive() override;
};

// Two melee players on the hunter under 50% health, or one under 30%: Deterrence.
class DeterrencePvpTrigger : public Trigger
{
public:
    DeterrencePvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp deterrence") {}

    bool IsActive() override;
};

// v49: defensive Readiness (the "pvp readiness" trigger): a melee on the hunter with Deterrence and Disengage both
// spent. Offensive Readiness: the player kill target is in a burst window (below 50%, or no free enemy healer can reach
// it) and Rapid Fire plus the hunter's big shots (Chimera Shot / Aimed Shot, whichever it knows) are all on cooldown -
// Readiness resets them for a second instant-cast sequence. In PvP (not legacy) Readiness is cast for nothing else
// (the "rapid fire" node's alternative spent it ~20 s into every v47 bench match).
bool ReadinessPvpDefensiveDue(PlayerbotAI* botAI);
bool ReadinessPvpBurstDue(PlayerbotAI* botAI);

// Melee on the hunter with Deterrence and Disengage both on cooldown: Readiness resets them.
class ReadinessPvpTrigger : public Trigger
{
public:
    ReadinessPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp readiness") {}

    bool IsActive() override { return ReadinessPvpDefensiveDue(botAI); }
};

// Feigning in a battleground / arena for 300 ms+: stand up and keep fighting.
class FeignDeathStandUpPvpTrigger : public Trigger
{
public:
    FeignDeathStandUpPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp feign death stand up") {}

    bool IsActive() override;
};

// ---- v49: WotLK hunter PvP guides audit (never for legacy bots; PvP combat only) -----------------------------------

class ReadinessBurstPvpTrigger : public Trigger
{
public:
    ReadinessBurstPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp readiness burst") {}

    bool IsActive() override { return ReadinessPvpBurstDue(botAI); }
};

// A hostile stealthed / invisible player the hunter cannot see, within Flare range, closing on the hunter or a group
// member (10 yd): Flare its spot. nullptr when none.
Unit* FindPvpFlareTarget(PlayerbotAI* botAI);

class FlarePvpTrigger : public Trigger
{
public:
    FlarePvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp flare") {}

    bool IsActive() override { return FindPvpFlareTarget(botAI) != nullptr; }
};

// Volley (6 s channel, rooted to the spot) in PvP: never in an arena; in a battleground only with nobody on the hunter
// (20 yd) and three or more enemy players around the target. Always allowed outside PvP and for legacy bots.
bool VolleyPvpAllowed(PlayerbotAI* botAI, Unit* target);

#endif

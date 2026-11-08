/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_WARLOCKTRIGGERS_H
#define PLAYERBOTS_WARLOCKTRIGGERS_H

#include "CureTriggers.h"
#include "GenericTriggers.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RtiTriggers.h"
#include "Trigger.h"
#include <set>

class PlayerbotAI;

// Buff and Out of Combat Triggers

class DemonArmorTrigger : public BuffTrigger
{
public:
    DemonArmorTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "demon armor") {}

    bool IsActive() override;
};

class SoulLinkTrigger : public BuffTrigger
{
public:
    SoulLinkTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "soul link") {}
    bool IsActive() override;
};

class UnendingBreathTrigger : public BuffTrigger
{
public:
    UnendingBreathTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "unending breath", 10 * IN_MILLISECONDS) {}
    bool IsActive() override;
};

class UnendingBreathOnPartyTrigger : public BuffOnPartyTrigger
{
public:
    UnendingBreathOnPartyTrigger(PlayerbotAI* botAI)
        : BuffOnPartyTrigger(botAI, "unending breath", 4 * IN_MILLISECONDS) {}
    bool IsActive() override;
};

class OutOfSoulShardsTrigger : public Trigger
{
public:
    OutOfSoulShardsTrigger(PlayerbotAI* botAI) : Trigger(botAI, "no soul shard", 2) {}
    bool IsActive() override;
};

class TooManySoulShardsTrigger : public Trigger
{
public:
    TooManySoulShardsTrigger(PlayerbotAI* botAI) : Trigger(botAI, "too many soul shards") {}
    bool IsActive() override;
};

class FirestoneTrigger : public BuffTrigger
{
public:
    FirestoneTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "firestone") {}
    bool IsActive() override;
};

class SpellstoneTrigger : public BuffTrigger
{
public:
    SpellstoneTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "spellstone") {}
    bool IsActive() override;
};

class OutOfSoulstoneTrigger : public Trigger
{
public:
    OutOfSoulstoneTrigger(PlayerbotAI* botAI) : Trigger(botAI, "no soulstone") {}
    bool IsActive() override;
};

class SoulstoneTrigger : public Trigger
{
public:
    SoulstoneTrigger(PlayerbotAI* botAI) : Trigger(botAI, "soulstone") {}

    bool IsActive() override
    {
        static const std::vector<uint32> soulstoneSpellIds = {20707, 20762, 20763, 20764, 20765, 27239, 47883};

        if (AI_VALUE2(uint32, "item count", "soulstone") == 0)
            return false;

        for (uint32 spellId : soulstoneSpellIds)
        {
            if (!bot->HasSpellCooldown(spellId))
                return true;  // Ready to use
        }

        return false;  // All are on cooldown
    }
};

class WarlockConjuredItemTrigger : public ItemCountTrigger
{
public:
    WarlockConjuredItemTrigger(PlayerbotAI* botAI, std::string const item) : ItemCountTrigger(botAI, item, 1) {}
    bool IsActive() override;
};

class HasSpellstoneTrigger : public WarlockConjuredItemTrigger
{
public:
    HasSpellstoneTrigger(PlayerbotAI* botAI) : WarlockConjuredItemTrigger(botAI, "spellstone") {}
};

class HasFirestoneTrigger : public WarlockConjuredItemTrigger
{
public:
    HasFirestoneTrigger(PlayerbotAI* botAI) : WarlockConjuredItemTrigger(botAI, "firestone") {}
};

class HasHealthstoneTrigger : public WarlockConjuredItemTrigger
{
public:
    HasHealthstoneTrigger(PlayerbotAI* botAI) : WarlockConjuredItemTrigger(botAI, "healthstone") {}
};

class WrongPetTrigger : public Trigger
{
public:
    WrongPetTrigger(PlayerbotAI* botAI) : Trigger(botAI, "wrong pet") {}
    bool IsActive() override;
};

// CC and Pet Triggers

class BanishTrigger : public RtiCcTrigger
{
public:
    BanishTrigger(PlayerbotAI* botAI) : RtiCcTrigger(botAI, "banish") {}
};

class FearTrigger : public RtiCcTrigger
{
public:
    FearTrigger(PlayerbotAI* botAI) : RtiCcTrigger(botAI, "fear") {}
};

class SpellLockInterruptSpellTrigger : public InterruptSpellTrigger
{
public:
    SpellLockInterruptSpellTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "spell lock") {}
};

class SpellLockOnEnemyHealerTrigger : public InterruptEnemyHealerTrigger
{
public:
    SpellLockOnEnemyHealerTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "spell lock") {}
};

// PvP: an attacker in melee reach of the warlock and Howl of Terror ready.
class HowlOfTerrorTrigger : public Trigger
{
public:
    HowlOfTerrorTrigger(PlayerbotAI* botAI) : Trigger(botAI, "howl of terror") {}

    bool IsActive() override;

private:
    static constexpr float HOWL_OF_TERROR_RADIUS = 9.0f;  // spell radius is 10 yd
};

// PvP: an enemy player in melee on the warlock, not controlled, and the warlock below medium health
// -> Death Coil on that melee (instant horror + heal).
class WarlockMeleePressureTrigger : public Trigger
{
public:
    WarlockMeleePressureTrigger(PlayerbotAI* botAI) : Trigger(botAI, "warlock melee pressure") {}

    bool IsActive() override;
};

// PvP: an enemy player in melee on the warlock with no damage-over-time on it (Fear would not break at once) and
// fear diminishing returns at full or half -> Fear it.
class WarlockFearMeleeTrigger : public Trigger
{
public:
    WarlockFearMeleeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "warlock fear melee") {}

    bool IsActive() override;
};

// PvP: an enemy player chasing the warlock without this warlock's Curse of Exhaustion -> curse it to kite.
class CurseOfExhaustionOnMeleeTrigger : public Trigger
{
public:
    CurseOfExhaustionOnMeleeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "curse of exhaustion on melee") {}

    bool IsActive() override;
};

// PvP: an enemy player in melee on the warlock is rooted / snared / controlled -> walk out instead of hard casting.
class WarlockKiteTrigger : public Trigger
{
public:
    WarlockKiteTrigger(PlayerbotAI* botAI) : Trigger(botAI, "warlock kite melee") {}

    bool IsActive() override;
};

// PvP: Corruption / Unstable Affliction ticking on the target, no melee on the warlock and health below
// `healthBelow` -> Drain Life ("pvp drain life": hurt, before Haunt and fillers; "pvp drain life filler": the
// Affliction PvP filler instead of Shadow Bolt).
class DrainLifePvpTrigger : public Trigger
{
public:
    DrainLifePvpTrigger(PlayerbotAI* botAI, std::string const name = "pvp drain life", float healthBelow = 50.0f)
        : Trigger(botAI, name), healthBelow(healthBelow)
    {
    }

    bool IsActive() override;

private:
    float healthBelow;
};

// PvP: Fel Armor / Demon Armor dispelled during the fight (the non-combat buff strategy only rebuffs out of combat).
class WarlockArmorPvpTrigger : public Trigger
{
public:
    WarlockArmorPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp warlock armor") {}

    bool IsActive() override;
};

// ---- PvP round 2 (every trigger here checks ai::pvp::IsInPvpCombat) ----

// Enemy healer (else caster) player in curse range that is not the kill target and carries none of this warlock's
// curses -> Curse of Tongues (Icy Veins Affliction priority: Tongues on the healer / casters).
Unit* FindWarlockTonguesTarget(PlayerbotAI* botAI);

class WarlockTonguesPvpTrigger : public Trigger
{
public:
    WarlockTonguesPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp curse of tongues", 2) {}

    bool IsActive() override { return FindWarlockTonguesTarget(botAI) != nullptr; }
};

// Destruction: this warlock's Immolate is on the player kill target but its Corruption is not -> Corruption, the
// instant DoT that soaks dispels meant for Immolate (Icy Veins Destruction guide).
class DestroCorruptionPvpTrigger : public Trigger
{
public:
    DestroCorruptionPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp destro corruption") {}

    bool IsActive() override;
};

// Pet dead mid-fight, Fel Domination ready (or already up), shard for the summon and no melee on the warlock
// -> Fel Domination, then the fast summon of the spec's pet ("pvp summon pet").
class WarlockPetDeadPvpTrigger : public Trigger
{
public:
    WarlockPetDeadPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp warlock pet dead") {}

    bool IsActive() override;
};

// Pet alive, Soul Link talented but not active (it drops with the pet) -> Soul Link in combat.
class SoulLinkPvpTrigger : public Trigger
{
public:
    SoulLinkPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp soul link", 2) {}

    bool IsActive() override;
};

// The summon spell of the pet the bot's non-combat pet strategy asks for ("summon felhunter" by default).
std::string WarlockPreferredSummon(PlayerbotAI* botAI);

class DevourMagicPurgeTrigger : public TargetAuraDispelTrigger
{
public:
    DevourMagicPurgeTrigger(PlayerbotAI* botAI) : TargetAuraDispelTrigger(botAI, "devour magic", DISPEL_MAGIC) {}
};

class DevourMagicCleanseTrigger : public PartyMemberNeedCureTrigger
{
public:
    DevourMagicCleanseTrigger(PlayerbotAI* botAI) : PartyMemberNeedCureTrigger(botAI, "devour magic", DISPEL_MAGIC) {}
};

// DoT/Curse Triggers

// PvP: the current target (kill target) is a player in reach that still misses this warlock's Corruption, Unstable
// Affliction or curse. The "on attacker" DoT spreads wait for it, so the kill target is dotted first.
bool WarlockPvpKillTargetNeedsDots(PlayerbotAI* botAI);
// PvP: `target` carries this warlock's Curse of Exhaustion (put on a melee to kite it); Curse of Agony must not
// overwrite it (one curse per warlock per target).
bool WarlockPvpKeepsExhaustion(PlayerbotAI* botAI, Unit* target);
// v47 PvP (not legacy): an Affliction warlock (Unstable Affliction) with a caster DPS partner within 40 yd puts Curse
// of the Elements on the kill target `target` (an enemy player) instead of Curse of Agony.
bool WarlockPvpWantsElements(PlayerbotAI* botAI, Unit* target);
// PvP targets shared by the triggers and actions below (nullptr = nothing to do).
Unit* FindWarlockDeathCoilMeleeTarget(PlayerbotAI* botAI);
Unit* FindWarlockFearMeleeTarget(PlayerbotAI* botAI);
Unit* FindCurseOfExhaustionTarget(PlayerbotAI* botAI);

class CorruptionTrigger : public DebuffTrigger
{
public:
    CorruptionTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "corruption", 1, true, 0.5f) {}
    bool IsActive() override
    {
        return BuffTrigger::IsActive() && !botAI->HasAura("seed of corruption", GetTarget(), false, true);
    }
};

class CorruptionOnAttackerTrigger : public DebuffOnAttackerTrigger
{
public:
    CorruptionOnAttackerTrigger(PlayerbotAI* botAI) : DebuffOnAttackerTrigger(botAI, "corruption", true) {}
    bool IsActive() override
    {
        return BuffTrigger::IsActive() && !botAI->HasAura("seed of corruption", GetTarget(), false, true) &&
               !WarlockPvpKillTargetNeedsDots(botAI);
    }
};

class ImmolateTrigger : public DebuffTrigger
{
public:
    ImmolateTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "immolate", 1, true, 0.5f) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class ImmolateOnAttackerTrigger : public DebuffOnAttackerTrigger
{
public:
    ImmolateOnAttackerTrigger(PlayerbotAI* botAI) : DebuffOnAttackerTrigger(botAI, "immolate", true) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class UnstableAfflictionTrigger : public DebuffTrigger
{
public:
    UnstableAfflictionTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "unstable affliction", 1, true, 0.5f) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class UnstableAfflictionOnAttackerTrigger : public DebuffOnAttackerTrigger
{
public:
    UnstableAfflictionOnAttackerTrigger(PlayerbotAI* botAI) : DebuffOnAttackerTrigger(botAI, "unstable affliction", true) {}
    bool IsActive() override { return BuffTrigger::IsActive() && !WarlockPvpKillTargetNeedsDots(botAI); }
};

class HauntTrigger : public DebuffTrigger
{
public:
    HauntTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "haunt", 1, true, 0) {}
};

class CurseOfAgonyTrigger : public DebuffTrigger
{
public:
    CurseOfAgonyTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "curse of agony", 1, true, 0.5f) {}
    bool IsActive() override
    {
        return BuffTrigger::IsActive() && !WarlockPvpKeepsExhaustion(botAI, GetTarget()) &&
               !WarlockPvpWantsElements(botAI, GetTarget());
    }
};

class CurseOfAgonyOnAttackerTrigger : public DebuffOnAttackerTrigger
{
public:
    CurseOfAgonyOnAttackerTrigger(PlayerbotAI* botAI) : DebuffOnAttackerTrigger(botAI, "curse of agony", true) {}
    bool IsActive() override
    {
        return BuffTrigger::IsActive() && !WarlockPvpKeepsExhaustion(botAI, GetTarget()) &&
               !WarlockPvpKillTargetNeedsDots(botAI);
    }
};

class CurseOfTheElementsTrigger : public DebuffTrigger
{
public:
    CurseOfTheElementsTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "curse of the elements", 1, true, 0.5f) {}
    bool IsActive() override;
};

// v47 PvP: Curse of the Elements on the kill target (WarlockPvpWantsElements).
class PvpCurseOfTheElementsTrigger : public CurseOfTheElementsTrigger
{
public:
    PvpCurseOfTheElementsTrigger(PlayerbotAI* botAI) : CurseOfTheElementsTrigger(botAI) {}

    bool IsActive() override
    {
        return WarlockPvpWantsElements(botAI, GetTarget()) && CurseOfTheElementsTrigger::IsActive();
    }
};

class CurseOfDoomTrigger : public DebuffTrigger
{
public:
    CurseOfDoomTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "curse of doom", 1, true, 0.5f) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class CurseOfExhaustionTrigger : public DebuffTrigger
{
public:
    CurseOfExhaustionTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "curse of exhaustion", 1, true, 0.5f) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class CurseOfTonguesTrigger : public DebuffTrigger
{
public:
    CurseOfTonguesTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "curse of tongues", 1, true, 0.5f) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class CurseOfWeaknessTrigger : public DebuffTrigger
{
public:
    CurseOfWeaknessTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "curse of weakness", 1, true, 0.5f) {}
    bool IsActive() override;
};

// Proc/Cooldown Triggers

class LifeTapTrigger : public Trigger
{
public:
    LifeTapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "life tap") {}
    bool IsActive() override;
};

class LifeTapGlyphBuffTrigger : public BuffTrigger
{
public:
    LifeTapGlyphBuffTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "life tap") {}
    bool IsActive() override;
};

class MetamorphosisTrigger : public BoostTrigger
{
public:
    MetamorphosisTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "metamorphosis") {}
};

class DemonicEmpowermentTrigger : public BuffTrigger
{
public:
    DemonicEmpowermentTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "demonic empowerment") {}
    bool IsActive() override;
};

class ImmolationAuraActiveTrigger : public HasAuraTrigger
{
public:
    ImmolationAuraActiveTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "immolation aura") {}
};

class ShadowTranceTrigger : public HasAuraTrigger
{
public:
    ShadowTranceTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "shadow trance") {}
};

class BacklashTrigger : public HasAuraTrigger
{
public:
    BacklashTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "backlash") {}
};

class DecimationTrigger : public HasAuraTrigger
{
public:
    DecimationTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "decimation") {}
    bool IsActive() override;
};

class MoltenCoreTrigger : public HasAuraTrigger
{
public:
    MoltenCoreTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "molten core") {}
};

class MetamorphosisNotActiveTrigger : public HasNoAuraTrigger
{
public:
    MetamorphosisNotActiveTrigger(PlayerbotAI* botAI) : HasNoAuraTrigger(botAI, "metamorphosis") {}
};

class MetaMeleeEnemyTooCloseForSpellTrigger : public TwoTriggers
{
public:
    MetaMeleeEnemyTooCloseForSpellTrigger(PlayerbotAI* botAI)
        : TwoTriggers(botAI, "enemy too close for spell", "metamorphosis not active") {}
};

class RainOfFireChannelCheckTrigger : public Trigger
{
public:
    RainOfFireChannelCheckTrigger(PlayerbotAI* botAI, uint32 minEnemies = 2)
        : Trigger(botAI, "rain of fire channel check"), minEnemies(minEnemies)
    {
    }

    bool IsActive() override;

protected:
    uint32 minEnemies;
    static const std::set<uint32> RAIN_OF_FIRE_SPELL_IDS;
};

#endif

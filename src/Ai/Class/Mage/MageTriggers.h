/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_MAGETRIGGERS_H
#define PLAYERBOTS_MAGETRIGGERS_H

#include "CureTriggers.h"
#include "GenericTriggers.h"
#include "Playerbots.h"
#include "PvpCcTarget.h"
#include "SharedDefines.h"
#include "Trigger.h"
#include <unordered_set>

// Buff and Out of Combat Triggers

class ArcaneIntellectOnPartyTrigger : public BuffOnPartyTrigger
{
public:
    ArcaneIntellectOnPartyTrigger(PlayerbotAI* botAI)
        : BuffOnPartyTrigger(botAI, "arcane intellect", 8 * IN_MILLISECONDS) {}
};

class ArcaneIntellectTrigger : public BuffTrigger
{
public:
    ArcaneIntellectTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "arcane intellect", 8 * IN_MILLISECONDS) {}
    bool IsActive() override;
};

class MageArmorTrigger : public BuffTrigger
{
public:
    MageArmorTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "mage armor", 10 * IN_MILLISECONDS) {}
    bool IsActive() override;
};

class MoltenArmorTrigger : public BuffTrigger
{
public:
    MoltenArmorTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "molten armor", 10 * IN_MILLISECONDS) {}
    bool IsActive() override;
};

// v47 PvP (not legacy; arenas and battlegrounds out of combat too): a melee-heavy enemy side (2+ melee players, or only
// melee in sight) and no Ice Armor -> Ice Armor (slows melee attackers; Mage / Molten Armor triggers accept it).
class PvpIceArmorTrigger : public Trigger
{
public:
    PvpIceArmorTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp ice armor") {}

    bool IsActive() override;
};

class NoFocusMagicTrigger : public Trigger
{
public:
    NoFocusMagicTrigger(PlayerbotAI* botAI) : Trigger(botAI, "no focus magic") {}
    bool IsActive() override;
};

class IceBarrierTrigger : public BuffTrigger
{
public:
    IceBarrierTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "ice barrier") {}
};

class NoManaGemTrigger : public Trigger
{
public:
    NoManaGemTrigger(PlayerbotAI* botAI) : Trigger(botAI, "no mana gem") {}
    bool IsActive() override;
};

class FireWardTrigger : public DeflectSpellTrigger
{
public:
    FireWardTrigger(PlayerbotAI* botAI) : DeflectSpellTrigger(botAI, "fire ward") {}
};

class FrostWardTrigger : public DeflectSpellTrigger
{
public:
    FrostWardTrigger(PlayerbotAI* botAI) : DeflectSpellTrigger(botAI, "frost ward") {}
};

// Proc and Boost Triggers

class HotStreakTrigger : public HasAuraTrigger
{
public:
    HotStreakTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "hot streak") {}
};

class FirestarterTrigger : public HasAuraTrigger
{
public:
    FirestarterTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "firestarter") {}
};

class MissileBarrageTrigger : public HasAuraTrigger
{
public:
    MissileBarrageTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "missile barrage") {}
};

class ArcaneBlastStackTrigger : public HasAuraStackTrigger
{
public:
    ArcaneBlastStackTrigger(PlayerbotAI* botAI) : HasAuraStackTrigger(botAI, "arcane blast", 4, 1) {}
};

class ArcaneBlast4StacksAndMissileBarrageTrigger : public TwoTriggers
{
public:
    ArcaneBlast4StacksAndMissileBarrageTrigger(PlayerbotAI* botAI)
        : TwoTriggers(botAI, "arcane blast stack", "missile barrage") {}
};

class CombustionTrigger : public BoostTrigger
{
public:
    CombustionTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "combustion") {}
};

class IcyVeinsCooldownTrigger : public SpellCooldownTrigger
{
public:
    IcyVeinsCooldownTrigger(PlayerbotAI* botAI) : SpellCooldownTrigger(botAI, "icy veins") {}
};

class DeepFreezeCooldownTrigger : public SpellCooldownTrigger
{
public:
    DeepFreezeCooldownTrigger(PlayerbotAI* botAI) : SpellCooldownTrigger(botAI, "deep freeze") {}

    bool IsActive() override;
};

class ColdSnapTrigger : public TwoTriggers
{
public:
    ColdSnapTrigger(PlayerbotAI* botAI) : TwoTriggers(botAI, "icy veins on cd", "deep freeze on cd") {}
};

class MirrorImageTrigger : public BoostTrigger
{
public:
    MirrorImageTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "mirror image") {}
};

class IcyVeinsTrigger : public BoostTrigger
{
public:
    IcyVeinsTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "icy veins") {}
    bool IsActive() override;  // v47: also waits for the PvP burst window
};

class ArcanePowerTrigger : public BoostTrigger
{
public:
    ArcanePowerTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "arcane power") {}
    bool IsActive() override;  // v47: also waits for the PvP burst window
};
class PresenceOfMindTrigger : public BoostTrigger
{
public:
    PresenceOfMindTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "presence of mind") {}
};

// CC, Interrupt, and Dispel Triggers

class PolymorphTrigger : public HasCcTargetTrigger
{
public:
    PolymorphTrigger(PlayerbotAI* botAI) : HasCcTargetTrigger(botAI, "polymorph") {}
};

class RemoveCurseTrigger : public NeedCureTrigger
{
public:
    RemoveCurseTrigger(PlayerbotAI* botAI) : NeedCureTrigger(botAI, "remove curse", DISPEL_CURSE) {}
};

class PartyMemberRemoveCurseTrigger : public PartyMemberNeedCureTrigger
{
public:
    PartyMemberRemoveCurseTrigger(PlayerbotAI* botAI)
        : PartyMemberNeedCureTrigger(botAI, "remove curse", DISPEL_CURSE) {}
};

// PvE: any magic buff on the target. PvP: only a buff worth the 20% base mana (ai::pvp::IsHighValueBuff).
// PvP: at most one Spellsteal per 8 s per mage (CastSpellstealAction marks a successful cast).
bool SpellstealPvpReady(Player* bot);
void MarkSpellstealPvp(Player* bot);

class SpellstealTrigger : public TargetAuraDispelTrigger
{
public:
    SpellstealTrigger(PlayerbotAI* botAI) : TargetAuraDispelTrigger(botAI, "spellsteal", DISPEL_MAGIC) {}

    bool IsActive() override;
};

// PvP: an enemy player in melee on the mage that is not already controlled -> Frost Nova / Cone of Cold.
class MagePvpMeleeTrigger : public Trigger
{
public:
    MagePvpMeleeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp melee on mage") {}

    bool IsActive() override;
};

// PvP: an enemy player on the mage is rooted/snared/controlled -> walk out of melee instead of hard casting next
// to it (Blink stays for stuns).
class MageKiteTrigger : public Trigger
{
public:
    MageKiteTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mage kite melee") {}

    bool IsActive() override;
};

// PvP: the target is frozen and a Frostbolt would not land before the freeze ends (or the mage is moving): Ice
// Lance gets the Shatter bonus now.
class IceLanceFrozenPvpTrigger : public Trigger
{
public:
    IceLanceFrozenPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp ice lance frozen") {}

    bool IsActive() override;

private:
    static constexpr int32 FROSTBOLT_WINDOW_MS = 2500;
};

// PvP: keep Ice Barrier up for the whole fight (absorb + no spell pushback), not only once already hurt.
class IceBarrierPvpTrigger : public Trigger
{
public:
    IceBarrierPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp ice barrier") {}

    bool IsActive() override;
};

// ---- PvP round 2 (every trigger here checks ai::pvp::IsInPvpCombat) ----

// Enemy melee player within Slow range aiming at the mage, not yet slowed / rooted / controlled (nullptr = none).
Unit* FindMageSlowTarget(PlayerbotAI* botAI);

// Arcane: Slow on the melee chasing the mage, so the kite ("mage kite melee") can gain distance.
class MageSlowPvpTrigger : public Trigger
{
public:
    MageSlowPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp slow chaser") {}

    bool IsActive() override { return FindMageSlowTarget(botAI) != nullptr; }
};

// Arcane: Arcane Power is running on a player target -> Presence of Mind now, so the burst window gets an extra
// instant Arcane Blast (Icy Veins Arcane PvP: AP + IV + PoM together).
class ArcanePresenceOfMindPvpTrigger : public Trigger
{
public:
    ArcanePresenceOfMindPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp arcane presence of mind") {}

    bool IsActive() override;
};

class CounterspellEnemyHealerTrigger : public InterruptEnemyHealerTrigger
{
public:
    CounterspellEnemyHealerTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "counterspell") {}
};

class CounterspellInterruptSpellTrigger : public InterruptSpellTrigger
{
public:
    CounterspellInterruptSpellTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "counterspell") {}
};

// PvP: stunned with an attacker on the mage. Blink breaks the stun (it grants stun immunity).
class BlinkStunnedTrigger : public Trigger
{
public:
    BlinkStunnedTrigger(PlayerbotAI* botAI) : Trigger(botAI, "blink stunned") {}

    bool IsActive() override;

private:
    static constexpr float BLINK_STUNNED_ATTACKER_RANGE = 10.0f;
};

// Damage and Debuff Triggers

class LivingBombTrigger : public DebuffTrigger
{
public:
    LivingBombTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "living bomb", 1, true) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class LivingBombOnAttackersTrigger : public DebuffOnAttackerTrigger
{
public:
    LivingBombOnAttackersTrigger(PlayerbotAI* botAI) : DebuffOnAttackerTrigger(botAI, "living bomb", true) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class FireballTrigger : public DebuffTrigger
{
public:
    FireballTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "fireball", 1, true) {}
};

class ImprovedScorchTrigger : public DebuffTrigger
{
public:
    ImprovedScorchTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "improved scorch", 1, true, 0.5f) {}
    bool IsActive() override;
};

class PyroblastTrigger : public DebuffTrigger
{
public:
    PyroblastTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "pyroblast", 1, true) {}
};

class FrostfireBoltTrigger : public DebuffTrigger
{
public:
    FrostfireBoltTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "frostfire bolt", 1, true) {}
};

class FingersOfFrostTrigger : public HasAuraTrigger
{
public:
    FingersOfFrostTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "fingers of frost") {}
};

class BrainFreezeTrigger : public HasAuraTrigger
{
public:
    BrainFreezeTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "fireball!") {}
};

class FrostNovaOnTargetTrigger : public DebuffTrigger
{
public:
    FrostNovaOnTargetTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "frost nova", 1, false) {}
    bool IsActive() override;
};

class FrostbiteOnTargetTrigger : public DebuffTrigger
{
public:
    FrostbiteOnTargetTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "frostbite", 1, false) {}
    bool IsActive() override;
};

class FlamestrikeNearbyTrigger : public Trigger
{
public:
    FlamestrikeNearbyTrigger(PlayerbotAI* botAI, float radius = 30.0f)
        : Trigger(botAI, "flamestrike nearby"), radius(radius)
    {
    }
    bool IsActive() override;

protected:
    float radius;
    static const std::unordered_set<uint32> FLAMESTRIKE_SPELL_IDS;
};

class FlamestrikeBlizzardTrigger : public TwoTriggers
{
public:
    FlamestrikeBlizzardTrigger(PlayerbotAI* botAI) : TwoTriggers(botAI, "flamestrike nearby", "medium aoe") {}
};

class BlizzardChannelCheckTrigger : public Trigger
{
public:
    BlizzardChannelCheckTrigger(PlayerbotAI* botAI, uint32 minEnemies = 2)
        : Trigger(botAI, "blizzard channel check"), minEnemies(minEnemies) {}

    bool IsActive() override;

protected:
    uint32 minEnemies;
    static const std::unordered_set<uint32> BLIZZARD_SPELL_IDS;
};

class BlastWaveOffCdTrigger : public SpellNoCooldownTrigger
{
public:
    BlastWaveOffCdTrigger(PlayerbotAI* botAI) : SpellNoCooldownTrigger(botAI, "blast wave") {}
    bool IsActive() override;
};

class BlastWaveOffCdTriggerAndMediumAoeTrigger : public TwoTriggers
{
public:
    BlastWaveOffCdTriggerAndMediumAoeTrigger(PlayerbotAI* botAI)
        : TwoTriggers(botAI, "blast wave off cd", "medium aoe") {}
};

class NoFirestarterStrategyTrigger : public Trigger
{
public:
    NoFirestarterStrategyTrigger(PlayerbotAI* botAI) : Trigger(botAI, "no firestarter strategy") {}

    bool IsActive() override;
};

class EnemyIsCloseAndNoFirestarterStrategyTrigger : public TwoTriggers
{
public:
    EnemyIsCloseAndNoFirestarterStrategyTrigger(PlayerbotAI* botAI)
        : TwoTriggers(botAI, "enemy is close", "no firestarter strategy") {}
};

class EnemyTooCloseForSpellAndNoFirestarterStrategyTrigger : public TwoTriggers
{
public:
    EnemyTooCloseForSpellAndNoFirestarterStrategyTrigger(PlayerbotAI* botAI)
        : TwoTriggers(botAI, "enemy too close for spell", "no firestarter strategy") {}
};

// ---- PvP Polymorph (shared finder, PvpCcTarget.h): enemy healer first, else the melee on our healer / the mage ----
inline ai::pvp::PvpCcOptions MagePvpPolymorphOptions() { return ai::pvp::PvpCcOptions(); }

// Arcane: Presence of Mind is ready and Polymorph has a PvP target -> PoM now, the Polymorph after it is instant.
class PvpPresenceOfMindPolymorphTrigger : public Trigger
{
public:
    PvpPresenceOfMindPolymorphTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp presence of mind polymorph") {}

    bool IsActive() override
    {
        if (!botAI->HasSpell("presence of mind") || botAI->HasAura("presence of mind", bot))
            return false;

        uint32 const pomId = AI_VALUE2(uint32, "spell id", "presence of mind");
        if (!pomId || bot->HasSpellCooldown(pomId))
            return false;

        return ai::pvp::FindPvpCcTarget(botAI, "polymorph", MagePvpPolymorphOptions()) != nullptr;
    }
};

// Presence of Mind is up and Polymorph has a PvP target: the instant Polymorph goes before anything else eats PoM.
class PvpInstantPolymorphTrigger : public Trigger
{
public:
    PvpInstantPolymorphTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp instant polymorph") {}

    bool IsActive() override
    {
        return botAI->HasAura("presence of mind", bot) &&
               ai::pvp::FindPvpCcTarget(botAI, "polymorph", MagePvpPolymorphOptions()) != nullptr;
    }
};


// Conjured food for the real players of the group (owner 2026-11-24: bots eat for free through the food cheat,
// so only a human needs a mage's food). Out of combat, a real player within 30 yd with fewer than 10 conjured
// consumables.
namespace MageFood
{
    uint32 CountConjured(Player* player);  // conjured consumables in the bags
    Player* FindHungryRealPlayer(Player* bot);
}

class PartyNeedsConjuredFoodTrigger : public Trigger
{
public:
    PartyNeedsConjuredFoodTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "party needs conjured food", 5 * IN_MILLISECONDS) {}
    bool IsActive() override;
};

#endif

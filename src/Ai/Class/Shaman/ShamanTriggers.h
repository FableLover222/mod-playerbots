/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SHAMANTRIGGERS_H
#define PLAYERBOTS_SHAMANTRIGGERS_H

#include "CureTriggers.h"
#include "GenericTriggers.h"
#include "PlayerbotAI.h"
#include "PvpCcTarget.h"
#include "PvpOffensiveDispel.h"
#include "SharedDefines.h"
#include "TotemsShamanStrategy.h"
#include "Trigger.h"
#include <ctime>

class PlayerbotAI;

// Buff and Out of Combat Triggers

const uint32 SPELL_EARTHBIND_TOTEM_RANK_1 = 2484;
const uint32 SPELL_SEARING_TOTEM_RANK_1 = 3599;
const uint32 SPELL_WRATH_OF_AIR_TOTEM_RANK_1 = 3738;
const uint32 SPELL_HEALING_STREAM_TOTEM_RANK_1 = 5394;
const uint32 SPELL_MANA_SPRING_TOTEM_RANK_1 = 5675;
const uint32 SPELL_STONESKIN_TOTEM_RANK_1 = 8071;
const uint32 SPELL_STRENGTH_OF_EARTH_TOTEM_RANK_1 = 8075;
const uint32 SPELL_TREMOR_TOTEM_RANK_1 = 8143;
const uint32 SPELL_CLEANSING_TOTEM_RANK_1 = 8170;
const uint32 SPELL_GROUNDING_TOTEM_RANK_1 = 8177;
const uint32 SPELL_FROST_RESISTANCE_TOTEM_RANK_1 = 8181;
const uint32 SPELL_FIRE_RESISTANCE_TOTEM_RANK_1 = 8184;
const uint32 SPELL_MAGMA_TOTEM_RANK_1 = 8190;
const uint32 SPELL_FLAMETONGUE_TOTEM_RANK_1 = 8227;
const uint32 SPELL_WINDFURY_TOTEM_RANK_1 = 8512;
const uint32 SPELL_NATURE_RESISTANCE_TOTEM_RANK_1 = 10595;
const uint32 SPELL_TOTEM_OF_WRATH_RANK_1 = 30706;
const uint32 SPELL_TOTEMIC_RECALL = 36936;
const uint32 SPELL_CALL_OF_THE_ELEMENTS = 66842;

class MainHandWeaponNoImbueTrigger : public BuffTrigger
{
public:
    MainHandWeaponNoImbueTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "main hand", 1) {}
    virtual bool IsActive();
};

class OffHandWeaponNoImbueTrigger : public BuffTrigger
{
public:
    OffHandWeaponNoImbueTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "off hand", 1) {}
    virtual bool IsActive();
};

class WaterShieldTrigger : public BuffTrigger
{
public:
    WaterShieldTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "water shield") {}

    // PvP round 3: melee hits strip the 3 charges in seconds; its 19.5 sits above the low-health heals (19.x), so
    // while a group member in range is below 45% and mana is not low, healing goes first.
    bool IsActive() override;
};

class LightningShieldTrigger : public BuffTrigger
{
public:
    LightningShieldTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "lightning shield") {}
};

class WaterWalkingTrigger : public BuffTrigger
{
public:
    WaterWalkingTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "water walking", 7) {}

    bool IsActive() override;
};

class WaterBreathingTrigger : public BuffTrigger
{
public:
    WaterBreathingTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "water breathing", 10 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class WaterWalkingOnPartyTrigger : public BuffOnPartyTrigger
{
public:
    WaterWalkingOnPartyTrigger(PlayerbotAI* botAI)
        : BuffOnPartyTrigger(botAI, "water walking", 4 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class WaterBreathingOnPartyTrigger : public BuffOnPartyTrigger
{
public:
    WaterBreathingOnPartyTrigger(PlayerbotAI* botAI)
        : BuffOnPartyTrigger(botAI, "water breathing", 4 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

// Boost Triggers

// Skip while the caster still has the lockout debuff: the cast would burn the cooldown without buffing the bot.
class HeroismTrigger : public BoostTrigger
{
public:
    HeroismTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "heroism") {}
    bool IsActive() override;  // v47: also waits for the PvP burst window
};

class BloodlustTrigger : public BoostTrigger
{
public:
    BloodlustTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "bloodlust") {}
    bool IsActive() override;  // v47: also waits for the PvP burst window
};

class ShamanNaturesSwiftnessActiveTrigger : public HasAuraTrigger
{
public:
    ShamanNaturesSwiftnessActiveTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "nature's swiftness") {}
    bool IsActive() override { return botAI->HasAura("nature's swiftness", bot); }
};

CC_TRIGGER(ShamanHexTrigger, "hex");

// v47 PvP: Flame Shock on the kill target, Lava Burst and Elemental Mastery ready, burst window open.
bool IsPvpElementalMasteryReady(PlayerbotAI* botAI);

class ElementalMasteryTrigger : public BuffTrigger
{
public:
    ElementalMasteryTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "elemental mastery") {}

    bool IsActive() override;
};

class SpiritWalkTrigger : public Trigger
{
public:
    SpiritWalkTrigger(PlayerbotAI* botAI) : Trigger(botAI, "spirit walk ready") {}

    bool IsActive() override;

private:
    time_t lastSpiritWalkTime = 0;
};

class FireElementalTotemTrigger : public BoostTrigger
{
public:
    FireElementalTotemTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "fire elemental totem") {}
};

    // CC, Interrupt, and Dispel Triggers

class WindShearInterruptSpellTrigger : public InterruptSpellTrigger
{
public:
    WindShearInterruptSpellTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "wind shear") {}
};

class WindShearInterruptEnemyHealerSpellTrigger : public InterruptEnemyHealerTrigger
{
public:
    WindShearInterruptEnemyHealerSpellTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "wind shear") {}
};

class PurgeTrigger : public TargetAuraDispelTrigger
{
public:
    PurgeTrigger(PlayerbotAI* botAI) : TargetAuraDispelTrigger(botAI, "purge", DISPEL_MAGIC) {}

    // PvP (not legacy): healers leave purging to "pvp healer purge"; others purge only a PVP_PURGE_BUFFS buff.
    bool IsActive() override;
};

class CleanseSpiritPoisonTrigger : public NeedCureTrigger
{
public:
    CleanseSpiritPoisonTrigger(PlayerbotAI* botAI) : NeedCureTrigger(botAI, "cleanse spirit", DISPEL_POISON) {}
};

class PartyMemberCleanseSpiritPoisonTrigger : public PartyMemberNeedCureTrigger
{
public:
    PartyMemberCleanseSpiritPoisonTrigger(PlayerbotAI* botAI)
        : PartyMemberNeedCureTrigger(botAI, "cleanse spirit", DISPEL_POISON) {}
};

class CleanseSpiritCurseTrigger : public NeedCureTrigger
{
public:
    CleanseSpiritCurseTrigger(PlayerbotAI* botAI) : NeedCureTrigger(botAI, "cleanse spirit", DISPEL_CURSE) {}
};

class PartyMemberCleanseSpiritCurseTrigger : public PartyMemberNeedCureTrigger
{
public:
    PartyMemberCleanseSpiritCurseTrigger(PlayerbotAI* botAI)
        : PartyMemberNeedCureTrigger(botAI, "cleanse spirit", DISPEL_CURSE) {}
};

class CleanseSpiritDiseaseTrigger : public NeedCureTrigger
{
public:
    CleanseSpiritDiseaseTrigger(PlayerbotAI* botAI) : NeedCureTrigger(botAI, "cleanse spirit", DISPEL_DISEASE) {}
};

class PartyMemberCleanseSpiritDiseaseTrigger : public PartyMemberNeedCureTrigger
{
public:
    PartyMemberCleanseSpiritDiseaseTrigger(PlayerbotAI* botAI)
        : PartyMemberNeedCureTrigger(botAI, "cleanse spirit", DISPEL_DISEASE) {}
};

// Damage and Debuff Triggers

class ShockTrigger : public DebuffTrigger
{
public:
    ShockTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "earth shock", 1, true) {}

    bool IsActive() override;
};

class FrostShockSnareTrigger : public SnareTargetTrigger
{
public:
    FrostShockSnareTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "frost shock") {}
};

class MaelstromWeaponTrigger : public HasAuraStackTrigger
{
public:
    MaelstromWeaponTrigger(PlayerbotAI* botAI, int stack = 5) : HasAuraStackTrigger(botAI, "maelstrom weapon", stack) {}
};

class FlameShockTrigger : public DebuffTrigger
{
public:
    FlameShockTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "flame shock", 1, true, 6.0f) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class EarthShockExecuteTrigger : public Trigger
{
public:
    EarthShockExecuteTrigger(PlayerbotAI* botAI) : Trigger(botAI, "earth shock execute") {}

    bool IsActive() override;
};

class MaelstromWeapon5AndMediumAoeTrigger : public TwoTriggers
{
public:
    MaelstromWeapon5AndMediumAoeTrigger(PlayerbotAI* botAI) : TwoTriggers(botAI, "maelstrom weapon 5", "medium aoe") {}
};

class MaelstromWeapon4AndMediumAoeTrigger : public TwoTriggers
{
public:
    MaelstromWeapon4AndMediumAoeTrigger(PlayerbotAI* botAI) : TwoTriggers(botAI, "maelstrom weapon 4", "medium aoe") {}
};

class ChainLightningNoCdTrigger : public SpellNoCooldownTrigger
{
public:
    ChainLightningNoCdTrigger(PlayerbotAI* botAI) : SpellNoCooldownTrigger(botAI, "chain lightning") {}
};

// Healing Triggers

class EarthShieldOnMainTankTrigger : public BuffOnMainTankTrigger
{
public:
    EarthShieldOnMainTankTrigger(PlayerbotAI* botAI) : BuffOnMainTankTrigger(botAI, "earth shield", false) {}
};

// Totem Triggers

class TotemTrigger : public Trigger
{
public:
    TotemTrigger(PlayerbotAI* botAI, std::string const spell, uint32 attackerCount = 0)
        : Trigger(botAI, spell), attackerCount(attackerCount)
    {
    }

    bool IsActive() override;

protected:
    uint32 attackerCount;
};

class CallOfTheElementsTrigger : public Trigger
{
public:
    CallOfTheElementsTrigger(PlayerbotAI* botAI) : Trigger(botAI, "call of the elements") {}
    bool IsActive() override;
};

class TotemicRecallTrigger : public Trigger
{
public:
    TotemicRecallTrigger(PlayerbotAI* botAI) : Trigger(botAI, "totemic recall") {}
    bool IsActive() override;
};

class NoEarthTotemTrigger : public Trigger
{
public:
    NoEarthTotemTrigger(PlayerbotAI* botAI) : Trigger(botAI, "no earth totem") {}
    bool IsActive() override;
};

class NoFireTotemTrigger : public Trigger
{
public:
    NoFireTotemTrigger(PlayerbotAI* botAI) : Trigger(botAI, "no fire totem") {}
    bool IsActive() override;
};

class NoWaterTotemTrigger : public Trigger
{
public:
    NoWaterTotemTrigger(PlayerbotAI* botAI) : Trigger(botAI, "no water totem") {}
    bool IsActive() override;
};

class NoAirTotemTrigger : public Trigger
{
public:
    NoAirTotemTrigger(PlayerbotAI* botAI) : Trigger(botAI, "no air totem") {}
    bool IsActive() override;
};

// PvP: totems die to any AoE, pet or "attack enemy totem", and a kiting shaman leaves their 30 yd, so the
// maintenance triggers (no earth / fire / water / air totem, Call of the Elements) re-dropped totems ~7 times a
// minute in arenas (elemental: ~11 totem GCDs a minute with Tremor). In PvP combat they now fire at most once per
// PVP_TOTEM_MAINTENANCE_MS together; the tactical PvP totems (Tremor, Grounding, Earthbind) have their own
// triggers and are not throttled. Out of PvP (dungeons, quests) nothing changes.
bool PvpTotemMaintenanceAllowed(Player* bot);

template <class T>
class PvpThrottledTotemTrigger : public T
{
public:
    PvpThrottledTotemTrigger(PlayerbotAI* botAI) : T(botAI) {}
    bool IsActive() override { return T::IsActive() && PvpTotemMaintenanceAllowed(this->bot); }
};

class CallOfTheElementsAndEnemyWithinMeleeTrigger : public TwoTriggers
{
public:
    CallOfTheElementsAndEnemyWithinMeleeTrigger(PlayerbotAI* botAI) : TwoTriggers(botAI, "call of the elements", "enemy within melee") {}
};

// Set Strategy Assigned Totems

class SetTotemTrigger : public Trigger
{
public:
    // Template constructor: infers N (size of the id array) at compile time
    template <size_t N>
    SetTotemTrigger(PlayerbotAI* botAI, std::string const& spellName, const uint32 (&ids)[N], int actionButtonId)
        : Trigger(botAI, "set " + spellName)
        , totemSpellIds(ids)
        , totemSpellIdsCount(N)
        , actionButtonId(actionButtonId)
    {}
    bool IsActive() override;

private:
    uint32 const* totemSpellIds;
    size_t totemSpellIdsCount;
    int actionButtonId;
};

class SetStrengthOfEarthTotemTrigger : public SetTotemTrigger
{
public:
    SetStrengthOfEarthTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "strength of earth totem", STRENGTH_OF_EARTH_TOTEM, TOTEM_BAR_SLOT_EARTH) {}
};

class SetStoneskinTotemTrigger : public SetTotemTrigger
{
public:
    SetStoneskinTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "stoneskin totem", STONESKIN_TOTEM, TOTEM_BAR_SLOT_EARTH) {}
};

class SetTremorTotemTrigger : public SetTotemTrigger
{
public:
    SetTremorTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "tremor totem", TREMOR_TOTEM, TOTEM_BAR_SLOT_EARTH) {}
};

class SetEarthbindTotemTrigger : public SetTotemTrigger
{
public:
    SetEarthbindTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "earthbind totem", EARTHBIND_TOTEM, TOTEM_BAR_SLOT_EARTH) {}
};

class SetSearingTotemTrigger : public SetTotemTrigger
{
public:
    SetSearingTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "searing totem", SEARING_TOTEM, TOTEM_BAR_SLOT_FIRE) {}
};

class SetMagmaTotemTrigger : public SetTotemTrigger
{
public:
    SetMagmaTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "magma totem", MAGMA_TOTEM, TOTEM_BAR_SLOT_FIRE) {}
};

class SetFlametongueTotemTrigger : public SetTotemTrigger
{
public:
    SetFlametongueTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "flametongue totem", FLAMETONGUE_TOTEM, TOTEM_BAR_SLOT_FIRE) {}
};

class SetTotemOfWrathTrigger : public SetTotemTrigger
{
public:
    SetTotemOfWrathTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "totem of wrath", TOTEM_OF_WRATH, TOTEM_BAR_SLOT_FIRE) {}
};

class SetFrostResistanceTotemTrigger : public SetTotemTrigger
{
public:
    SetFrostResistanceTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "frost resistance totem", FROST_RESISTANCE_TOTEM, TOTEM_BAR_SLOT_FIRE) {}
};

class SetHealingStreamTotemTrigger : public SetTotemTrigger
{
public:
    SetHealingStreamTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "healing stream totem", HEALING_STREAM_TOTEM, TOTEM_BAR_SLOT_WATER) {}
};

class SetManaSpringTotemTrigger : public SetTotemTrigger
{
public:
    SetManaSpringTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "mana spring totem", MANA_SPRING_TOTEM, TOTEM_BAR_SLOT_WATER) {}
};

class SetCleansingTotemTrigger : public SetTotemTrigger
{
public:
    SetCleansingTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "cleansing totem", CLEANSING_TOTEM, TOTEM_BAR_SLOT_WATER) {}
};

class SetFireResistanceTotemTrigger : public SetTotemTrigger
{
public:
    SetFireResistanceTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "fire resistance totem", FIRE_RESISTANCE_TOTEM, TOTEM_BAR_SLOT_WATER) {}
};

class SetWrathOfAirTotemTrigger : public SetTotemTrigger
{
public:
    SetWrathOfAirTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "wrath of air totem", WRATH_OF_AIR_TOTEM, TOTEM_BAR_SLOT_AIR) {}
};

class SetWindfuryTotemTrigger : public SetTotemTrigger
{
public:
    SetWindfuryTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "windfury totem", WINDFURY_TOTEM, TOTEM_BAR_SLOT_AIR) {}
};

class SetNatureResistanceTotemTrigger : public SetTotemTrigger
{
public:
    SetNatureResistanceTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "nature resistance totem", NATURE_RESISTANCE_TOTEM, TOTEM_BAR_SLOT_AIR) {}
};

class SetGroundingTotemTrigger : public SetTotemTrigger
{
public:
    SetGroundingTotemTrigger(PlayerbotAI* botAI)
        : SetTotemTrigger(botAI, "grounding totem", GROUNDING_TOTEM, TOTEM_BAR_SLOT_AIR) {}
};

// ---- PvP: every trigger / target finder below is gated by ai::pvp::IsInPvpCombat, PvE is unchanged ----

// Restoration: Earth Shield holder for PvP (no tank in arena, so "earth shield on main tank" never fires): the
// partner the enemy focuses, else the lowest-health partner; never the shaman itself (Earth Shield and Water Shield
// are exclusive on one target). Keeps a single shield, moves it only when its holder is healthy and the focus is
// hurt, refreshes it when its charges run low. nullptr when there is nothing to do or a tank in the group owns it.
Unit* FindPvpEarthShieldTarget(PlayerbotAI* botAI);

// Enemy player in range carrying a high-value purgeable buff (Power Word: Shield, Ice Barrier, Hand of
// Protection / Freedom, Innervate, Power Infusion, Icy Veins, ...).
Unit* FindPvpPurgeTarget(PlayerbotAI* botAI);
// v54: the same with the purge action's backoff memory; `buffSpellId` gets the buff it goes for.
Unit* FindPvpPurgeTarget(PlayerbotAI* botAI, ai::pvp::OffensiveDispelMemory const* memory, uint32* buffSpellId);

// Weapon-melee player on the bot, unslowed and in Frost Shock range: kite it.
Unit* FindPvpFrostShockTarget(PlayerbotAI* botAI);

class PvpEarthShieldTrigger : public Trigger
{
public:
    PvpEarthShieldTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp earth shield") {}

    bool IsActive() override { return FindPvpEarthShieldTarget(botAI) != nullptr; }
};

class PvpPurgeTrigger : public Trigger
{
public:
    PvpPurgeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp purge") {}

    // Not for healers (not legacy): "pvp healer purge" purges below the heals instead.
    bool IsActive() override;
};

class PvpFrostShockTrigger : public Trigger
{
public:
    PvpFrostShockTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp frost shock") {}

    bool IsActive() override { return FindPvpFrostShockTarget(botAI) != nullptr; }
};

// An enemy player casts a control spell or a cast-time magic nuke at the bot or a nearby group member: drop
// Grounding Totem before it lands.
class PvpGroundingTotemTrigger : public Trigger
{
public:
    PvpGroundingTotemTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp grounding totem") {}

    bool IsActive() override;
};

// A nearby group member is feared / charmed / asleep, or an enemy fear class (warlock, priest) is near: Tremor
// Totem (the bot itself cannot cast while feared, so it is also pre-placed).
class PvpTremorTotemTrigger : public Trigger
{
public:
    PvpTremorTotemTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp tremor totem") {}

    bool IsActive() override;
};

// ---- PvP round 2 (every trigger here checks ai::pvp::IsInPvpCombat) ----

// Elemental / Restoration: an enemy weapon-melee player in melee on the shaman, not yet slowed / rooted / controlled,
// no Earthbind out and no Tremor Totem to keep -> Earthbind Totem (Icy Veins: keep melee off with Earthbind).
class PvpEarthbindTotemTrigger : public Trigger
{
public:
    PvpEarthbindTotemTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp earthbind totem") {}

    bool IsActive() override;
};

// Enhancement: 5 Maelstrom Weapon stacks while the shaman or a group member in range is below 45% -> instant
// Healing Wave instead of Lightning Bolt (Icy Veins Enhancement: heal with Maelstrom Weapon to keep the team alive).
class PvpMaelstromHealTrigger : public Trigger
{
public:
    PvpMaelstromHealTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp maelstrom heal") {}

    bool IsActive() override;
};

// Enhancement: enemy player melee on the shaman and health below 75% -> Shamanistic Rage as the defensive (30% less
// damage taken), not only at low health / medium mana.
class PvpShamanisticRageTrigger : public Trigger
{
public:
    PvpShamanisticRageTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp shamanistic rage") {}

    bool IsActive() override;
};

// ---- Caster comp fixes (5v5 telemetry: Resto 2.5 heals vs 6.7 Purges per match, Mana Tide 0.08 per match) ------
// Every trigger below is PvP only and stands down for legacy bots.

// A PVP_PURGE_BUFFS buff on `unit` (Magic).
bool HasPvpPurgeBuff(PlayerbotAI* botAI, Unit* unit);

// Healer shaman focused by the enemy (an enemy player aims at it) and below 60%: heal / shield itself first.
bool IsPvpShamanSelfPreservation(PlayerbotAI* botAI);

// Healer: "pvp purge" below the medium-health heals, held while a group member in range is below 60%.
class PvpHealerPurgeTrigger : public Trigger
{
public:
    PvpHealerPurgeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp healer purge") {}

    bool IsActive() override;
};

// Healer focused and below 60% (IsPvpShamanSelfPreservation) -> Nature's Swiftness.
class PvpShamanFocusedTrigger : public Trigger
{
public:
    PvpShamanFocusedTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp shaman focused") {}

    bool IsActive() override { return IsPvpShamanSelfPreservation(botAI); }
};

// ... and Nature's Swiftness up -> the instant Healing Wave on the shaman itself.
class PvpShamanFocusedSwiftnessTrigger : public Trigger
{
public:
    PvpShamanFocusedSwiftnessTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp shaman focused swiftness") {}

    bool IsActive() override;
};

// ... and no own Earth Shield on the shaman -> Earth Shield on itself (Water Shield and "pvp earth shield" wait).
class PvpShamanSelfEarthShieldTrigger : public Trigger
{
public:
    PvpShamanSelfEarthShieldTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp shaman self earth shield") {}

    bool IsActive() override;
};

// Healer below 50% mana in a fight, Mana Tide ready and not out ("medium mana" waits for 40%).
class PvpManaTideTrigger : public Trigger
{
public:
    PvpManaTideTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp mana tide") {}

    bool IsActive() override;
};
// ---- end caster comp fixes ------------------------------------------------------------------------------------------

// ---- PvP Hex (shared finder, PvpCcTarget.h): enemy healer first, else the melee on our healer / the shaman --------
inline ai::pvp::PvpCcOptions ShamanPvpHexOptions(bool healer)
{
    ai::pvp::PvpCcOptions options;
    if (healer)  // Restoration: only while nobody in range needs a heal
        options.gate = &ai::pvp::HealerHasTimeForCc;
    return options;
}
// ---- end PvP Hex ----------------------------------------------------------------------------------------------------

// ---- v47 Icy Veins audit, Elemental (PvP only, not legacy) ---------------------------------------------------

// Elemental Mastery just used (its 15 s haste buff is up) and Lava Burst on cooldown: Frost Shock the kill target while
// the instant Lava Burst is in flight.
class PvpElementalFrostShockFollowUpTrigger : public Trigger
{
public:
    PvpElementalFrostShockFollowUpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp elemental frost shock follow-up") {}

    bool IsActive() override;
};

// Elemental below 40% with no enemy melee player on it -> Lesser Healing Wave on itself (above 30% only while no
// healer of ours is able to heal it).
class PvpElementalSelfHealTrigger : public Trigger
{
public:
    PvpElementalSelfHealTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp elemental self heal") {}

    bool IsActive() override;
};
// ---- end v47 Icy Veins audit ---------------------------------------------------------------------------------------

#endif

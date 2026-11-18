/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PVPUTILS_H
#define PLAYERBOTS_PVPUTILS_H

#include <initializer_list>

#include "Player.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace ai::pvp
{
// Fighting players: an arena (preparation included), a duel in progress, or PvP combat with a player or a player's
// pet (battlegrounds and world PvP).
inline bool IsInPvpCombat(Player* bot)
{
    if (!bot || !bot->IsAlive())
        return false;

    if (bot->InArena())
        return true;

    if (bot->duel && bot->duel->State == DUEL_STATE_IN_PROGRESS)
        return true;

    return bot->GetCombatManager().HasPvPCombat();
}

// The harmful spell `caster` is casting or channeling at `target`, or nullptr.
inline Spell* GetHarmfulCastAt(Unit* caster, Unit* target)
{
    if (!caster || !target)
        return nullptr;

    for (CurrentSpellTypes type : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
    {
        Spell* spell = caster->GetCurrentSpell(type);
        if (spell && !spell->m_spellInfo->IsPositive() && spell->m_targets.GetUnitTarget() == target)
            return spell;
    }

    return nullptr;
}

// Auto-attackers (melee, hunters, pets) on `unit`: the physical pressure Hand of Protection answers. Casters never
// enter this set.
inline bool IsUnderPhysicalAttack(Unit* unit) { return unit && !unit->getAttackers().empty(); }
}  // namespace ai::pvp

// Hotfix 2026-11-18 (owner): a Sap is never broken - no PvP trinket / Every Man for Himself, no free native breaker
// (Berserker Rage ...): the bot waits it out. Config BotTactics.NoTrinketVsSap (default 1; re-read every 5 s).
#include <atomic>
#include "Config.h"
#include "GameTime.h"
namespace ai::pvp
{
inline bool IsSapped(Unit const* unit)
{
    return unit && (unit->HasAura(2070) || unit->HasAura(6770) || unit->HasAura(11297) || unit->HasAura(51724));
}

inline bool NoTrinketVsSapOn()
{
    static std::atomic<uint32> nextReadMs{0};
    static std::atomic<bool> value{true};
    uint32 const now = uint32(GameTime::GetGameTimeMS().count());
    if (now >= nextReadMs.load(std::memory_order_relaxed))
    {
        value.store(sConfigMgr->GetOption<bool>("BotTactics.NoTrinketVsSap", true, false), std::memory_order_relaxed);
        nextReadMs.store(now + 5000, std::memory_order_relaxed);
    }
    return value.load(std::memory_order_relaxed);
}

// `unit` is held by a Sap that must be sat out.
inline bool SapMustBeSatOut(Unit const* unit) { return IsSapped(unit) && NoTrinketVsSapOn(); }

// Hotfix 2026-11-18 (owner): no potions / healthstones / bandages (any consumable) and no Lay on Hands in a duel (duel
// only: arena, BG and world unchanged). Configs BotTactics.NoDuelPotions / BotTactics.NoDuelLoH (default 1, re-read every 5 s).
inline bool CachedBoolOption(std::atomic<uint32>& nextMs, std::atomic<bool>& value, char const* key)
{
    uint32 const now = uint32(GameTime::GetGameTimeMS().count());
    if (now >= nextMs.load(std::memory_order_relaxed))
    {
        value.store(sConfigMgr->GetOption<bool>(key, true, false), std::memory_order_relaxed);
        nextMs.store(now + 5000, std::memory_order_relaxed);
    }
    return value.load(std::memory_order_relaxed);
}

inline bool DuelNoConsumables(Player const* bot)
{
    static std::atomic<uint32> nextMs{0};
    static std::atomic<bool> value{true};
    return bot && bot->duel && CachedBoolOption(nextMs, value, "BotTactics.NoDuelPotions");
}

// `proto` may not be used by `bot` in a duel: potions / injectors and any other consumable, except bandages (everyone) and
// the healthstone of a warlock (its own class item)
inline bool DuelNoItem(Player const* bot, ItemTemplate const* proto)
{
    if (!DuelNoConsumables(bot) || !proto || proto->Class != ITEM_CLASS_CONSUMABLE || proto->SubClass == ITEM_SUBCLASS_BANDAGE)
        return false;

    return !(bot->getClass() == CLASS_WARLOCK && proto->Name1.find("Healthstone") != std::string::npos);
}

inline bool DuelNoSpell(Player const* bot, uint32 spellId)
{
    // Lay on Hands, ranks 1-5
    if (!bot || !bot->duel || (spellId != 633 && spellId != 2800 && spellId != 10310 && spellId != 27154 && spellId != 48788))
        return false;

    static std::atomic<uint32> nextMs{0};
    static std::atomic<bool> value{true};
    return CachedBoolOption(nextMs, value, "BotTactics.NoDuelLoH");
}
}  // namespace ai::pvp

// ---- Paladin / Death Knight PvP helpers -------------------------------------------------------------------------
#include "SpellAuraEffects.h"

namespace ai::pvp
{
// A harmful loss-of-control aura on `unit` (stun, incapacitate, polymorph, fear, charm, root, silence) that a dispel
// of `dispelMask` (SpellInfo::GetDispelMask(DISPEL_MAGIC) | ...) can remove.
inline bool HasDispellableControl(Unit* unit, uint32 dispelMask)
{
    if (!unit)
        return false;

    for (AuraType type : {SPELL_AURA_MOD_STUN, SPELL_AURA_MOD_FEAR, SPELL_AURA_MOD_CONFUSE, SPELL_AURA_MOD_CHARM,
                          SPELL_AURA_MOD_ROOT, SPELL_AURA_MOD_SILENCE, SPELL_AURA_MOD_PACIFY_SILENCE})
    {
        for (AuraEffect const* effect : unit->GetAuraEffectsByType(type))
        {
            SpellInfo const* info = effect->GetSpellInfo();
            if (info && !info->IsPositive() && (info->GetDispelMask() & dispelMask))
                return true;
        }
    }

    return false;
}

// Magic damage-over-time effects ticking on `unit`.
inline uint8 CountMagicPeriodicDamage(Unit* unit)
{
    if (!unit)
        return 0;

    uint8 count = 0;
    for (AuraEffect const* effect : unit->GetAuraEffectsByType(SPELL_AURA_PERIODIC_DAMAGE))
        if (effect->GetSpellInfo()->GetSchoolMask() & SPELL_SCHOOL_MASK_MAGIC)
            ++count;

    return count;
}
}  // namespace ai::pvp
// ---- end Paladin / Death Knight PvP helpers ---------------------------------------------------------------------

// ---- Warrior / Rogue / Druid / Shaman PvP helpers ---------------------------------------------------------------
#include "Group.h"
#include "ObjectAccessor.h"

namespace ai::pvp
{
// `info` takes control away: stun, fear, polymorph/hex, cyclone, sleep, charm, horror, silence.
inline bool IsLossOfControlSpell(SpellInfo const* info)
{
    if (!info)
        return false;

    constexpr uint64 CONTROL_MECHANICS = (1ULL << MECHANIC_STUN) | (1ULL << MECHANIC_FEAR) |
                                         (1ULL << MECHANIC_POLYMORPH) | (1ULL << MECHANIC_BANISH) |
                                         (1ULL << MECHANIC_SLEEP) | (1ULL << MECHANIC_CHARM) |
                                         (1ULL << MECHANIC_HORROR) | (1ULL << MECHANIC_SILENCE) |
                                         (1ULL << MECHANIC_SAPPED) | (1ULL << MECHANIC_DISORIENTED);
    if (info->GetAllEffectsMechanicMask() & CONTROL_MECHANICS)
        return true;

    for (SpellEffectInfo const& effect : info->Effects)
    {
        switch (effect.ApplyAuraName)
        {
            case SPELL_AURA_MOD_STUN:
            case SPELL_AURA_MOD_FEAR:
            case SPELL_AURA_MOD_CONFUSE:
            case SPELL_AURA_MOD_CHARM:
            case SPELL_AURA_MOD_SILENCE:
            case SPELL_AURA_MOD_PACIFY_SILENCE:
                return true;
            default:
                break;
        }
    }

    return false;
}

// `enemy` is aiming at `unit`: its melee victim or its selected target.
inline bool IsTargeting(Unit* enemy, Unit* unit)
{
    return enemy && unit && (enemy->GetVictim() == unit || enemy->GetTarget() == unit->GetGUID());
}

// Living hostile players (and their pets) among `enemies` aiming at `unit`.
inline uint8 CountEnemiesTargeting(Player* bot, Unit* unit, GuidVector const& enemies)
{
    uint8 count = 0;
    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = ObjectAccessor::GetUnit(*bot, guid);
        if (enemy && enemy->IsAlive() && enemy->IsHostileTo(bot) && IsTargeting(enemy, unit))
            ++count;
    }

    return count;
}

// The group member within `range` that most of `enemies` aim at (ties: lower health), the bot itself only when
// `includeSelf`. nullptr when nobody in range is targeted.
inline Player* FindMostTargetedMember(Player* bot, GuidVector const& enemies, float range, bool includeSelf)
{
    Player* best = nullptr;
    uint8 bestCount = 0;

    auto consider = [&](Player* member)
    {
        uint8 count = CountEnemiesTargeting(bot, member, enemies);
        if (!count)
            return;

        if (!best || count > bestCount || (count == bestCount && member->GetHealthPct() < best->GetHealthPct()))
        {
            best = member;
            bestCount = count;
        }
    };

    if (includeSelf)
        consider(bot);

    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == bot || !member->IsAlive() || !member->IsInMap(bot) ||
                bot->GetExactDist2d(member) > range)
                continue;

            consider(member);
        }
    }

    return best;
}
}  // namespace ai::pvp
// ---- end Warrior / Rogue / Druid / Shaman PvP helpers -----------------------------------------------------------

// ---- Mage / Warlock / Priest / Hunter PvP helpers ---------------------------------------------------------------
#include <cstring>
#include "Pet.h"
#include "SpellAuras.h"

namespace ai::pvp
{
// `unit` cannot keep pace with a running target: rooted, frozen, stunned, feared, confused or snared.
inline bool IsMovementImpaired(Unit* unit)
{
    if (!unit)
        return false;

    return unit->HasRootAura() || unit->isFrozen() || unit->HasAuraType(SPELL_AURA_MOD_STUN) ||
           unit->HasAuraType(SPELL_AURA_MOD_FEAR) || unit->HasAuraType(SPELL_AURA_MOD_CONFUSE) ||
           unit->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED);
}

// `unit` is already under hard control (stun, fear, incapacitate/confuse, root/freeze): no point controlling it again.
inline bool IsHardControlled(Unit* unit)
{
    if (!unit)
        return false;

    return unit->HasRootAura() || unit->isFrozen() || unit->HasAuraType(SPELL_AURA_MOD_STUN) ||
           unit->HasAuraType(SPELL_AURA_MOD_FEAR) || unit->HasAuraType(SPELL_AURA_MOD_CONFUSE);
}

// The next application of a `group` control on `target` lands at full or half duration (core-tracked DR).
inline bool DrAllows(Unit* target, DiminishingGroup group)
{
    return target && target->GetDiminishing(group) < DIMINISHING_LEVEL_3;
}

// Closest enemy player within `range` yards that auto-attacks `bot` (melee on the bot). `impairedOnly`: only one that
// is rooted / snared / controlled, so running away actually gains distance.
inline Unit* FindEnemyPlayerOnBot(Player* bot, float range, bool impairedOnly = false)
{
    if (!bot)
        return nullptr;

    Unit* closest = nullptr;
    float closestDistance = range;
    for (Unit* attacker : bot->getAttackers())
    {
        if (!attacker || !attacker->IsAlive() || !attacker->IsPlayer() || attacker->GetVictim() != bot ||
            !attacker->IsInWorld() || attacker->GetMapId() != bot->GetMapId())
            continue;

        float const distance = bot->GetDistance(attacker);
        if (distance > closestDistance)
            continue;

        // Kiting only gains on a melee: an enemy caster that is merely slowed and auto-attacks without meleeing
        // (bots call Attack(target, false)) is not a reason to step away and stop casting.
        if (impairedOnly && (!IsMovementImpaired(attacker) || !attacker->HasUnitState(UNIT_STATE_MELEE_ATTACKING)))
            continue;

        closest = attacker;
        closestDistance = distance;
    }

    return closest;
}

// Enemy buffs worth a dispel / Spellsteal / Tranquilizing Shot in PvP (English DBC names; whether the aura is
// actually Magic and stealable is checked by FindHighValueMagicBuff).
inline bool IsHighValueBuff(SpellInfo const* info)
{
    static char const* const HIGH_VALUE_BUFFS[] = {
        "Power Word: Shield", "Pain Suppression", "Guardian Spirit", "Power Infusion", "Fear Ward", "Renew",
        "Prayer of Mending", "Ice Barrier", "Icy Veins", "Arcane Power", "Presence of Mind", "Combustion",
        "Mana Shield", "Fire Ward", "Frost Ward", "Innervate", "Lifebloom", "Rejuvenation", "Regrowth",
        "Nature's Swiftness", "Earth Shield", "Riptide", "Elemental Mastery", "Tidal Force", "Heroism", "Bloodlust",
        "Hand of Freedom", "Hand of Protection", "Hand of Sacrifice", "Divine Plea", "Divine Favor",
        "Divine Illumination", "Sacred Shield", "Aura Mastery", "Avenging Wrath", "Shadow Ward", "Fel Armor",
        // v51 (hunter video notes): the Voidwalker's Sacrifice absorb on its warlock, Tranquilizing Shot / Purge it.
        "Sacrifice"};

    char const* name = info ? info->SpellName[0] : nullptr;
    if (!name)
        return false;

    for (char const* buff : HIGH_VALUE_BUFFS)
        if (!std::strcmp(name, buff))
            return true;

    return false;
}

// A positive, non-passive Magic aura from IsHighValueBuff on `target` with at least `minDurationMs` left (permanent
// auras count), or nullptr. `stealable`: also skip auras Spellsteal cannot take.
inline Aura* FindHighValueMagicBuff(Unit* target, bool stealable, int32 minDurationMs = 3000)
{
    if (!target)
        return nullptr;

    for (auto const& applied : target->GetAppliedAuras())
    {
        AuraApplication const* app = applied.second;
        if (!app || !app->IsPositive())
            continue;

        Aura* aura = app->GetBase();
        if (!aura || aura->IsPassive() || aura->IsRemoved())
            continue;

        SpellInfo const* info = aura->GetSpellInfo();
        if (!info || info->Dispel != DISPEL_MAGIC)
            continue;

        if (stealable && info->HasAttribute(SPELL_ATTR4_CANNOT_BE_STOLEN))
            continue;

        int32 const duration = aura->GetDuration();
        if (duration >= 0 && duration < minDurationMs)
            continue;

        if (IsHighValueBuff(info))
            return aura;
    }

    return nullptr;
}
}  // namespace ai::pvp
// ---- end Mage / Warlock / Priest / Hunter PvP helpers -----------------------------------------------------------

// ---- round 2 casters: Mage / Warlock / Priest / Shaman / Druid / Holy Paladin PvP helpers -------------------------
#include "Group.h"
#include "ObjectAccessor.h"
#include "SpellMgr.h"
#include <vector>

namespace ai::pvp
{
// First living enemy player from `enemies` ("nearest enemy players") on the bot's map, within `range` yards and in
// line of sight, that `accept(Player*)` takes, or nullptr.
template <typename Accept>
inline Player* FindEnemyPlayerInRange(Player* bot, GuidVector const& enemies, float range, Accept accept)
{
    if (!bot)
        return nullptr;

    for (ObjectGuid const& guid : enemies)
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsInWorld() || enemy->GetMapId() != bot->GetMapId() ||
            !enemy->IsHostileTo(bot) || bot->GetDistance(enemy) > range || !bot->IsWithinLOSInMap(enemy))
            continue;

        if (accept(enemy))
            return enemy;
    }

    return nullptr;
}

// The control `info` applies lands on `target` at full or half duration (core DR group; no DR group = always).
inline bool DrAllowsSpell(Unit* target, SpellInfo const* info)
{
    if (!target || !info)
        return false;

    DiminishingGroup const group = GetDiminishingReturnsGroupForSpell(info, false);
    return group == DIMINISHING_NONE || DrAllows(target, group);
}

// Living enemy players auto-attacking `unit` (its melee victim is `unit`).
inline uint8 CountPlayerMeleeOn(Unit* unit)
{
    if (!unit)
        return 0;

    uint8 count = 0;
    for (Unit* attacker : unit->getAttackers())
        if (attacker && attacker->IsAlive() && attacker->IsPlayer() && attacker->GetVictim() == unit)
            ++count;

    return count;
}

// The bot (when `includeSelf`) and living group members on its map within `range` yards, in group order.
inline std::vector<Player*> GroupMembersInRange(Player* bot, float range, bool includeSelf)
{
    std::vector<Player*> members;
    if (!bot)
        return members;

    if (includeSelf && bot->IsAlive())
        members.push_back(bot);

    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == bot || !member->IsAlive() || !member->IsInWorld() || !member->IsInMap(bot) ||
                bot->GetDistance(member) > range)
                continue;

            members.push_back(member);
        }
    }

    return members;
}
}  // namespace ai::pvp
// ---- end round 2 casters PvP helpers ------------------------------------------------------------------------------

// ---- round 2 melee PvP helpers (Warrior / Rogue / Hunter / Death Knight / Retribution / Feral) --------------------
#include "ObjectAccessor.h"

namespace ai::pvp
{
// `bot` has the rage / energy / runic power / mana / focus for `info` (PlayerbotAI::CanCastSpell skips power).
inline bool HasPowerForSpell(Player* bot, SpellInfo const* info)
{
    return bot && info &&
           int32(bot->GetPower(Powers(info->PowerType))) >= info->CalcPowerCost(bot, info->GetSchoolMask());
}

// A healing-reduction debuff (Mortal Strike, Aimed Shot, Wound Poison, Furious Attacks...) is on `unit`.
inline bool HasHealingReduction(Unit* unit)
{
    if (!unit)
        return false;

    for (AuraEffect const* effect : unit->GetAuraEffectsByType(SPELL_AURA_MOD_HEALING_PCT))
        if (effect->GetAmount() < 0)
            return true;

    return false;
}

// Closest living, uncontrolled enemy player auto-attacking `victim`, within `range` yards of `bot`; `exclude` (e.g.
// the bot's own kill target) is skipped. nullptr when none.
inline Unit* FindEnemyPlayerMeleeing(Player* bot, Unit* victim, float range, Unit* exclude = nullptr)
{
    if (!bot || !victim)
        return nullptr;

    Unit* closest = nullptr;
    float closestDistance = range;
    for (Unit* attacker : victim->getAttackers())
    {
        if (!attacker || attacker == exclude || !attacker->IsAlive() || !attacker->IsPlayer() ||
            attacker->GetVictim() != victim || !attacker->IsInWorld() || attacker->GetMapId() != bot->GetMapId() ||
            IsHardControlled(attacker))
            continue;

        float const distance = bot->GetDistance(attacker);
        if (distance > closestDistance)
            continue;

        closest = attacker;
        closestDistance = distance;
    }

    return closest;
}

// Living enemy players among `enemies` within `range` yards of `bot`; `unimpairedOnly`: only those not yet rooted,
// snared or controlled.
inline uint8 CountEnemyPlayersNear(Player* bot, GuidVector const& enemies, float range, bool unimpairedOnly)
{
    uint8 count = 0;
    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = ObjectAccessor::GetUnit(*bot, guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsPlayer() || !enemy->IsHostileTo(bot) ||
            bot->GetDistance(enemy) > range)
            continue;

        if (unimpairedOnly && IsMovementImpaired(enemy))
            continue;

        ++count;
    }

    return count;
}

// An enemy among `enemies` is casting a loss-of-control spell (polymorph, fear, cyclone, hex...) at `unit` that lands
// within `maxRemainingMs`.
inline bool IsControlCastLanding(Player* bot, Unit* unit, GuidVector const& enemies, int32 maxRemainingMs)
{
    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = ObjectAccessor::GetUnit(*bot, guid);
        if (!enemy || !enemy->IsAlive())
            continue;

        Spell* spell = GetHarmfulCastAt(enemy, unit);
        if (!spell || !IsLossOfControlSpell(spell->m_spellInfo))
            continue;

        if (spell->GetCastTimeRemaining() <= maxRemainingMs)
            return true;
    }

    return false;
}

// `unit` is stealthed (Stealth, Prowl, Vanish). Shadow Dance is not a stealth aura and does not count.
inline bool IsStealthed(Unit* unit) { return unit && unit->HasAuraType(SPELL_AURA_MOD_STEALTH); }
}  // namespace ai::pvp
// ---- end round 2 melee PvP helpers --------------------------------------------------------------------------------

// ---- round 3 PvP helpers (arena telemetry v24) --------------------------------------------------------------------
#include "DBCStores.h"

namespace ai::pvp
{
constexpr float CURE_HOLD_RANGE = 40.0f;   // healing range of every healer
constexpr float CURE_HOLD_HEALTH = 60.0f;  // a member below this gets the global cooldown instead of a cure

// PvP: a cure of `dispelType` on `target` would only cost a global cooldown that healing needs. Cures sit at
// ACTION_DISPEL (50), above every heal (ACTION_CRITICAL_HEAL = 30), and the telemetry showed healers dying while
// re-cleansing Deadly Poison / Frost Fever / Blood Plague on themselves every 1-2 s. Held while:
//  - a group member in range (the bot included) is below CURE_HOLD_HEALTH, or
//  - it is a disease / poison and an enemy player is meleeing `target` (the next strike reapplies it).
// Never held when the cure frees `target` from loss of control (polymorph, fear, Hammer of Justice, Frost Nova,
// silence, Wyvern Sting...). Outside PvP nothing is held.
inline bool ShouldHoldCure(Player* bot, Unit* target, uint32 dispelType)
{
    if (!bot || !target || !IsInPvpCombat(bot) || dispelType >= DISPEL_MAX)
        return false;

    if (HasDispellableControl(target, SpellInfo::GetDispelMask(DispelType(dispelType))))
        return false;

    for (Player* member : GroupMembersInRange(bot, CURE_HOLD_RANGE, true))
        if (member->GetHealthPct() < CURE_HOLD_HEALTH)
            return true;

    return (dispelType == DISPEL_DISEASE || dispelType == DISPEL_POISON) && CountPlayerMeleeOn(target) > 0;
}

// A NeedCureTrigger / PartyMemberNeedCureTrigger (or a class subclass of one) that stands down per ShouldHoldCure.
// Used by the class AiObjectContexts: `new ai::pvp::PvpHeldCure<CleanseCureDiseaseTrigger>(botAI)`.
template <class CureTrigger>
class PvpHeldCure : public CureTrigger
{
public:
    using CureTrigger::CureTrigger;

    bool IsActive() override
    {
        if (this->botAI->IsLegacyPvp())  // A/B bench: v22 had no cure hold
            return CureTrigger::IsActive();

        return CureTrigger::IsActive() && !ShouldHoldCure(this->bot, this->GetTarget(), this->dispelType);
    }
};

// The death knight has the ready runes `info` costs (death runes cover a missing blood / frost / unholy rune). Mirrors
// Spell::CheckRuneCost without spell mods; PlayerbotAI::CanCastSpell skips every power check, runes included.
inline bool HasRunesFor(Player* bot, SpellInfo const* info)
{
    if (!bot || !info)
        return false;

    if (info->PowerType != POWER_RUNE || !info->RuneCostID)
        return true;

    SpellRuneCostEntry const* src = sSpellRuneCostStore.LookupEntry(info->RuneCostID);
    if (!src || src->NoRuneCost())
        return true;

    // Indexed by RuneType (blood, unholy, frost) like Spell::CheckRuneCost.
    int32 cost[RUNE_DEATH] = {int32(src->RuneCost[0]), int32(src->RuneCost[1]), int32(src->RuneCost[2])};
    int32 readyDeath = 0;
    for (uint8 i = 0; i < MAX_RUNES; ++i)
    {
        if (bot->GetRuneCooldown(i))
            continue;

        RuneType const rune = bot->GetCurrentRune(i);
        if (rune == RUNE_DEATH)
            ++readyDeath;
        else if (cost[rune] > 0)
            --cost[rune];
    }

    int32 missing = 0;
    for (int32 left : cost)
        if (left > 0)
            missing += left;

    return missing <= readyDeath;
}

// Living hostile players among `enemies` within `radius` yards of `center` (`center` itself counts when it is one).
inline uint8 CountEnemyPlayersAround(Player* bot, Unit* center, GuidVector const& enemies, float radius)
{
    if (!bot || !center)
        return 0;

    uint8 count = 0;
    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = ObjectAccessor::GetUnit(*bot, guid);
        if (enemy && enemy->IsAlive() && enemy->IsPlayer() && enemy->IsHostileTo(bot) && enemy->IsInMap(center) &&
            center->GetExactDist2d(enemy) <= radius)
            ++count;
    }

    return count;
}
}  // namespace ai::pvp
// ---- end round 3 PvP helpers --------------------------------------------------------------------------------------

// ---- cross-class PvP reflexes (reflect / grounding, CC landing, interrupt timing, totems, decoys) ------------------
#include <algorithm>
#include <limits>

namespace ai::pvp
{
constexpr uint32 SPELL_REFLECTION_AURA = 23920;                 // Spell Reflection
constexpr uint32 IMPROVED_SPELL_REFLECTION_PARTY_AURA = 59725;  // Improved Spell Reflection (party copy)
constexpr uint32 NPC_MIRROR_IMAGE_ENTRY = 31216;
constexpr uint32 GROUNDING_TOTEM_SPELL = 8177;
constexpr uint32 TREMOR_TOTEM_SPELL = 8143;
constexpr uint32 CLEANSING_TOTEM_SPELL = 8170;
constexpr uint32 EARTHBIND_TOTEM_SPELL = 2484;

// `info` has a cast bar or is channeled: the casts a reflect, a grounding totem or an incoming control wastes.
inline bool HasCastBar(Player* bot, SpellInfo const* info)
{
    return bot && info && (info->IsChanneled() || info->CalcCastTime(bot) > 0);
}

// `info` cast at `target` would be reflected (Spell Reflection or another reflect aura). Mirrors the core's
// Spell::m_canReflect for the spell side; the reflect chance is not rolled, any reflect aura counts.
inline bool WouldBeReflected(Unit* target, SpellInfo const* info)
{
    if (!target || !info || info->DmgClass != SPELL_DAMAGE_CLASS_MAGIC || info->IsPositive() || info->IsPassive() ||
        info->HasAttribute(SPELL_ATTR0_IS_ABILITY) || info->HasAttribute(SPELL_ATTR1_NO_REFLECTION) ||
        info->HasAttribute(SPELL_ATTR0_NO_IMMUNITIES))
        return false;

    return target->HasAura(SPELL_REFLECTION_AURA) || target->HasAura(IMPROVED_SPELL_REFLECTION_PARTY_AURA) ||
           target->GetTotalAuraModifier(SPELL_AURA_REFLECT_SPELLS) > 0 ||
           target->GetTotalAuraModifierByMiscMask(SPELL_AURA_REFLECT_SPELLS_SCHOOL, info->GetSchoolMask()) >= 50;
}

// `info` cast at `target` would be eaten by an enemy Grounding Totem: its spell magnet area aura sits on `target`
// (Unit::GetMagicHitRedirectTarget).
inline bool WouldBeGrounded(Unit* target, SpellInfo const* info)
{
    return target && info && !info->IsPositive() && info->CanBeRedirectedBySpellMagnet() &&
           target->HasAuraType(SPELL_AURA_SPELL_MAGNET);
}

// A cast-bar harmful spell at a hostile player that is reflecting or grounded only feeds the enemy. Instants are left
// alone: they are the cheap way to eat the reflect or the totem.
inline bool IsWastedIntoReflect(Player* bot, Unit* target, SpellInfo const* info)
{
    if (!bot || !target || !info || target == bot || !target->IsPlayer() || !target->IsHostileTo(bot))
        return false;

    return HasCastBar(bot, info) && (WouldBeReflected(target, info) || WouldBeGrounded(target, info));
}

// Milliseconds until the first loss-of-control cast (polymorph, fear, seduction, hex, cyclone...) from a hostile
// player in `enemies`, or from that player's pet, lands on `bot`; INT32_MAX when none is coming. Casts `bot` is
// immune to, or that a friendly Grounding Totem will take, are skipped.
inline int32 ControlCastLandingMs(Player* bot, GuidVector const& enemies)
{
    int32 landing = std::numeric_limits<int32>::max();
    if (!bot)
        return landing;

    bool const grounded = bot->HasAuraType(SPELL_AURA_SPELL_MAGNET);
    auto consider = [&](Unit* caster)
    {
        if (!caster || !caster->IsAlive() || !caster->IsInMap(bot))
            return;

        Spell* spell = caster->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!spell || spell->getState() != SPELL_STATE_PREPARING || spell->m_targets.GetUnitTarget() != bot)
            return;

        SpellInfo const* info = spell->m_spellInfo;
        if (!IsLossOfControlSpell(info) || bot->IsImmunedToSpell(info) ||
            (grounded && info->CanBeRedirectedBySpellMagnet()))
            return;

        landing = std::min(landing, std::max<int32>(0, spell->GetCastTimeRemaining()));
    };

    for (ObjectGuid const& guid : enemies)
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (!enemy || !enemy->IsHostileTo(bot))
            continue;

        consider(enemy);
        consider(enemy->GetPet());
    }

    return landing;
}

constexpr int32 CONTROL_LANDING_MARGIN_MS = 150;  // server tick + latency between our cast end and theirs

// `info`'s cast bar cannot finish before an incoming control cast lands on `bot`: the cast would be lost.
inline bool CastLostToIncomingControl(Player* bot, SpellInfo const* info, GuidVector const& enemies)
{
    if (!bot || !info || info->IsChanneled())
        return false;

    int32 const castTime = info->CalcCastTime(bot);
    if (castTime <= 0)
        return false;

    int32 const landing = ControlCastLandingMs(bot, enemies);
    return landing != std::numeric_limits<int32>::max() && castTime + CONTROL_LANDING_MARGIN_MS > landing;
}

constexpr int32 INTERRUPT_LONG_CAST_MS = 1500;   // shorter casts are interrupted on sight
constexpr float INTERRUPT_CAST_ELAPSED = 0.40f;  // part of a long cast bar that must pass before the interrupt
constexpr float INTERRUPT_HEAL_URGENT_PCT = 30.0f;

// PvP interrupt timing against `caster`: channels and casts under 1.5 s at once; longer casts only after 40% of the
// bar (a fake cast is cancelled before that), unless it is a heal on a target under 30% health.
inline bool InterruptTimingAllows(Unit* caster)
{
    if (!caster)
        return false;

    if (caster->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        return true;

    Spell* spell = caster->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!spell)
        return true;

    int32 const total = spell->GetCastTime();
    if (total < INTERRUPT_LONG_CAST_MS)
        return true;

    SpellInfo const* info = spell->m_spellInfo;
    if (info && info->IsPositive() &&
        (info->HasEffect(SPELL_EFFECT_HEAL) || info->HasEffect(SPELL_EFFECT_HEAL_PCT) ||
         info->HasAura(SPELL_AURA_PERIODIC_HEAL)))
    {
        // Resolve the heal target by GUID: the raw m_targets pointer can dangle once that unit left the map
        // (bench crash 2026-11-10 15:15, GetHealthPct on a freed unit from EnemyHealerTargetValue).
        Unit* healed = nullptr;
        if (ObjectGuid const healedGuid = spell->m_targets.GetUnitTargetGUID())
            healed = ObjectAccessor::GetUnit(*caster, healedGuid);
        if (!healed)
            healed = caster;

        if (healed->GetHealthPct() < INTERRUPT_HEAL_URGENT_PCT)
            return true;
    }

    int32 const elapsed = total - spell->GetCastTimeRemaining();
    return elapsed >= int32(total * INTERRUPT_CAST_ELAPSED);
}

// Kill priority of an enemy player's Grounding / Tremor / Cleansing / Earthbind totem (higher first), 0 for any other
// unit. Grounding leads for casters (it eats their spells), Tremor otherwise.
inline uint8 EnemyTotemPriority(Player* bot, Unit* unit, bool caster)
{
    if (!bot || !unit || !unit->IsTotem() || !unit->IsAlive() || !unit->IsHostileTo(bot))
        return 0;

    Unit* owner = unit->GetOwner();
    if (!owner || !owner->IsPlayer())
        return 0;

    switch (unit->GetUInt32Value(UNIT_CREATED_BY_SPELL))
    {
        case GROUNDING_TOTEM_SPELL:
            return caster ? 5 : 3;
        case TREMOR_TOTEM_SPELL:
            return 4;
        case CLEANSING_TOTEM_SPELL:
            return 2;
        case EARTHBIND_TOTEM_SPELL:
            return 1;
        default:
            return 0;
    }
}

// The living mage behind `unit` when `unit` is a Mirror Image, else nullptr.
inline Player* MirrorImageOwner(Unit* unit)
{
    if (!unit || unit->IsPlayer() || unit->GetEntry() != NPC_MIRROR_IMAGE_ENTRY)
        return nullptr;

    Unit* owner = unit->GetOwner();
    Player* mage = owner ? owner->ToPlayer() : nullptr;
    return mage && mage->IsAlive() ? mage : nullptr;
}

// `unit` is a player that cast Feign Death within the last `withinMs` milliseconds and is still feigning.
inline bool JustFeignedDeath(Unit* unit, int32 withinMs)
{
    if (!unit || !unit->IsPlayer() || !unit->IsAlive())
        return false;

    for (AuraEffect const* effect : unit->GetAuraEffectsByType(SPELL_AURA_FEIGN_DEATH))
    {
        Aura const* aura = effect->GetBase();
        if (aura && !aura->IsPermanent() && aura->GetMaxDuration() - aura->GetDuration() <= withinMs)
            return true;
    }

    return false;
}
}  // namespace ai::pvp
// ---- end cross-class PvP reflexes ---------------------------------------------------------------------------------

// ---- PvP aura categories: cleanse ASAP, do-not-dispel, do-not-heal, own team's CC, immunities -----------------------
// WotLK 3.3.5 ids (spell_names.tsv). Every caller gates on IsInPvpCombat and !IsLegacyPvp.

namespace ai::pvp
{
constexpr uint32 SPELL_CYCLONE = 33786;
constexpr uint32 SPELL_ICE_BLOCK = 45438;
constexpr uint32 SPELL_DIVINE_SHIELD = 642;
constexpr uint32 SPELL_DETERRENCE = 19263;
constexpr uint32 SPELL_ANTI_MAGIC_SHELL = 48707;
constexpr uint32 SPELL_CLOAK_OF_SHADOWS = 31224;

// Do-not-dispel: Unstable Affliction (ranks 1-5, plus the 43522 / 65813 variants). Dispelling it silences the
// dispeller for 5 s and deals heavy shadow damage (31117). A magic dispel removes a random dispellable aura, so a
// target carrying UA is not magic-dispelled at all in PvP. (Vampiric Touch has no dispel backlash in 3.3.5.)
inline bool HasUnstableAffliction(Unit* unit)
{
    if (!unit)
        return false;

    for (uint32 spellId : {30108u, 30404u, 30405u, 43522u, 47841u, 47843u, 65813u})
        if (unit->HasAura(spellId))
            return true;

    return false;
}

// Cleanse ASAP: a harmful aura of `dispelMask` that takes control away (polymorph, fear, Psychic Scream, Seduction,
// Howl of Terror, Repentance, Hammer of Justice, Freezing Trap, Deep Freeze, silences, Hex, Wyvern Sting...), or a
// root (Frost Nova, Entangling Roots) when `rootsCount` (a melee partner).
inline bool HasUrgentDispel(Unit* unit, uint32 dispelMask, bool rootsCount)
{
    if (!unit)
        return false;

    for (auto const& [spellId, application] : unit->GetAppliedAuras())
    {
        Aura const* aura = application->GetBase();
        SpellInfo const* info = aura->GetSpellInfo();
        if (application->IsPositive() || aura->IsPassive() || !(info->GetDispelMask() & dispelMask))
            continue;

        if (IsLossOfControlSpell(info) || (rootsCount && info->HasAura(SPELL_AURA_MOD_ROOT)))
            return true;
    }

    return false;
}

// Do-not-heal: Cyclone makes the member immune to healing; Ice Block / Divine Shield members take no damage, so a heal
// on them only matters when nobody else needs one.
inline bool IsHealImmune(Unit* unit) { return unit && unit->HasAura(SPELL_CYCLONE); }
inline bool IsDamageImmuneTurtle(Unit* unit)
{
    return unit && (unit->HasAura(SPELL_ICE_BLOCK) || unit->HasAura(SPELL_DIVINE_SHIELD));
}

// Our side (the bot, its group / raid, its battleground team, or their pets) holds `target` in a control that damage
// breaks (Polymorph, Hex, Repentance, Sap, Gouge, Blind, Freezing Trap, Wyvern Sting, Scatter Shot) or a fear
// (Fear, Seduction, Psychic Scream, Howl of Terror: damage-capped). Controls with under 1 s left are ignored.
inline bool HasTeamBreakableControl(Player* bot, Unit* target)
{
    if (!bot || !target)
        return false;

    for (auto const& [spellId, application] : target->GetAppliedAuras())
    {
        Aura const* aura = application->GetBase();
        SpellInfo const* info = aura->GetSpellInfo();
        if (application->IsPositive() || aura->IsPassive() || (!aura->IsPermanent() && aura->GetDuration() < 1000))
            continue;

        bool const fear = info->HasAura(SPELL_AURA_MOD_FEAR);
        if (!fear && !((info->AuraInterruptFlags & AURA_INTERRUPT_FLAG_TAKE_DAMAGE) && IsLossOfControlSpell(info)))
            continue;

        Unit* caster = aura->GetCaster();
        Player* owner = caster ? caster->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        if (owner && (bot->IsInSameRaidWith(owner) ||
                      (bot->InBattleground() && owner->GetBgTeamId() == bot->GetBgTeamId())))
            return true;
    }

    return false;
}

// `target` takes nothing from the bot's main damage: physical (`spellDamage` false: melee, hunters) or spells (casters).
// Divine Shield, Ice Block, Cyclone and Hand of Protection show as school immunity; Deterrence parries / deflects
// frontal attacks and spells; Anti-Magic Shell and Cloak of Shadows soak / resist spells.
inline bool IsImmuneToBotDamage(Unit* target, bool spellDamage)
{
    if (!target)
        return false;

    if (target->HasAura(SPELL_DETERRENCE) || target->HasAura(SPELL_CYCLONE))
        return true;

    if (spellDamage)
        return target->IsImmunedToDamage(SPELL_SCHOOL_MASK_MAGIC) || target->HasAura(SPELL_ANTI_MAGIC_SHELL) ||
               target->HasAura(SPELL_CLOAK_OF_SHADOWS);

    return target->IsImmunedToDamage(SPELL_SCHOOL_MASK_NORMAL);
}

// v52: an enemy in our own breakable control this low is worth finishing (the control may break).
constexpr float BREAKABLE_CC_FINISH_HEALTH = 25.0f;

// A poor PvP damage target for `bot`: held in our own team's breakable control (unless below
// BREAKABLE_CC_FINISH_HEALTH), or immune to the bot's damage. Target pickers rank these last and keep them only when no
// other enemy is available.
inline bool IsPoorPvpTarget(Player* bot, Unit* target, bool spellDamage)
{
    return (HasTeamBreakableControl(bot, target) && target->GetHealthPct() >= BREAKABLE_CC_FINISH_HEALTH) ||
           IsImmuneToBotDamage(target, spellDamage);
}

// v55 (hunter, Jess 3.3.5 MM guide: "hitting someone with -50% damage taken is a poor idea"): the big damage-reduction
// cooldowns a hunter switches off - Shield Wall, Shield Block, Divine Protection, Dispersion, Icebound Fortitude.
constexpr uint32 SPELL_SHIELD_WALL = 871;
constexpr uint32 SPELL_SHIELD_BLOCK = 2565;
constexpr uint32 SPELL_DIVINE_PROTECTION = 498;
constexpr uint32 SPELL_DISPERSION = 47585;
constexpr uint32 SPELL_ICEBOUND_FORTITUDE = 48792;

inline bool HasMajorDamageReduction(Unit* target)
{
    if (!target)
        return false;

    for (uint32 spellId : {SPELL_SHIELD_WALL, SPELL_SHIELD_BLOCK, SPELL_DIVINE_PROTECTION, SPELL_DISPERSION,
                           SPELL_ICEBOUND_FORTITUDE})
        if (target->HasAura(spellId))
            return true;

    return false;
}

// IsPoorPvpTarget, plus (v55, hunters only) a target behind a big damage reduction: the target pickers switch off it
// while another enemy is available. Callers gate on IsInPvpCombat / !IsLegacyPvp like for IsPoorPvpTarget.
inline bool IsPoorPvpTargetFor(Player* bot, Unit* target, bool spellDamage)
{
    return IsPoorPvpTarget(bot, target, spellDamage) ||
           (bot && bot->getClass() == CLASS_HUNTER && HasMajorDamageReduction(target));
}

// v52: `info` deals damage to its target (direct, weapon, periodic or leech) or is an auto-repeat ranged attack.
inline bool IsDamagingSpell(SpellInfo const* info)
{
    if (!info)
        return false;

    if (info->IsAutoRepeatRangedSpell())
        return true;

    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
    {
        switch (info->Effects[i].Effect)
        {
            case SPELL_EFFECT_SCHOOL_DAMAGE:
            case SPELL_EFFECT_WEAPON_DAMAGE:
            case SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL:
            case SPELL_EFFECT_NORMALIZED_WEAPON_DMG:
            case SPELL_EFFECT_WEAPON_PERCENT_DAMAGE:
            case SPELL_EFFECT_HEALTH_LEECH:
            case SPELL_EFFECT_ENVIRONMENTAL_DAMAGE:
                return true;
            case SPELL_EFFECT_APPLY_AURA:
                switch (info->Effects[i].ApplyAuraName)
                {
                    case SPELL_AURA_PERIODIC_DAMAGE:
                    case SPELL_AURA_PERIODIC_LEECH:
                    case SPELL_AURA_PERIODIC_DAMAGE_PERCENT:
                        return true;
                    default:
                        break;
                }
                break;
            default:
                break;
        }
    }

    return false;
}

// v55 (hunter, Jess guide): a hunter shot that is wasted into `target`'s defensive - any damage into Dispersion (the
// stored auto shot / Chimera go out when it ends), magic-school damage (Arcane / Chimera / Serpent Sting) into
// Anti-Magic Shell, Aimed / Steady Shot into Shield Block.
inline bool IsHunterShotWasted(Unit* target, SpellInfo const* info)
{
    if (!target || !info || !IsDamagingSpell(info))
        return false;

    if (target->HasAura(SPELL_DISPERSION))
        return true;

    if (target->HasAura(SPELL_ANTI_MAGIC_SHELL) && (info->GetSchoolMask() & SPELL_SCHOOL_MASK_MAGIC))
        return true;

    if (target->HasAura(SPELL_SHIELD_BLOCK) && info->SpellName[0] &&
        (!std::strcmp(info->SpellName[0], "Aimed Shot") || !std::strcmp(info->SpellName[0], "Steady Shot")))
        return true;

    return false;
}
}  // namespace ai::pvp
// ---- end PvP aura categories ----------------------------------------------------------------------------------------

#endif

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

        if (impairedOnly && !IsMovementImpaired(attacker))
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
        "Divine Illumination", "Sacred Shield", "Aura Mastery", "Avenging Wrath", "Shadow Ward", "Fel Armor"};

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

#endif

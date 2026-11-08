/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PVPOFFENSIVEDISPEL_H
#define PLAYERBOTS_PVPOFFENSIVEDISPEL_H

#include <algorithm>
#include <cstring>
#include <string>

#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"

// ---- v54: offensive dispel discipline (priest Dispel Magic, shaman Purge, hunter Tranquilizing Shot) ----------------
// v52 bench (2v2 MM/BM hunter + Disc vs Holy Paladin + Arms): the Disc priest cast Dispel Magic 9.75 times a match on
// enemies (top spell, 78 casts in 8 matches) and died with the hunter at 98.7%; the hunter cast Tranquilizing Shot 6-8
// times a match. The casts came in runs of 3-5 on the same target within ~5 s (one GCD each) while the Arms warrior was
// on the priest: a magic dispel removes a RANDOM dispellable aura (Spell::EffectDispel), so with Blessing of Kings /
// Might, Beacon of Light and Sacred Shield up the one buff the finder wanted stayed and the trigger fired again, and
// the paladin recast Sacred Shield right after each strip. All callers check IsInPvpCombat and !IsLegacyPvp.
namespace ai::pvp
{
constexpr float OFFENSIVE_DISPEL_PRESSURE_RANGE = 8.0f;  // an enemy melee player this close aiming at the bot
constexpr float OFFENSIVE_DISPEL_SELF_HEALTH = 80.0f;    // the bot below this: heal / survive instead
constexpr float OFFENSIVE_DISPEL_MEMBER_HEALTH = 70.0f;  // a teammate below this: heal / peel instead
constexpr float OFFENSIVE_DISPEL_MIN_CHANCE = 0.25f;     // removed auras / dispellable magic auras on the target
constexpr int32 OFFENSIVE_DISPEL_MIN_DURATION_MS = 3000;
constexpr uint32 OFFENSIVE_DISPEL_RESET_MS = 45 * IN_MILLISECONDS;  // no attempt on that buff for this long: forget
constexpr float OFFENSIVE_DISPEL_RANGE_DEFAULT = 30.0f;

enum class OffensiveBuffValue : uint8
{
    None,            // never worth a global cooldown (blessings, Mark of the Wild, Arcane Intellect, Thorns, armors...)
    Always,          // freedom / immunity / absorb cooldowns, mana cooldowns, burst cooldowns
    KillTargetOnly,  // shields and absorbs: only on the target our team is killing
    FearWard         // only while our team has a fear (priest, warlock, warrior)
};

inline OffensiveBuffValue ClassifyOffensiveBuff(SpellInfo const* info)
{
    static char const* const ALWAYS[] = {
        "Hand of Freedom", "Hand of Protection", "Hand of Sacrifice", "Divine Plea",   "Ice Barrier",
        "Innervate",       "Sacrifice",          "Power Infusion",    "Pain Suppression", "Guardian Spirit",
        "Icy Veins",       "Arcane Power",       "Presence of Mind",  "Combustion",     "Nature's Swiftness",
        "Elemental Mastery", "Tidal Force",      "Heroism",           "Bloodlust",      "Divine Favor",
        "Divine Protection"};  // v55 (Jess guide: -50% damage taken, "press it on luck ... then you burst him")
    static char const* const KILL_TARGET_ONLY[] = {"Power Word: Shield", "Sacred Shield", "Earth Shield",
                                                   "Mana Shield"};

    char const* name = info ? info->SpellName[0] : nullptr;
    if (!name)
        return OffensiveBuffValue::None;

    for (char const* buff : ALWAYS)
        if (!std::strcmp(name, buff))
            return OffensiveBuffValue::Always;

    for (char const* buff : KILL_TARGET_ONLY)
        if (!std::strcmp(name, buff))
            return OffensiveBuffValue::KillTargetOnly;

    if (!std::strcmp(name, "Fear Ward"))
        return OffensiveBuffValue::FearWard;

    return OffensiveBuffValue::None;
}

// The bot or a living group member near it can fear (Psychic Scream, Fear / Howl of Terror, Intimidating Shout).
inline bool TeamHasFear(Player* bot)
{
    for (Player* member : GroupMembersInRange(bot, 60.0f, true))
    {
        uint8 const cls = member->getClass();
        if (cls == CLASS_PRIEST || cls == CLASS_WARLOCK || cls == CLASS_WARRIOR)
            return true;
    }

    return false;
}

// The enemy player most of our group (healers only when nobody else aims at anything) attacks or has selected.
inline Unit* FindTeamKillTarget(Player* bot)
{
    Unit* best = nullptr;
    uint8 bestCount = 0;
    bool bestFromDamage = false;
    std::vector<Player*> const members = GroupMembersInRange(bot, 80.0f, true);
    for (Player* member : members)
    {
        Unit* aimed = member->GetVictim();
        if (!aimed)
            aimed = ObjectAccessor::GetUnit(*member, member->GetTarget());
        if (!aimed || !aimed->IsPlayer() || !aimed->IsAlive() || !member->IsHostileTo(aimed))
            continue;

        bool const fromDamage = !PlayerbotAI::IsHeal(member, true);
        uint8 count = 0;
        for (Player* other : members)
            if (IsTargeting(other, aimed) && (!fromDamage || !PlayerbotAI::IsHeal(other, true)))
                ++count;

        if (!best || (fromDamage && !bestFromDamage) || (fromDamage == bestFromDamage && count > bestCount))
        {
            best = aimed;
            bestCount = count;
            bestFromDamage = fromDamage;
        }
    }

    return best;
}

// Melee pressure: an uncontrolled enemy player within 8 yd that is a melee by spec aiming at the bot, or any enemy
// player meleeing it. nullptr when none.
inline Unit* FindPressuringMelee(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    for (ObjectGuid const& guid : enemies)
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (enemy && enemy->IsAlive() && enemy->IsInMap(bot) && enemy->IsHostileTo(bot) &&
            PlayerbotAI::IsMelee(enemy, true) && IsTargeting(enemy, bot) && !IsHardControlled(enemy) &&
            bot->GetDistance(enemy) <= OFFENSIVE_DISPEL_PRESSURE_RANGE)
            return enemy;
    }

    Unit* attacker = FindEnemyPlayerOnBot(bot, OFFENSIVE_DISPEL_PRESSURE_RANGE);
    return attacker && attacker->HasUnitState(UNIT_STATE_MELEE_ATTACKING) && !IsHardControlled(attacker) ? attacker
                                                                                                          : nullptr;
}

// Healing first: melee pressure on the bot (FindPressuringMelee), the bot below 80%, or a teammate in range below 70%.
// Caller checks IsInPvpCombat / !IsLegacyPvp.
inline bool OffensiveDispelHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->GetHealthPct() < OFFENSIVE_DISPEL_SELF_HEALTH)
        return true;

    for (Player* member : GroupMembersInRange(bot, CURE_HOLD_RANGE, false))
        if (member->GetHealthPct() < OFFENSIVE_DISPEL_MEMBER_HEALTH)
            return true;

    return FindPressuringMelee(botAI) != nullptr;
}

// Magic auras the spell `name` of the bot removes per cast (Dispel Magic 2 at rank 2, Purge 2 at rank 2,
// Tranquilizing Shot 1); 1 when unknown.
inline int32 MagicAurasRemovedBy(PlayerbotAI* botAI, std::string const& name)
{
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info)
        return 1;

    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        if (info->Effects[i].Effect == SPELL_EFFECT_DISPEL && info->Effects[i].MiscValue == DISPEL_MAGIC)
            return std::max<int32>(1, info->Effects[i].CalcValue());

    return 1;
}

// Per-action memory: the last (target, buff) the bot tried to strip. The same buff on the same target waits 5 s after
// the first attempt, 12 s after the second, 25 s after any more (it was missed by the random pick, or recast).
class OffensiveDispelMemory
{
public:
    bool Allows(Unit* target, uint32 spellId) const
    {
        if (!lastMs || !target || target->GetGUID() != lastTarget || spellId != lastSpell)
            return true;

        uint32 const since = getMSTimeDiff(lastMs, getMSTime());
        return since >= OFFENSIVE_DISPEL_RESET_MS || since >= WaitMs();
    }

    void Note(Unit* target, uint32 spellId)
    {
        if (!target || !spellId)
            return;

        uint32 const now = getMSTime();
        if (lastMs && target->GetGUID() == lastTarget && spellId == lastSpell &&
            getMSTimeDiff(lastMs, now) < OFFENSIVE_DISPEL_RESET_MS)
            ++attempts;
        else
            attempts = 1;

        lastTarget = target->GetGUID();
        lastSpell = spellId;
        lastMs = now;
    }

private:
    uint32 WaitMs() const { return attempts <= 1 ? 5000 : attempts == 2 ? 12000 : 25000; }

    ObjectGuid lastTarget;
    uint32 lastSpell = 0;
    uint32 lastMs = 0;
    uint8 attempts = 0;
};

// The high-value magic buff on enemy player `target` worth the bot's `spell` (see ClassifyOffensiveBuff), or nullptr:
// at least 3 s left, the random pick takes it with a fair chance (removed auras / dispellable magic auras >= 25%), and
// `memory` (when given) is not backing off from it.
inline Aura* FindOffensiveDispelBuff(PlayerbotAI* botAI, Unit* target, std::string const& spell,
                                     OffensiveDispelMemory const* memory = nullptr)
{
    Player* bot = botAI->GetBot();
    if (!target || !target->IsPlayer() || !target->IsAlive())
        return nullptr;

    Aura* wanted = nullptr;
    uint32 magicAuras = 0;
    Unit* killTarget = nullptr;
    bool killTargetKnown = false;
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

        ++magicAuras;
        if (wanted)
            continue;

        int32 const duration = aura->GetDuration();
        if (duration >= 0 && duration < OFFENSIVE_DISPEL_MIN_DURATION_MS)
            continue;

        if (memory && !memory->Allows(target, info->Id))
            continue;

        switch (ClassifyOffensiveBuff(info))
        {
            case OffensiveBuffValue::Always:
                wanted = aura;
                break;
            case OffensiveBuffValue::KillTargetOnly:
                if (!killTargetKnown)
                {
                    killTarget = FindTeamKillTarget(bot);
                    killTargetKnown = true;
                }
                if (killTarget == target)
                    wanted = aura;
                break;
            case OffensiveBuffValue::FearWard:
                if (TeamHasFear(bot))
                    wanted = aura;
                break;
            default:
                break;
        }
    }

    if (!wanted || !magicAuras)
        return nullptr;

    float const chance = float(MagicAurasRemovedBy(botAI, spell)) / float(magicAuras);
    return chance >= OFFENSIVE_DISPEL_MIN_CHANCE ? wanted : nullptr;
}

// First enemy player from "nearest enemy players" within `range` and line of sight carrying a buff FindOffensiveDispelBuff
// takes; `buffSpellId` gets that buff's spell id. nullptr while OffensiveDispelHeld.
inline Unit* FindOffensiveDispelTarget(PlayerbotAI* botAI, std::string const& spell, float range,
                                       OffensiveDispelMemory const* memory = nullptr, uint32* buffSpellId = nullptr)
{
    Player* bot = botAI->GetBot();
    if (!IsInPvpCombat(bot) || OffensiveDispelHeld(botAI))
        return nullptr;

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    for (ObjectGuid const& guid : enemies)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || !unit->IsPlayer() || !unit->IsInWorld() || unit->GetMapId() != bot->GetMapId() ||
            bot->GetDistance(unit) > range || !bot->IsWithinLOSInMap(unit))
            continue;

        if (Aura* aura = FindOffensiveDispelBuff(botAI, unit, spell, memory))
        {
            if (buffSpellId)
                *buffSpellId = aura->GetId();
            return unit;
        }
    }

    return nullptr;
}

// High-value Enrage effects for Tranquilizing Shot in PvP (the rest - Enrage / Wrecking Crew talent procs, Bloodrage -
// come back with the next crit).
inline Aura* FindHighValueEnrage(Player* bot, Unit* target)
{
    if (!target)
        return nullptr;

    for (auto const& applied : target->GetAppliedAuras())
    {
        AuraApplication const* app = applied.second;
        Aura* aura = app ? app->GetBase() : nullptr;
        SpellInfo const* info = aura ? aura->GetSpellInfo() : nullptr;
        if (!info || !app->IsPositive() || aura->IsPassive() || aura->IsRemoved() || info->Dispel != DISPEL_ENRAGE ||
            !info->SpellName[0])
            continue;

        char const* name = info->SpellName[0];
        if (!std::strcmp(name, "Death Wish") || !std::strcmp(name, "Enraged Regeneration") ||
            !std::strcmp(name, "Bestial Wrath") || !std::strcmp(name, "The Beast Within") ||
            !std::strcmp(name, "Recklessness") ||  // v55 (Jess guide; Spell.dbc: Enrage dispel type)
            (!std::strcmp(name, "Berserker Rage") && TeamHasFear(bot)))
            return aura;
    }

    return nullptr;
}
}  // namespace ai::pvp

#endif

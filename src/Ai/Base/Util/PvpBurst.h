/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PVPBURST_H
#define PLAYERBOTS_PVPBURST_H

#include <algorithm>
#include <limits>
#include <mutex>
#include <string>
#include <unordered_map>

#include "GameTime.h"
#include "GenericSpellActions.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PvpPeel.h"
#include "PvpUtils.h"
#include "SpellMgr.h"
#include "Trigger.h"

// Icy Veins guide audit (v47): burst-window sync, planned healer lockouts, Shadow Word: Death into an incoming
// Polymorph. Every helper returns the "no PvP" answer for legacy bots (PlayerbotAI::IsLegacyPvp) and outside PvP.
namespace ai::pvp
{
constexpr uint64 BURST_HOLD_MAX_MS = 20000;      // held cooldowns go anyway after 20 s of PvP combat
constexpr float BURST_KILL_TARGET_PCT = 50.0f;   // or once the kill target is below this
constexpr float ENEMY_HEALER_REACH = 40.0f;      // farther from the kill target, an enemy healer cannot heal it
constexpr uint64 PVP_COMBAT_GAP_MS = 6000;       // a pause this long starts a new fight for the burst timer
constexpr float LOCKOUT_KILL_TARGET_PCT = 35.0f; // planned healer lockout: the kill target is below this
// Shadow Word: Death backlash (32409) is a periodic aura ticking once, 1000 ms after the hit: cast inside this window
// before a damage-breakable control lands and the tick breaks it (the hit must land first, the tick after).
constexpr int32 SWD_BREAK_MIN_MS = 100;
constexpr int32 SWD_BREAK_MAX_MS = 800;

// Milliseconds the bot has been in this PvP fight (0 out of combat). Per-bot state under a mutex (map threads).
inline uint64 PvpCombatElapsedMs(Player* bot)
{
    if (!bot || !bot->IsInCombat())
        return 0;

    struct Window
    {
        uint64 startMs = 0;
        uint64 lastMs = 0;
    };
    static std::mutex lock;
    static std::unordered_map<uint64, Window> windows;  // raw bot guid

    uint64 const now = uint64(GameTime::GetGameTimeMS().count());
    std::lock_guard<std::mutex> guard(lock);
    Window& window = windows[bot->GetGUID().GetRawValue()];
    if (!window.lastMs || now - window.lastMs > PVP_COMBAT_GAP_MS)
        window.startMs = now;

    window.lastMs = now;
    return now - window.startMs;
}

// `unit` cannot cast a heal right now: stunned (Cyclone included), feared / horrified, incapacitated, charmed or
// silenced. Roots and snares do not count.
inline bool IsCastLockedOut(Unit* unit)
{
    return unit && (unit->HasAuraType(SPELL_AURA_MOD_STUN) || unit->HasAuraType(SPELL_AURA_MOD_FEAR) ||
                    unit->HasAuraType(SPELL_AURA_MOD_CONFUSE) || unit->HasAuraType(SPELL_AURA_MOD_CHARM) ||
                    unit->HasAuraType(SPELL_AURA_MOD_SILENCE) || unit->HasAuraType(SPELL_AURA_MOD_PACIFY_SILENCE));
}

// A free enemy healer (by spec) among `enemies` within reach and line of sight of `target`, or nullptr.
inline Player* FindFreeEnemyHealerFor(Player* bot, Unit* target, GuidVector const& enemies)
{
    if (!bot || !target)
        return nullptr;

    for (ObjectGuid const& guid : enemies)
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (!enemy || enemy == target || !enemy->IsAlive() || !enemy->IsInWorld() || !enemy->IsInMap(bot) ||
            !enemy->IsHostileTo(bot) || !PlayerbotAI::IsHeal(enemy, true) || IsCastLockedOut(enemy))
            continue;

        if (enemy->GetDistance(target) <= ENEMY_HEALER_REACH && enemy->IsWithinLOSInMap(target))
            return enemy;
    }

    return nullptr;
}

// Burst-window sync for the big offensive cooldowns (Bloodlust / Heroism, Elemental Mastery, Arcane Power, Icy Veins,
// Bestial Wrath, Force of Nature, Starfall): in PvP they wait until the enemy healer is controlled, silenced or out
// of line of sight of the kill target (or there is no enemy healer), the kill target is below 50%, or 20 s of the
// fight have passed. Always open outside PvP and for legacy bots.
inline bool BurstWindowOpen(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (botAI->IsLegacyPvp() || !IsInPvpCombat(bot))
        return true;

    if (PvpCombatElapsedMs(bot) >= BURST_HOLD_MAX_MS)
        return true;

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* target = context->GetValue<Unit*>("current target")->Get();
    if (target && (!target->IsAlive() || !target->IsInMap(bot)))
        target = nullptr;

    if (target && target->IsPlayer() && target->GetHealthPct() < BURST_KILL_TARGET_PCT)
        return true;

    GuidVector const enemies = context->GetValue<GuidVector>("nearest enemy players")->Get();
    return !FindFreeEnemyHealerFor(bot, target ? target : bot, enemies);
}

// Planned healer lockout: our kill target (the current target, an enemy player) is below 35% and an enemy healer
// within reach of it can be silenced / horrified by `spell` now, even if it is not casting. Ready spell, range and
// line of sight, not already locked out, DR and immunity aware (PvpPeel.h CanPeelWith), never into our own
// breakable control.
inline Player* FindHealerLockoutTarget(PlayerbotAI* botAI, std::string const& spell)
{
    Player* bot = botAI->GetBot();
    if (botAI->IsLegacyPvp() || !IsInPvpCombat(bot))
        return nullptr;

    AiObjectContext* context = botAI->GetAiObjectContext();
    uint32 const spellId = context->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || bot->HasSpellCooldown(spellId))
        return nullptr;

    Unit* killTarget = context->GetValue<Unit*>("current target")->Get();
    if (!killTarget || !killTarget->IsAlive() || !killTarget->IsPlayer() || !killTarget->IsInMap(bot) ||
        killTarget->GetHealthPct() >= LOCKOUT_KILL_TARGET_PCT)
        return nullptr;

    float const range = info->GetMaxRange(false, bot);
    GuidVector const enemies = context->GetValue<GuidVector>("nearest enemy players")->Get();
    return FindEnemyPlayerInRange(bot, enemies, range,
                                  [botAI, bot, killTarget, &spell](Player* enemy)
                                  {
                                      return enemy != killTarget && PlayerbotAI::IsHeal(enemy, true) &&
                                             !IsCastLockedOut(enemy) &&
                                             enemy->GetDistance(killTarget) <= ENEMY_HEALER_REACH &&
                                             !HasTeamBreakableControl(bot, enemy) && CanPeelWith(botAI, enemy, spell);
                                  });
}

// `info` is a loss-of-control spell that damage on the victim breaks: the aura interrupts on damage taken
// (Polymorph, Seduction, Repentance) or procs off periodic damage taken (Fear, Hex: the core's breakable-CC proc).
inline bool IsDamageBreakableControl(SpellInfo const* info)
{
    return info && IsLossOfControlSpell(info) &&
           ((info->AuraInterruptFlags & AURA_INTERRUPT_FLAG_TAKE_DAMAGE) ||
            (info->ProcFlags & PROC_FLAG_TAKEN_PERIODIC));
}

// Milliseconds until the first damage-breakable control cast (see IsDamageBreakableControl) from an enemy player in
// `enemies` or that player's pet lands on `bot`; INT32_MAX when none is coming. Casts `bot` is immune to, or that a
// friendly Grounding Totem will take, are skipped (mirrors ControlCastLandingMs).
inline int32 BreakableControlLandingMs(Player* bot, GuidVector const& enemies)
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
        if (!IsDamageBreakableControl(info) || bot->IsImmunedToSpell(info) ||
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

// Closest living enemy melee player (by spec) among `enemies` within `range` yards of `bot`, or nullptr.
inline Player* FindEnemyMeleePlayerNear(Player* bot, GuidVector const& enemies, float range)
{
    if (!bot)
        return nullptr;

    Player* closest = nullptr;
    float closestDistance = range;
    for (ObjectGuid const& guid : enemies)
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsInWorld() || !enemy->IsInMap(bot) || !enemy->IsHostileTo(bot) ||
            !PlayerbotAI::IsMelee(enemy, true))
            continue;

        float const distance = bot->GetDistance(enemy);
        if (distance > closestDistance)
            continue;

        closest = enemy;
        closestDistance = distance;
    }

    return closest;
}
}  // namespace ai::pvp

// Planned healer lockout (ai::pvp::FindHealerLockoutTarget) with `spell`: Silence / Psychic Horror (Shadow), Silencing
// Shot (Marksmanship).
class PvpHealerLockoutTrigger : public Trigger
{
public:
    PvpHealerLockoutTrigger(PlayerbotAI* botAI, std::string const name, std::string const spell)
        : Trigger(botAI, name), spell(spell)
    {
    }

    bool IsActive() override { return ai::pvp::FindHealerLockoutTarget(botAI, spell) != nullptr; }

private:
    std::string const spell;
};

class CastPvpHealerLockoutAction : public CastSpellAction
{
public:
    CastPvpHealerLockoutAction(PlayerbotAI* botAI, std::string const name, std::string const spell)
        : CastSpellAction(botAI, spell), actionName(name)
    {
    }

    std::string const getName() override { return actionName; }
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
    Unit* GetTarget() override { return ai::pvp::FindHealerLockoutTarget(botAI, spell); }

private:
    std::string const actionName;
};

#endif

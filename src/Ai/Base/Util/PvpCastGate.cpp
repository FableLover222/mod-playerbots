/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PvpCastGate.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <unordered_map>

#include "GameTime.h"
#include "Player.h"
#include "PvpUtils.h"
#include "SpellInfo.h"

namespace ai::pvp::castgate
{
namespace
{
constexpr uint64 STREAK_GAP_MS = 1000;           // a pause this long ends a "blocked" streak
constexpr uint64 REFLECT_RELEASE_MS = 5000;      // Spell Reflection lasts 5 s
constexpr uint64 GROUNDING_RELEASE_MS = 2000;    // then anything may eat the totem
constexpr uint64 GROUNDING_CHEAP_WAIT_MS = 750;  // a cheap cast waits this long for an instant first
constexpr int32 GROUNDING_LONG_CAST_MS = 2500;
constexpr uint64 ABANDON_WINDOW_MS = 10000;
constexpr uint32 ABANDON_MAX = 3;

struct State
{
    uint64 streakStartMs = 0;
    uint64 lastBlockMs = 0;
    uint64 abandonWindowMs = 0;
    uint32 abandons = 0;
};

std::mutex g_lock;
std::unordered_map<uint64, State> g_state;  // raw bot guid

uint64 NowMs() { return uint64(GameTime::GetGameTimeMS().count()); }

State& Get(Player* bot) { return g_state[bot->GetGUID().GetRawValue()]; }  // g_lock held

bool IsChaosBolt(SpellInfo const* info)
{
    return info->SpellFamilyName == SPELLFAMILY_WARLOCK && info->SpellName[0] &&
           !std::strcmp(info->SpellName[0], "Chaos Bolt");
}
}  // namespace

bool BlockedByReflectOrGrounding(Player* bot, Unit* target, SpellInfo const* info)
{
    if (!bot || !target || !info || target == bot || !target->IsPlayer() || !target->IsHostileTo(bot) ||
        !HasCastBar(bot, info))
        return false;

    bool const reflected = WouldBeReflected(target, info);
    if (!reflected && !WouldBeGrounded(target, info))
        return false;

    uint64 const now = NowMs();
    std::lock_guard<std::mutex> lock(g_lock);
    State& s = Get(bot);
    uint64 const blockedFor = now - s.lastBlockMs > STREAK_GAP_MS ? 0 : now - s.streakStartMs;

    bool block;
    if (reflected)
        block = blockedFor < REFLECT_RELEASE_MS;
    else if (blockedFor >= GROUNDING_RELEASE_MS)
        block = false;
    else if (IsLossOfControlSpell(info) || IsChaosBolt(info) || info->CalcCastTime(bot) >= GROUNDING_LONG_CAST_MS)
        block = true;
    else
        block = blockedFor < GROUNDING_CHEAP_WAIT_MS;

    if (block)
    {
        if (now - s.lastBlockMs > STREAK_GAP_MS)
            s.streakStartMs = now;
        s.lastBlockMs = now;
    }

    if (g_state.size() > 8192)  // bots that logged out
        for (auto it = g_state.begin(); it != g_state.end();)
            it = now - std::max(it->second.lastBlockMs, it->second.abandonWindowMs) > 60000 ? g_state.erase(it)
                                                                                            : std::next(it);
    return block;
}

bool TakeControlAbandon(Player* bot)
{
    if (!bot)
        return false;
    uint64 const now = NowMs();
    std::lock_guard<std::mutex> lock(g_lock);
    State& s = Get(bot);
    if (now - s.abandonWindowMs > ABANDON_WINDOW_MS)
    {
        s.abandonWindowMs = now;
        s.abandons = 0;
    }
    if (s.abandons >= ABANDON_MAX)
        return false;
    ++s.abandons;
    return true;
}

bool ControlAbandonExhausted(Player* bot)
{
    if (!bot)
        return false;
    uint64 const now = NowMs();
    std::lock_guard<std::mutex> lock(g_lock);
    auto it = g_state.find(bot->GetGUID().GetRawValue());
    return it != g_state.end() && now - it->second.abandonWindowMs <= ABANDON_WINDOW_MS &&
           it->second.abandons >= ABANDON_MAX;
}
}  // namespace ai::pvp::castgate

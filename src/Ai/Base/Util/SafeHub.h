/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SAFEHUB_H
#define PLAYERBOTS_SAFEHUB_H

#include "Define.h"
#include "ObjectGuid.h"

class Player;
class Unit;
class WorldObject;

// Local change (owner request 2026-11-08): no world PvP started on a player standing in a "safe hub", without
// hand-made zone lists. A player is in a safe hub when he is resting (inn / city rest area), in a sanctuary or
// friendly-capital no-PvP area, or a guard, flight master, innkeeper or spirit healer (any faction) is within
// Radius yards of him. Battlegrounds, arenas and instances are never safe hubs (their PvP is unaffected).
//
// Threading: the grid search runs only from Compute(), which callers must invoke on the target's own map thread
// (the caller and the target on the same Map). The result is cached per player for CacheMs under a mutex, so
// other threads (the world-thread war-band coordinator of mod-bot-tactics) read it with Peek() without touching
// the map.
namespace ai::pvp::safehub
{
// Tunables (mod-bot-tactics sets them from BotTactics.SafeHub.*; these are the defaults without it).
void Configure(bool enable, float radius, uint32 cacheMs);
bool Enabled();
float Radius();

// Map thread of `target` only: cached result, recomputed (rest flags + one grid search) when older than CacheMs.
// `observer` (the asking bot) must be on the target's map; if not, only the cached value is used.
bool IsInSafeHub(Player* target, WorldObject const* observer);

// Any thread: the last cached result for `guid` if it is not older than maxAgeMs (false when unknown / stale).
bool Peek(ObjectGuid guid, uint32 maxAgeMs);

// Optional veto installed by another module (mod-bot-tactics: members of a defeated / finished war-band must not
// pick the player they hunted again). Called on the bot's map thread; the hook must be thread-safe.
using TargetVetoFn = bool (*)(Player* bot, Player* target);
void SetTargetVeto(TargetVetoFn fn);
bool TargetVetoed(Player* bot, Player* target);

// `enemy` is hitting `bot` or a member of its group (melee / auto-shot victim, or a harmful cast at it), pets
// included on both sides. Map thread of `bot`.
bool IsAttackingBotOrGroup(Unit* enemy, Player* bot);
}  // namespace ai::pvp::safehub

#endif

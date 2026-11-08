/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PVPCASTGATE_H
#define PLAYERBOTS_PVPCASTGATE_H

class Player;
class SpellInfo;
class Unit;

// Local fix (2026-11-08, live: a warlock idled ~15 s at a player covered by an enemy Grounding Totem). The PvP
// reflexes of 655ca61d hold back cast bars into a reflect / Grounding Totem and drop casts an incoming CC would cut;
// this adds per-bot deadlock breakers (state keyed by bot guid under a mutex; map threads only).
namespace ai::pvp::castgate
{
// The cast-bar harmful `info` at hostile player `target` should be held back:
//  - Spell Reflection (5 s): held back (instants are always free), released after 5 s of being blocked.
//  - Grounding Totem (eats ONE spell): only crowd control, Chaos Bolt and casts >= 2.5 s are held back; a cheap cast
//    (Shadow Bolt, Searing Pain, Frostbolt, Lightning Bolt, Wrath...) waits 0.75 s for an instant to eat the totem,
//    then goes. After 2 s of being blocked everything is allowed.
bool BlockedByReflectOrGrounding(Player* bot, Unit* target, SpellInfo const* info);

// A cast in progress may be dropped before an incoming control lands: at most 3 drops per 10 s per bot. Counts the
// drop when it returns true.
bool TakeControlAbandon(Player* bot);
// The drop budget of the current 10 s window is spent (cast bars are then no longer held back for incoming CC).
bool ControlAbandonExhausted(Player* bot);
}  // namespace ai::pvp::castgate

#endif

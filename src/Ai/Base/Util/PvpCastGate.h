/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PVPCASTGATE_H
#define PLAYERBOTS_PVPCASTGATE_H

#include "ObjectGuid.h"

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

// Local fix (2026-11-08, live: a shaman's Chain Lightning broke the party mage's Polymorph on another enemy).
// The harmful `info` cast at `target` can hit an enemy (from `enemies`, the bot's visible-target list) that our side
// holds in a damage-breakable control or a fear (HasTeamBreakableControl; under 1 s left is ignored):
//  - chain / bounce effects (Chain Lightning, Multi-Shot, Cleave...): a CC'd enemy within the jump radius of the chain
//    source, followed through up to (jump targets - 1) hops over the visible enemies for far-bouncing spells;
//  - area / cone / persistent-area effects, including the spells they trigger (Blizzard, Hellfire, Mind Sear...):
//    a CC'd enemy inside the effect radius around the caster or the target (cones: in front of the caster);
//  - a small explicit list for scripted or self-aura AoE (Seed of Corruption, Explosive Trap, Starfall, Fan of Knives,
//    Whirlwind, Bladestorm, Sweeping Strikes, Blade Flurry, Volley, Cleave);
//  - with Sweeping Strikes / Blade Flurry up, any multi-target melee attack while a CC'd enemy is within 8 yd.
// Exception: the bot is being killed (under 35% health, attacked) and every visible enemy is CC'd or immune.
// A refusal only fails isPossible, so the engine falls through to the next (single-target) action in the same tick;
// it lasts no longer than the control itself (no streak state needed).
bool BreaksTeamControl(Player* bot, Unit* target, SpellInfo const* info, GuidVector const& enemies);

// Local fix (2026-11-08, live: the owner's Kidney Shot, then 0.5 s later his companion mage's Deep Freeze on the same
// war-band member - the mage rotation casts Deep Freeze on Fingers of Frost and nothing timed it). CC chain hold for
// every bot (party companions in world PvP, war-bands, arena, battlegrounds): `info` is a hard control (stun,
// incapacitate, disorient, fear, horror, polymorph, sleep, charm, banish - by aura type and mechanic, also through
// a triggered spell; roots, slows, silences and interrupts are not) aimed at `target` and would be wasted:
//  - `target` already has a hard control from anyone (players included) that still runs longer than this spell's
//    cast + travel time + BotTactics.Pvp.Chain.LeadMs (default 300): the cast waits for the chain window;
//  - a group member is casting a hard control at `target` right now;
//  - `target`'s diminishing returns for the spell's DR group are at immune (a spell that also deals damage is then
//    allowed: no control to waste, and its damage still lands).
// Deep Freeze at a creature template-immune to stuns is allowed (it deals damage then). Gap closers (Charge,
// Intercept, Feral Charge: charge / jump effects) are never held. Callers gate on IsInPvpCombat / !IsLegacyPvp.
bool WastesHardControl(Player* bot, Unit* target, SpellInfo const* info);

// Own-CC window (2026-11-12, live: a warlock feared a paladin, then idled the whole fear "thinking"). While our side
// holds an enemy in a damage-breakable control or a fear, the bot keeps him as its target and precasts: a damage
// spell is held back only while it would land before the control ends.
constexpr int32 OWN_CONTROL_LANDING_MARGIN_MS = 300;
// Playerbots.OwnCcWindow (default 1; read live, so `reload config` flips it for bench A/B): 0 = the old behaviour (a
// feared / polymorphed target is dropped as invalid, no precast timing).
bool OwnControlWindowOn();
// Milliseconds the longest damage-breakable control / fear our side (the bot, its group / raid, its battleground
// team, or their pets) holds on `target` still runs: HasTeamBreakableControl's set without its 1 s cut. 0 = none.
int32 TeamBreakableControlLeftMs(Player* bot, Unit* target);
// When damage from `info` cast now reaches `target`: cast time (haste and talents applied) + travel, plus the first
// tick for a pure damage-over-time or a channel. 0 for wand / Auto Shot.
int32 DamageLandingMs(Player* bot, Unit* target, SpellInfo const* info);
// The damaging `info` cast now at `target` would land while our side's breakable control on `target` still runs
// (landing + OWN_CONTROL_LANDING_MARGIN_MS < control left), breaking it early. False below
// BREAKABLE_CC_FINISH_HEALTH (finishing it is worth the break). A long nuke started when the control has about its
// cast time left is allowed: it lands as the control ends. Callers gate on IsInPvpCombat / !IsLegacyPvp.
bool BreaksOwnControlEarly(Player* bot, Unit* target, SpellInfo const* info);
// No melee swing / wand / Auto Shot into `target` now: our side holds it in a breakable control / fear with more than
// OWN_CONTROL_LANDING_MARGIN_MS left and it is not low enough to finish. Callers gate on IsInPvpCombat / !IsLegacyPvp.
bool HoldsAutoAttackOnOwnControl(Player* bot, Unit* target);
}  // namespace ai::pvp::castgate

#endif

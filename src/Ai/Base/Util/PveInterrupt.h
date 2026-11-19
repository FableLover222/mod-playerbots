/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PVEINTERRUPT_H
#define PLAYERBOTS_PVEINTERRUPT_H

#include <string>

class Player;
class PlayerbotAI;
class Unit;

// PvE "dangerous cast" interrupts and kill priority (Playerbots.PveInterrupt.Enable, default on).
//
// Stock bots only interrupt the caster they are already targeting, so in a trash pack nobody answers the caster at the
// back (Obsidian Sanctum: Onyx Blaze Mistress, Conjure Flame Orb). Here a hostile creature that is casting a spell from
// Playerbots.PveInterruptSpells is offered to every bot with an interrupt ready (the "<spell> on enemy healer" triggers
// and actions ask EnemyHealerTargetValue), without touching the bot's damage target. One bot per cast: the first bot that
// can answer claims the caster for a short window, the others get nothing until the claim lapses (the cast failed).
// PvE only: never in an arena / battleground / duel / PvP combat, never against a player or a player-controlled unit.
namespace ai::pve
{
bool Enabled();

// `caster` is a living creature (not player controlled) whose cast bar / channel is a listed spell id.
bool IsDangerousCaster(Unit* caster);

// The listed caster that `bot` should interrupt with `spell` (an interrupt spell name), claimed for this bot; nullptr when
// there is none, the bot cannot answer (cooldown, range, line of sight), or another bot holds the claim.
Unit* FindInterruptTarget(PlayerbotAI* botAI, std::string const& spell);

// Coordination for a caster the bot already targets (InterruptSpellTrigger): false when another bot holds the claim.
// A caster that is not a listed dangerous caster is never held back (stock behaviour); for a listed one the bot must
// also be able to answer it (range, cooldown) so it does not block the bots that can.
bool ClaimCurrentTarget(PlayerbotAI* botAI, Unit* caster, std::string const& spell);

// Kill priority: the unit's creature entry is in Playerbots.PvePriorityTargets, in a PvE fight.
bool IsPriorityTarget(Player* bot, Unit* unit);
}  // namespace ai::pve

#endif

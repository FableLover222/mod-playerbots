/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AQ40VISCIDUSHELPERS_H
#define PLAYERBOTS_AQ40VISCIDUSHELPERS_H

#include <string>

#include "Common.h"
#include "Position.h"

class Creature;
class Player;
class PlayerbotAI;
class Unit;

// Viscidus, as scripted in THIS core (src/server/scripts/Kalimdor/TempleOfAhnQiraj/boss_viscidus.cpp):
//
//  * FROST phase: SpellHit() counts every landed spell whose school mask includes FROST (damage or not,
//    one per spell hit - so every Blizzard tick counts), plus wand shots whose wand deals frost damage.
//    DamageTaken() also counts white melee hits (DIRECT_DAMAGE) carrying frost school. 100 = slowed,
//    150 = slowed more, 200 = FROZEN (aura 25937) for 15 s, counter reset.
//  * FROZEN phase: ONLY DIRECT_DAMAGE counts, i.e. white auto-attack swings (player or pet). Spells,
//    class abilities, on-next-swing abilities (Heroic Strike, Maul, Raptor Strike), wands and Auto Shot
//    are SPELL_DIRECT_DAMAGE and do not. 50 = crack, 100 = shatter emote, 150 = EXPLODE (the 150th+ hit
//    must come from a unit with UNIT_STATE_MELEE_ATTACKING - any white swing satisfies that). If he is
//    at <= 5% health at that moment he dies outright. Otherwise he stuns himself (25900), explodes and
//    spawns floor(hp% / 5) Globs of Viscidus (15667), goes invisible (25905) at the room center at 1% hp.
//  * GLOB phase: the globs are passive and crawl to the room center with rising speed. Each one that
//    arrives heals him 5% and ends the glob phase. If every glob is killed instead he soft-resets at 1%,
//    so the next shatter kills him.
//  * Damage taken below 5% health is zeroed, but damage above that is real in every phase: DPS in the
//    frost phase lowers the glob count (or makes the first shatter lethal).
//  * Toxin: every 15-20 s a random target gets a Toxic Slime (15925, not selectable) that sits there with
//    the Toxin aura (26575) - a poison cloud to stand out of.
namespace TempleOfAhnQirajHelpers
{

constexpr uint32 NPC_VISCIDUS = 15299;
constexpr uint32 NPC_GLOB_OF_VISCIDUS = 15667;
constexpr uint32 NPC_VISCIDUS_TOXIC_SLIME = 15925;

constexpr uint32 SPELL_VISCIDUS_FREEZE = 25937;
constexpr uint32 SPELL_VISCIDUS_INVIS_SELF = 25905;
constexpr uint32 SPELL_VISCIDUS_STUN_SELF = 25900;

// Glob destination (script's roomCenter).
Position const VISCIDUS_ROOM_CENTER = {-7992.36f, 908.19f, -52.62f, 1.68f};

constexpr float VISCIDUS_SEARCH_RANGE = 100.0f;
// Toxin's radius is client-side DBC data; 10y keeps a margin around the cloud.
constexpr float VISCIDUS_TOXIN_RADIUS = 10.0f;
// Healers join the shatter (white swings) only while nobody needs them.
constexpr float VISCIDUS_HEALER_JOIN_HP_PCT = 70.0f;
// Globs are spread over the N closest-to-arrival ones.
constexpr uint32 VISCIDUS_GLOB_SPREAD = 4;

enum class ViscidusPhase : uint8
{
    NONE = 0,
    FROST,
    FROZEN,
    GLOBS
};

// Living Viscidus near the bot (also while invisible during the glob phase). Cached per bot briefly.
Creature* FindViscidus(Player* bot, PlayerbotAI* botAI);
ViscidusPhase GetViscidusPhase(Player* bot, PlayerbotAI* botAI);

// Frost phase: the frost spell this bot should cast on Viscidus right now, or "" if none applies.
std::string PickViscidusFrostSpell(Player* bot, PlayerbotAI* botAI, Unit* viscidus);
bool ViscidusShouldCastFrost(Player* bot, PlayerbotAI* botAI);

// Frozen phase: does this bot take part in the white-swing shatter (and so get its casts vetoed)?
bool ViscidusIsShatterer(Player* bot, PlayerbotAI* botAI);
// ...and does it still have to walk in / start swinging?
bool ViscidusShouldShatter(Player* bot, PlayerbotAI* botAI);

// Glob phase.
Unit* GetViscidusGlobTarget(Player* bot, PlayerbotAI* botAI);
bool ViscidusShouldSwitchToGlob(Player* bot, PlayerbotAI* botAI);
bool IsViscidusGlob(Unit* unit);

// Toxin clouds.
Unit* GetViscidusToxinNearBot(Player* bot);

}  // namespace TempleOfAhnQirajHelpers

#endif

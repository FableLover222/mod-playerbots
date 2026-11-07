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
//    one per spell hit - so every Blizzard tick counts, and RANK 1 counts exactly like max rank), plus wand
//    shots whose wand deals frost damage. DamageTaken() also counts white melee hits carrying frost school.
//    The counter never decays. 100 = slowed (26034), 150 = slowed more (26036), 200 = FROZEN (25937) for
//    15 s, counter reset.
//  * FROZEN phase: ONLY DIRECT_DAMAGE counts, i.e. landed white auto-attack swings (player or pet). Spells,
//    class abilities, on-next-swing abilities (Heroic Strike, Maul, Raptor Strike), wands and Auto Shot
//    are SPELL_DIRECT_DAMAGE and do not. 50 = crack, 100 = shatter emote, 150 = EXPLODE. If he is at <= 5%
//    health at that moment he dies outright. Otherwise he stuns himself (25900), explodes and spawns
//    floor(hp% / 5) Globs of Viscidus (15667), goes invisible (25905) at the room center at 1% hp.
//  * GLOB phase: the globs are passive and crawl to the room center with rising speed. Each one that
//    arrives heals him 5% and ends the glob phase. If every glob is killed instead he soft-resets at 1%,
//    so the next shatter kills him.
//  * Damage taken below 5% health is zeroed (he parks at ~4%), so past that point only freeze + shatter
//    matters.
//  * Toxin: every 15-20 s a random target gets a Toxic Slime (15925, not selectable, never despawns) with
//    the Toxin aura (26575) - the room fills with poison clouds over a long fight.
namespace TempleOfAhnQirajHelpers
{

constexpr uint32 NPC_VISCIDUS = 15299;
constexpr uint32 NPC_GLOB_OF_VISCIDUS = 15667;
constexpr uint32 NPC_VISCIDUS_TOXIC_SLIME = 15925;

constexpr uint32 SPELL_VISCIDUS_SLOWED = 26034;
constexpr uint32 SPELL_VISCIDUS_SLOWED_MORE = 26036;
constexpr uint32 SPELL_VISCIDUS_FREEZE = 25937;
constexpr uint32 SPELL_VISCIDUS_INVIS_SELF = 25905;
constexpr uint32 SPELL_VISCIDUS_STUN_SELF = 25900;
constexpr uint32 SPELL_VISCIDUS_TOXIN = 26575;

// Glob destination (script's roomCenter).
Position const VISCIDUS_ROOM_CENTER = {-7992.36f, 908.19f, -52.62f, 1.68f};

constexpr float VISCIDUS_SEARCH_RANGE = 120.0f;
// Fallback "standing in the cloud" distance when no Toxin aura from a slime is on the bot.
constexpr float VISCIDUS_TOXIN_RADIUS = 6.0f;
// Shatterers / pre-staged melee ignore the clouds above this health.
constexpr float VISCIDUS_TOXIN_IGNORE_HP_PCT = 40.0f;
// Healers join the shatter (white swings) only while nobody needs them.
constexpr float VISCIDUS_HEALER_JOIN_HP_PCT = 70.0f;
// Healers cast frost only while everyone is above this.
constexpr float VISCIDUS_HEALER_FROST_HP_PCT = 80.0f;
// Globs are spread over the N closest-to-arrival ones.
constexpr uint32 VISCIDUS_GLOB_SPREAD = 4;

enum class ViscidusPhase : uint8
{
    NONE = 0,
    FROST,
    FROZEN,
    GLOBS
};

// Living, engaged Viscidus near the bot (also while invisible during the glob phase). Cached per bot.
Creature* FindViscidus(Player* bot, PlayerbotAI* botAI);
ViscidusPhase GetViscidusPhase(Player* bot, PlayerbotAI* botAI);

// Frost phase. The pick is the cheapest rank of the best frost spell the bot can afford right now.
struct ViscidusFrostPick
{
    uint32 spellId = 0;
    bool ground = false;    // Blizzard: cast at his position
    bool inRange = false;
    float wantRange = 0.0f; // where to walk to when out of range
    std::string name;
};
bool IsViscidusFrostClass(Player* bot);
ViscidusFrostPick PickViscidusFrostSpell(Player* bot, PlayerbotAI* botAI, Unit* viscidus);
bool ViscidusShouldCastFrost(Player* bot, PlayerbotAI* botAI);

// Frozen phase: does this bot take part in the white-swing shatter (and so get its casts vetoed)?
bool ViscidusIsShatterer(Player* bot, PlayerbotAI* botAI);
// Frost phase at >= 150 frost hits (Slowed More): non-frost, non-healer bots stand in melee and swing
// so the 15 s frozen window is not spent walking in.
bool ViscidusIsPrestaged(Player* bot, PlayerbotAI* botAI);
// ...and does it still have to walk in / start swinging?
bool ViscidusShouldShatter(Player* bot, PlayerbotAI* botAI);
bool ViscidusShouldPrestage(Player* bot, PlayerbotAI* botAI);

// Glob phase.
Unit* GetViscidusGlobTarget(Player* bot, PlayerbotAI* botAI);
bool ViscidusShouldSwitchToGlob(Player* bot, PlayerbotAI* botAI);
bool IsViscidusGlob(Unit* unit);

// Toxin clouds: the slime whose cloud the bot stands in, or nullptr.
Unit* GetViscidusToxinNearBot(Player* bot);
bool ViscidusShouldAvoidToxin(Player* bot, PlayerbotAI* botAI);

// Diagnostics (LOG_INFO "playerbots", prefix "[AQ40:Viscidus]"), all rate limited.
void ViscidusDiagFrostCast(Player* bot, ViscidusFrostPick const& pick, bool ok);
void ViscidusDiagMove(Player* bot, char const* what, Unit* target, bool ok);
void ViscidusDiagGlob(Player* bot, Unit* glob, bool ok);

}  // namespace TempleOfAhnQirajHelpers

#endif

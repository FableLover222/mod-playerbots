/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AQ40HELPERS_H
#define PLAYERBOTS_AQ40HELPERS_H


#include <cmath>

#include "Aq40HuhuranRules.h"
#include "Common.h"
#include "ObjectGuid.h"
#include "Position.h"

class Creature;
class Player;
class PlayerbotAI;
class Unit;

namespace TempleOfAhnQirajHelpers
{

constexpr uint32 AQ40_MAP_ID = 531;

// InstanceScript data ids from src/server/scripts/Kalimdor/TempleOfAhnQiraj/temple_of_ahnqiraj.h.
// Hardcoded because a module cannot include a script-local header; the startup log line prints
// them so a drift shows up in game rather than as a silently dead encounter gate.
constexpr uint32 AQT_DATA_TWIN_EMPERORS = 7;
constexpr uint32 AQT_DATA_VEKLOR = 15;
constexpr uint32 AQT_DATA_VEKNILASH = 16;

constexpr uint32 NPC_VEKNILASH = 15275;
constexpr uint32 NPC_VEKLOR = 15276;
constexpr uint32 NPC_QIRAJI_SCARAB = 15316;
constexpr uint32 NPC_QIRAJI_SCORPION = 15317;

constexpr uint32 SPELL_MUTATE_BUG = 802;   // +300% health, +1800% physical damage, 240s
constexpr uint32 SPELL_EXPLODE_BUG = 804;  // 3s fuse, then ~3000 fire in 15y
constexpr uint32 SPELL_BLIZZARD = 26607;   // 10y patch, ~1500 per 2s, -30% speed

// ---------------------------------------------------------------------------------------------
// POSITIONS. There are NO fixed seats. Twin Teleport swaps the two bodies around the room, so every
// position the strategy cares about is relative to a LIVE twin: warriors kite Vek'nilash off
// Vek'lor, warlocks/casters hold on Vek'lor where he settles, healers ring whichever twin they are
// assigned. The only hard number is the gap - Heal Brother fires whenever the twins are within 69y
// (the script's IsWithinDist(twin, 60) plus both 4.5 combat reaches) and restores 30,000 every
// 3.6s, which no bot raid can out-damage.
// ---------------------------------------------------------------------------------------------

// The separation the warrior kites Vek'nilash out to. 95y against a 69y gate: round, generous slack.
constexpr float TWINS_SEAT_SEPARATION = 95.0f;
// The warrior tank continuously kites Vek'nilash to keep the twins apart. Whenever they close to
// within this, the warrior holding Vek'nilash walks him straight away from Vek'lor, out to
// TWINS_SEAT_SEPARATION. Well above Heal Brother's 69y gate, so ordinary drift never lets it fire;
// the exact spot Vek'nilash ends up does not matter, only that the gap stays open.
constexpr float TWINS_SEPARATION_GUARD = 90.0f;

// How close a tank stands to the twin it holds. Inside melee range on Vek'nilash (~7.33y), which
// matters: a tank held outside melee range deals no damage, so it holds no threat, and both twins
// are taunt-immune.
constexpr float TWINS_TANK_ENGAGE_RANGE = 5.0f;

// Healers ring their assigned LIVE twin at this radius and follow it - no fixed zone. Outside
// Vek'nilash's melee and Vek'lor's ~11y Arcane Burst, inside HealDistance (38.5y) of the tanks on
// that twin. Spread by slot so they do not stack.
constexpr float TWINS_HEALER_RADIUS = 18.0f;
constexpr uint32 TWINS_HEALER_SLOTS = 6;

constexpr float TWINS_EXPLODE_RADIUS = 15.0f;
constexpr float TWINS_BLIZZARD_RADIUS = 10.0f;

// "Close enough, stop shuffling."
constexpr float TWINS_STATION_TOLERANCE = 4.0f;
// Grid searches for bugs and hazards, always issued FROM THE BOT - Cell::Visit clamps every radius
// to ~533y, so a search from far away silently returns null.
constexpr float TWINS_SEARCH_RANGE = 60.0f;
// Escape bearings snap to this many fixed sectors, so a flee destination is stable across ticks. A
// spot derived from the bot's live position creeps, and MoveTo's duplicate guard then refuses every
// order.
constexpr uint32 TWINS_ESCAPE_SECTORS = 16;

constexpr uint32 TWINS_SNAPSHOT_TTL_MS = 500;

// ---------------------------------------------------------------------------------------------

enum class TwinsRole : uint8
{
    None = 0,
    WarriorTank,  // owns Vek'nilash: hold in melee, kite him off Vek'lor
    WarlockTank,  // owns Vek'lor: hold from range where he stands
    Healer,
    Dps
};

// Per-instance, half-second snapshot. Nothing here is latched and nothing is timed: the only thing
// the strategy asks of it is how far apart the twins are (the kite's trigger).
struct TwinsSnapshot
{
    uint32 takenAtMs = 0;
    bool valid = false;
    ObjectGuid veklorGuid;
    ObjectGuid veknilashGuid;
    float separation = 0.0f;
};

// ---- encounter state ----
bool IsInAq40(Player* bot);
// GetBossState(AQT_DATA_TWIN_EMPERORS) == IN_PROGRESS. Free, exact, spans the whole encounter.
bool IsTwinsEncounterActive(Player* bot);
// InstanceScript::GetCreature - no grid search, which matters at a 95y spread.
Creature* GetTwin(Player* bot, uint32 dataId);
// Returned BY VALUE: the cache is mutex-guarded and shared across map-update threads.
TwinsSnapshot GetTwinsSnapshot(Player* bot);
void TwinsEraseTrackers(Player* bot);

// ---- assignment ----
// Deterministic, derived independently by every bot from group state, no shared mutable state:
// lowest GUID among alive playerbots of each kind. Humans excluded - they would be "picked" and
// never comply.
TwinsRole GetTwinsRole(Player* bot, PlayerbotAI* botAI);
// AQT_DATA_VEKLOR or AQT_DATA_VEKNILASH - which twin this bot can actually hurt, by damage school.
// Never changes for the whole fight.
uint32 GetTwinsAssignedData(Player* bot, PlayerbotAI* botAI);
Creature* GetTwinsAssignedTwin(Player* bot, PlayerbotAI* botAI);
bool IsTwinsPhysicalGroup(Player* member, PlayerbotAI* botAI);

// ---- targeting ----
Creature* FindTwinsMutatedBug(Player* bot);
Unit* GetTwinsAttackTarget(Player* bot, PlayerbotAI* botAI);
// A WITHHOLDING decision needs its own predicate. A nullptr from GetTwinsAttackTarget reads as "no
// opinion" to the target-hold multiplier, which then hands the immune twin straight back via
// dps assist.
bool IsTwinsHoldingFire(Player* bot, PlayerbotAI* botAI);
bool TwinsShouldRetarget(Player* bot, PlayerbotAI* botAI);

// ---- tanks: the entire swap ----
// Toward the twin I hold if it is on my seat, away from the other twin if that is what is there.
bool GetTwinsTankSpot(Player* bot, PlayerbotAI* botAI, Position& spot);
bool TwinsShouldMoveTank(Player* bot, PlayerbotAI* botAI);

// ---- healers ----
bool GetTwinsHealerSpot(Player* bot, PlayerbotAI* botAI, Position& spot);
bool TwinsShouldHoldHealerSpot(Player* bot, PlayerbotAI* botAI);

// ---- hazards ----
Creature* FindTwinsExplodingBug(Player* bot);
bool TwinsShouldClearExplode(Player* bot, PlayerbotAI* botAI);
bool GetTwinsExplodeClearSpot(Player* bot, Position& spot, uint32 attempt = 0);
bool GetTwinsBlizzardCenter(Player* bot, Position& center);
bool TwinsShouldClearBlizzard(Player* bot, PlayerbotAI* botAI);
bool GetTwinsBlizzardClearSpot(Player* bot, Position& spot, uint32 attempt = 0);
bool BuildTwinsEscapeSpot(Player* bot, float cx, float cy, float clearance, uint32 attempt,
                          Position& spot);

// ---- separation guard ----
bool TwinsShouldFixSeparation(Player* bot, PlayerbotAI* botAI);
bool GetTwinsSeparationSpot(Player* bot, PlayerbotAI* botAI, Position& spot);

// ---- pets ----
bool TwinsShouldDirectPet(Player* bot, PlayerbotAI* botAI);

// Shared by the triggers and the movement multiplier so the veto and the moves cannot disagree.
bool TwinsShouldSuppressGenericMovement(Player* bot, PlayerbotAI* botAI);

// =============================================================================================
// PRINCESS HUHURAN (spec docs/superpowers/specs/2026-10-20-playerbot-aq40-huhuran-design.md in the
// overlay repo). The main tank drags her onto a fixed park spot P; ranged DPS bots and healer bots
// then hold fixed, evenly spaced spots on two rings centred on P (radii and timings in
// Aq40HuhuranRules.h). Melee and tanks are not slotted.
// =============================================================================================

// temple_of_ahnqiraj.h DATA_HUHURAN / NPC_HUHURAN (mirrored: script headers are not includable).
constexpr uint32 AQT_DATA_HUHURAN = 6;
constexpr uint32 NPC_HUHURAN = 15509;

constexpr uint32 SPELL_HUHURAN_WYVERN_STING = 26180;    // 12s stun; 26233 damage when it is removed
constexpr uint32 SPELL_HUHURAN_NOXIOUS_POISON = 26053;  // silence + splash, leaves an aura
constexpr uint32 SPELL_HUHURAN_BERSERK = 26068;         // 30%: Poison Bolt on the 15 nearest
constexpr uint32 SPELL_HUHURAN_ACID_SPIT = 26050;       // stacking nature DoT on her victim (diag acid=)

// Park spot P, authored 2026-10-20 by tools/aq40-huhuran-stations.py (tools/aq40-huhuran-stations.json):
// 158 open-floor grid points within 36 y; in-game verify ranged 72/72, tank 12/12, healer 70/72 (160/165 deg
// reachable but one smoothing point over the straightness limit). While HUHURAN_STATIONS_PROVISIONAL is true
// GetHuhuranView returns false, so the whole Huhuran strategy is inert except the Wyvern Sting dispel rule,
// and the strategy logs a LOG_WARN at load. Re-author with the tool; never hand-edit one coordinate.
//
// The MT's tank station T is NOT fixed: GetHuhuranTankStation latches it per attempt at
// P + HUHURAN_MT_STATION_OFFSET toward the far side of P from her approach, so she trails the backing MT
// onto P from either side of her patrol. HUHURAN_MT_STATION is only the degenerate fallback, used when she
// is within HUHURAN_MT_STATION_DEGENERATE of P at latch time (no approach direction).
constexpr bool HUHURAN_STATIONS_PROVISIONAL = false;
inline Position const HUHURAN_PARK(-8576.30f, 1683.65f, -90.70f);
inline Position const HUHURAN_MT_STATION(-8576.30f, 1688.65f, -91.10f, 4.7124f);
constexpr float HUHURAN_MT_STATION_OFFSET = 5.0f;
constexpr float HUHURAN_MT_STATION_DEGENERATE = 0.5f;

// Grid-scan radius for resolving her by entry, from a bot near P (under the ~533y Cell::Visit clamp).
constexpr float HUHURAN_SEARCH_RANGE = 250.0f;
// Only a bot this close to P may cache a "not found" scan: a far bot's empty scan says nothing.
constexpr float HUHURAN_SCAN_ORIGIN_RANGE = 150.0f;
constexpr uint32 HUHURAN_SCAN_INTERVAL_MS = 500;
// Unseen this long while IN_PROGRESS = a new attempt (backstop for the erase-trackers trigger).
constexpr uint32 HUHURAN_ATTEMPT_GAP_MS = 10000;

struct HuhuranView
{
    Creature* huhuran = nullptr;
    Player* mainTank = nullptr;
    bool parked = false;
    // She has been parked at least once this attempt (rev 2, spec §7.2 #1): latched per instance under
    // huhuranMutex, cleared with the attempt reset / erase trackers. The opener hold lasts until this.
    bool everParked = false;
    bool spotsLatched = false;
    bool berserk = false;
    uint32 msSinceEngage = 0;
};

enum class HuhuranSlotRole : uint8
{
    None = 0,
    Ranged,  // inner ring (RANGED_RADIUS)
    Healer   // outer ring (HEALER_RADIUS)
};

// IsInAq40, GetBossState(AQT_DATA_HUHURAN) == IN_PROGRESS, and a living Huhuran.
bool IsHuhuranEncounterActive(Player* bot);
// False when the gate fails, and always while HUHURAN_STATIONS_PROVISIONAL. Latches engage time, parked and
// spotsLatched per instance; emits the throttled [Aq40Huhuran] diag line.
bool GetHuhuranView(Player* bot, HuhuranView& view);
// Her victim if it is a living group role tank, else the lowest-GUID living group bot role tank.
Player* GetHuhuranMainTank(Player* bot, Creature* huhuran);
// Healer = IsHeal; Ranged = IsRanged and neither tank nor healer; None otherwise and for non-bots.
HuhuranSlotRole GetHuhuranSlotRole(Player* bot, PlayerbotAI* botAI);
// The bot's fixed ring spot. False unless spots are latched and the bot holds a latched rank.
bool GetHuhuranSpot(Player* bot, PlayerbotAI* botAI, HuhuranView const& view, Position& spot);
// Dispel rule (spec §4.4): true = do NOT remove Wyvern Sting from `target` (a non-tank player during
// the encounter). Bails first when the bot is not on map 531.
bool HuhuranKeepWyvernSting(Player* bot, Unit* target);
void HuhuranEraseTrackers(Player* bot);

// Opener hold (rev 2, spec §7.2 #1): Aq40HuhuranRules::HoldFireOnHuhuran(view.everParked, msSinceEngage).
// Time-bounded by its 45 s fail-open, so the target veto built on it is never permanent.
bool HuhuranOpenerHold(HuhuranView const& view);

// ---- rev 2 (spec §7.2) ----
// Threat discipline (§7.2 #2, mirrors BWL's BwlThreatBlocked; copied, not called). Disciplined = a
// non-healer bot that is not the MT (DPS and off-tanks). Threat is read through her ThreatMgr.
bool HuhuranThreatDisciplined(Player* bot, HuhuranView const& view);
// The MT's threat on her; 0 when there is no MT or the MT is not on her threat list.
float HuhuranMtThreat(HuhuranView const& view);
float HuhuranOwnThreat(Player* bot, HuhuranView const& view);
// The bot's cap denominator, order MT > backup > DPS (fix round 1, R11; Aq40HuhuranRules::ThreatDenominator):
// an off-tank against the MT, a DPS against the top living off-tank on her (fallback the MT). 0 = no cap.
float HuhuranThreatDenominator(Player* bot, HuhuranView const& view);
// MainTank / OffTank (any other role tank) / Other.
Aq40HuhuranRules::ThreatRole HuhuranThreatRole(Player* bot, HuhuranView const& view);
// Acid Spit stacks on `unit` (0 = none): the diag's acid= watch value.
uint32 HuhuranAcidStacks(Unit* unit);
// The per-role caps on the live view (rev 3, §8.2 #3): off-tanks 1.00 / 1.05 of the MT, DPS 0.80 / 0.90; in
// Berserk off-tanks 1.05 / 1.08 and DPS 1.00 / 1.03 of the MT with no headroom (rev 5 §10.3, R14).
bool HuhuranThreatVetoed(Player* bot, HuhuranView const& view);
bool HuhuranThreatHardStop(Player* bot, HuhuranView const& view);
// The off-tank's melee spot beside the MT (§7.2 #3): Aq40HuhuranRules::OffTankSpot with the bot's rank in
// GUID order among the living group bot role tanks other than the MT. False for the MT, non-tanks, humans,
// and when there is no MT.
bool GetHuhuranOffTankSpot(Player* bot, HuhuranView const& view, Position& spot);
// Healer tank priority in Berserk (§7.2 #4). The class fast heal, by name, or nullptr for a class without one.
char const* HuhuranTankHealSpellName(Player* bot);
// The bot is one of the ceil(n/2) living group healer bots nearest the MT (2-D, ties by GUID), recomputed
// from live positions (fix round 1, R12). False when there is no MT.
bool IsHuhuranTankHealer(Player* bot, PlayerbotAI* botAI, HuhuranView const& view);
// The full pick: Berserk, an MT, a tank healer, a class fast heal, the MT under 90 % else the lowest-HP% role
// tank under 90 %, and only if that cast can go off now (known, in LOS, in range, CanCastSpell). False = stock
// healing runs; there is no fallback to another tank.
bool GetHuhuranTankHeal(Player* bot, PlayerbotAI* botAI, HuhuranView const& view, Player*& tank,
                        char const*& spell);

// ---- rev 3 (spec §8.2) ----
// The MT's Berserk defensive (§8.2 #2). Big = warrior "shield wall" / paladin "divine protection" / druid
// "barkskin"; LastStand = a warrior MT's "last stand" below LAST_STAND_HP_PCT. Each fires once per attempt per
// (MT guid, spell) - a new MT gets its own - and only while known and ready (CanCastSpell on self).
enum class HuhuranMtDefensive : uint8
{
    None,
    Big,
    LastStand
};
HuhuranMtDefensive GetHuhuranMtDefensive(Player* bot, PlayerbotAI* botAI, HuhuranView const& view,
                                         char const*& spell);
void MarkHuhuranMtDefensiveUsed(Player* bot, HuhuranMtDefensive which);

// The MT's order of business each tick (spec §4.2, mirrors BWL GetNefMtStep): close to melee/LOS (Close),
// take her as the target (Attack), back her toward T while she is on the MT, in melee and not parked
// (Back). None = nothing to do; the normal tank rotation runs.
enum class HuhuranMtStep : uint8
{
    None,
    Close,
    Attack,
    Back
};
// Rev 6 (spec §11.2): an off-tank at its stacked spot - and, rev 7 (§12.2 #2), the parked MT - is turned to face
// her in place when she is outside this front arc. The movement multiplier vetoes stock "tank face" for them,
// which was the only stock action that turned a tank: pull 5's off-tanks never swung and built no rage.
constexpr float HUHURAN_FACE_ARC = static_cast<float>(M_PI) / 2.0f;
constexpr float HUHURAN_MT_CHASE_SLACK = 5.0f;    // she is on the MT and this close: she walks to it
constexpr float HUHURAN_MT_APPROACH_DIST = 1.0f;  // MoveTo(WorldObject*) edge distance
constexpr float HUHURAN_MT_ARRIVE = 2.0f;         // the MT is at T: no further Back step
HuhuranMtStep GetHuhuranMtStep(Player* bot, HuhuranView const& view, Unit* currentTarget);
// Rev 7 (spec §12.2 #2): the parked MT, standing still (IsStopped), with her outside HUHURAN_FACE_ARC - turn it in
// place. False while it moves, so the turn never claims every tick when it does not take.
bool HuhuranMtShouldFace(Player* bot, HuhuranView const& view);
// The per-attempt tank station T, latched on the first call: T = P + 5 y * unit(P - her 2-D position), z = P's
// z, facing P; HUHURAN_MT_STATION when she is within 0.5 y of P. First called when the MT's step reaches
// Back, or by the ring code if the spots latch first (rev 4: they latch at engage, so normally them). The ring refBearing
// is P -> this T. Cleared with the rest of the instance state (attempt reset, erase trackers).
Position GetHuhuranTankStation(Player* bot, HuhuranView const& view);

}  // namespace TempleOfAhnQirajHelpers

#endif

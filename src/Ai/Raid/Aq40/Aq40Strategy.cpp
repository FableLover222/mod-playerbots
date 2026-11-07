/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Aq40Strategy.h"

#include "Aq40Helpers.h"
#include "Aq40CthunHelpers.h"
#include "Aq40Multipliers.h"
#include "Playerbots.h"

// Relevances are set against how OFTEN each competitor fires, not just how urgent it is: an
// always-active action starves anything ranked under it. ACTION_RAID is 60, ACTION_EMERGENCY 90.
void RaidAq40Strategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // Housekeeping, and harmless: only fires out of combat with the encounter not running.
    triggers.push_back(new TriggerNode("aq40 twins not in combat", {
        NextAction("aq40 twins erase trackers", ACTION_EMERGENCY + 11) }));

    // ~3000 fire in 15y on a 3s fuse - the only mechanic here with a hard clock.
    triggers.push_back(new TriggerNode("aq40 twins in explode radius", {
        NextAction("aq40 twins clear explode", ACTION_EMERGENCY + 4) }));

    // ~1500 per 2s in 10y plus a -30% slow.
    triggers.push_back(new TriggerNode("aq40 twins in blizzard", {
        NextAction("aq40 twins clear blizzard", ACTION_EMERGENCY + 3) }));

    // Above generic target selection so bots actually switch to a Mutated Bug (+300% health,
    // +1800% physical damage, 240s), below the movement emergencies because dying while dutifully
    // retargeting is a poor trade.
    triggers.push_back(new TriggerNode("aq40 twins wrong target", {
        NextAction("aq40 twins focus target", ACTION_EMERGENCY + 1) }));

    // Heal Brother is the one thing that makes the encounter unwinnable rather than merely hard,
    // so it outranks ordinary positioning - but its own predicate stands down while the bot owes
    // a hazard move, so the two can never trade the same tank back and forth.
    triggers.push_back(new TriggerNode("aq40 twins too close", {
        NextAction("aq40 twins separate twins", ACTION_RAID + 4) }));

    // The tank swap: toward the twin I hold, away from the one I do not.
    triggers.push_back(new TriggerNode("aq40 twins tank out of position", {
        NextAction("aq40 twins position tank", ACTION_RAID + 3) }));

    triggers.push_back(new TriggerNode("aq40 twins healer off spot", {
        NextAction("aq40 twins hold healer spot", ACTION_RAID + 2) }));

    // Lowest of the family, so it cannot starve anything.
    triggers.push_back(new TriggerNode("aq40 twins pet on wrong twin", {
        NextAction("aq40 twins direct pets", ACTION_RAID + 1) }));

    // NOTE what is absent: anything that moves DPS. Their assigned twin is their target and native
    // combat movement walks them to it, across the room after a teleport if that is where it went.
    // Authoring stations for them was the previous revision's central mistake.

    // ---- C'Thun ----
    // The two encounters never run at once, so relevance values overlapping the Twins ones are fine.

    triggers.push_back(new TriggerNode("aq40 cthun not in combat", {
        NextAction("aq40 cthun erase trackers", ACTION_EMERGENCY + 11) }));

    // Bots cannot fire the client-side exit trigger; this walks them there and sends it.
    triggers.push_back(new TriggerNode("aq40 cthun in stomach", {
        NextAction("aq40 cthun exit stomach", ACTION_EMERGENCY + 6) }));

    // Bots get no client gravity: the swallow and the stomach exit leave them hovering, and a fall's
    // FALLING flag never clears (every cast-time spell fails). Teleport down / scrub the flag.
    // Bots ride in with a mounted master; once in place they must dismount to fight.
    triggers.push_back(new TriggerNode("aq40 cthun mounted in place", {
        NextAction("aq40 cthun dismount", ACTION_EMERGENCY + 8) }));

    triggers.push_back(new TriggerNode("aq40 cthun stomach airborne", {
        NextAction("aq40 cthun drop to floor", ACTION_EMERGENCY + 7) }));

    // ~50k per tick, 5y either side of the Eye's facing, unlimited range.
    triggers.push_back(new TriggerNode("aq40 cthun in glare path", {
        NextAction("aq40 cthun dodge glare", ACTION_EMERGENCY + 5) }));

    // Break the Green Beam chain at its source during the 2s cast.
    triggers.push_back(new TriggerNode("aq40 cthun near beam target", {
        NextAction("aq40 cthun clear beam", ACTION_EMERGENCY + 4) }));

    // The Eye's first four beams all go to the puller; it drags them to the far side so the raid
    // can spread.
    triggers.push_back(new TriggerNode("aq40 cthun opening puller", {
        NextAction("aq40 cthun run to far side", ACTION_EMERGENCY + 3) }));

    // Stomach: walk into range of the Flesh Tentacle (pathfinding reach fails in there). Below
    // "focus target" so the target is chosen first.
    triggers.push_back(new TriggerNode("aq40 cthun stomach far from tentacle", {
        NextAction("aq40 cthun stomach close in", ACTION_EMERGENCY) }));

    // Below the hazard moves: dying while dutifully retargeting is a poor trade.
    triggers.push_back(new TriggerNode("aq40 cthun wrong target", {
        NextAction("aq40 cthun focus target", ACTION_EMERGENCY + 1) }));

    // FIXED spots, spaced >= 12y by construction: everyone returns to their own spot whenever off it
    // (melee stage off the puller's lane until its 4th beam has landed). No disperse.
    triggers.push_back(new TriggerNode("aq40 cthun not formed", {
        NextAction("aq40 cthun form up", ACTION_RAID + 3) }));

    // ---- Huhuran ----
    // Spec docs/superpowers/specs/2026-10-20-playerbot-aq40-huhuran-design.md (overlay repo), §4.2-4.3.

    triggers.push_back(new TriggerNode("aq40 huhuran not in combat", {
        NextAction("aq40 huhuran erase trackers", ACTION_EMERGENCY + 11) }));

    // The MT's drag onto P: close, take her, back her toward T while she is on it and not parked.
    triggers.push_back(new TriggerNode("aq40 huhuran mt has work", {
        NextAction("aq40 huhuran park boss", ACTION_RAID + 4) }));

    // Stock off-tanks idle while she is on the MT (FindTargetForTankStrategy); she is taunt-immune, so
    // backup threat must be built by attacking. Rev 2 (spec §7.2 #3): also walks each off-tank to its melee
    // spot beside the MT, so an MT death leaves her turning to a body where the MT stood.
    triggers.push_back(new TriggerNode("aq40 huhuran off tank idle", {
        NextAction("aq40 huhuran off tank engage", ACTION_RAID + 3) }));

    // Ring spots, latched at engage (rev 4, spec §9.2): ranged and healers form the rings while the MT drags.
    triggers.push_back(new TriggerNode("aq40 huhuran off spot", {
        NextAction("aq40 huhuran hold spot", ACTION_RAID + 3) }));

    // Rev 2 (spec §7.2 #2): the threat hard stop, at BWL's "bwl threat hold" relevance. The multiplier's
    // vetoes cannot stop an auto-attack or auto-shot that is already running. Healers are never active.
    triggers.push_back(new TriggerNode("aq40 huhuran threat hold", {
        NextAction("aq40 huhuran threat hold", ACTION_RAID + 1) }));

    // Rev 2 (spec §7.2 #4): Berserk tank healers. BWL's tank-only priest heal sits at ACTION_RAID + 1, which
    // is above every stock heal (ACTION_CRITICAL_HEAL 30 and its +N rows); below the hold-spot row so a
    // displaced tank healer walks back first. Healers are never active on the threat hold, so the two
    // rows never compete.
    triggers.push_back(new TriggerNode("aq40 huhuran tank heal", {
        NextAction("aq40 huhuran tank heal", ACTION_RAID + 1) }));

    // Rev 3 (spec §8.2 #2): the MT's Berserk defensive outranks the park/threat rows (and its own rotation):
    // pull 2's MT died within ~5 s of Berserk. Off-GCD or instant, so it costs the tank rotation one tick.
    triggers.push_back(new TriggerNode("aq40 huhuran mt berserk defensive", {
        NextAction("aq40 huhuran mt berserk defensive", ACTION_EMERGENCY) }));

    // ---- Viscidus ----
    // Mechanics as scripted in this core: see Aq40ViscidusHelpers.h.

    // Toxic Slime clouds: step out (melee flee keeps them near the target).
    triggers.push_back(new TriggerNode("aq40 viscidus toxin", {
        NextAction("aq40 viscidus avoid toxin", ACTION_EMERGENCY + 2) }));

    // Frozen (15 s window): everyone not needed for healing walks into melee and white-swings; only
    // white hits count toward the 150 that shatter him.
    triggers.push_back(new TriggerNode("aq40 viscidus shatter", {
        NextAction("aq40 viscidus shatter", ACTION_EMERGENCY + 1) }));

    // Slowed More (150+ of 200 frost hits): non-frost DPS and tanks get into melee early and swing, so
    // the 15 s window is spent hitting, not walking. Below the frost row's casters it does not touch.
    triggers.push_back(new TriggerNode("aq40 viscidus prestage", {
        NextAction("aq40 viscidus shatter", ACTION_RAID + 4) }));

    // Glob phase: every glob killed is 5% he does not get back.
    triggers.push_back(new TriggerNode("aq40 viscidus globs", {
        NextAction("aq40 viscidus kill globs", ACTION_RAID + 3) }));

    // Frost phase: frost spell hits are the only thing that freezes him (200 hits). Above the class
    // rotations; inactive between castable frost spells so the rotation fills the gaps.
    triggers.push_back(new TriggerNode("aq40 viscidus frost", {
        NextAction("aq40 viscidus frost", ACTION_RAID + 2) }));

    LOG_DEBUG("playerbots", "[Aq40Cthun] strategy loaded: cthun={} eye={} exitAT={} acidExit={}",
              TempleOfAhnQirajHelpers::AQT_DATA_CTHUN,
              TempleOfAhnQirajHelpers::AQT_DATA_EYE_OF_CTHUN,
              TempleOfAhnQirajHelpers::AT_CTHUN_STOMACH_EXIT,
              TempleOfAhnQirajHelpers::CTHUN_ACID_EXIT_STACKS);

    LOG_DEBUG("playerbots",
              "[Aq40Twins] strategy loaded: twins={} veklor={} veknilash={} kiteTo={:.0f} "
              "engage={:.0f} guard={:.0f}",
              TempleOfAhnQirajHelpers::AQT_DATA_TWIN_EMPERORS,
              TempleOfAhnQirajHelpers::AQT_DATA_VEKLOR,
              TempleOfAhnQirajHelpers::AQT_DATA_VEKNILASH,
              TempleOfAhnQirajHelpers::TWINS_SEAT_SEPARATION,
              TempleOfAhnQirajHelpers::TWINS_TANK_ENGAGE_RANGE,
              TempleOfAhnQirajHelpers::TWINS_SEPARATION_GUARD);

    LOG_DEBUG("playerbots", "[Aq40Huhuran] strategy loaded: huhuran={} npc={} park=({:.1f},{:.1f})",
              TempleOfAhnQirajHelpers::AQT_DATA_HUHURAN,
              TempleOfAhnQirajHelpers::NPC_HUHURAN,
              TempleOfAhnQirajHelpers::HUHURAN_PARK.GetPositionX(),
              TempleOfAhnQirajHelpers::HUHURAN_PARK.GetPositionY());
    if constexpr (TempleOfAhnQirajHelpers::HUHURAN_STATIONS_PROVISIONAL)
        LOG_WARN("playerbots", "[Aq40Huhuran] park/MT stations are PROVISIONAL (patrol centroid): the Huhuran "
                               "strategy is INERT (only the Wyvern Sting dispel rule runs) until they are authored "
                               "with tools/aq40-huhuran-stations.py");
}

void RaidAq40Strategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    // BOTH ship in the first cut. Shipping the target-hold veto later cost the previous attempt
    // four revisions.
    multipliers.push_back(new TwinEmperorsMovementMultiplier(botAI));
    multipliers.push_back(new TwinEmperorsTargetHoldMultiplier(botAI));
    multipliers.push_back(new Aq40CthunMovementMultiplier(botAI));
    multipliers.push_back(new Aq40CthunTargetHoldMultiplier(botAI));
    multipliers.push_back(new Aq40CthunCastSafetyMultiplier(botAI));
    // ---- Huhuran ----
    multipliers.push_back(new Aq40HuhuranMovementMultiplier(botAI));
    multipliers.push_back(new Aq40HuhuranTargetHoldMultiplier(botAI));
    multipliers.push_back(new Aq40HuhuranTauntMultiplier(botAI));
    multipliers.push_back(new Aq40HuhuranThreatMultiplier(botAI));
    multipliers.push_back(new Aq40HuhuranCooldownHoldMultiplier(botAI));
    // ---- Viscidus ----
    multipliers.push_back(new Aq40ViscidusMultiplier(botAI));
}

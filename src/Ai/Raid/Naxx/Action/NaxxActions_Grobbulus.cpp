/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include <cmath>

#include "Group.h"
#include "NaxxActions.h"
#include "PathGenerator.h"
#include "Playerbots.h"
#include "Timer.h"

namespace
{
    constexpr float DROP_MIN_FROM_BOSS = 15.0f;    // the cloud must not land under the boss / the melee
    constexpr float DROP_MIN_FROM_MEMBER = 12.0f;  // Mutating Explosion + the new cloud stay off every raid member
    constexpr float DROP_CLOUD_MARGIN = 4.0f;      // stay this far outside the edge of an existing cloud
    constexpr float DROP_MAX_Z_STEP = 4.0f;        // no spot on a ledge / in the pit below
    constexpr uint32 DROP_REPICK_MS = 3000;
    constexpr float ROTATE_CLOUD_MARGIN = 3.0f;
}

// Old spot search failed at the room's wall: "behind the boss" 24 yd and "away from the boss" 18 yd pointed out of
// the room whenever the tank stood near the edge (Playerbots.log 11-23: go behind / move away FAILED 500+ times).
// Now: 48 points 16 / 22 / 28 yd around the bot, the reachable one farthest from the raid wins.
bool GrobbulusDropCloudAction::PickSpot(Unit* boss, float& x, float& y, float& z)
{
    std::list<Creature*> const clouds = NaxxGrobbulus::FindClouds(bot);

    std::vector<std::pair<float, float>> members;
    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == bot || !member->IsAlive() || !member->IsInMap(bot))
                continue;
            members.emplace_back(member->GetPositionX(), member->GetPositionY());
        }
    }

    struct Candidate
    {
        float x, y, z, score;
    };
    std::vector<Candidate> candidates;
    float const bx = bot->GetPositionX(), by = bot->GetPositionY(), bz = bot->GetPositionZ();
    for (float dist : {16.0f, 22.0f, 28.0f})
    {
        for (uint32 i = 0; i < 16; ++i)
        {
            float const angle = 2.0f * float(M_PI) * i / 16.0f;
            float const cx = bx + std::cos(angle) * dist;
            float const cy = by + std::sin(angle) * dist;
            if (boss->GetExactDist2d(cx, cy) < DROP_MIN_FROM_BOSS ||
                NaxxGrobbulus::InCloud(clouds, cx, cy, DROP_CLOUD_MARGIN))
                continue;

            float nearest = 40.0f;
            for (auto const& m : members)
                nearest = std::min(nearest, std::hypot(m.first - cx, m.second - cy));
            if (nearest < DROP_MIN_FROM_MEMBER)
                continue;

            float const cz = bot->GetMap()->GetHeight(bot->GetPhaseMask(), cx, cy, bz + 3.0f, true, 8.0f);
            if (cz <= INVALID_HEIGHT || std::fabs(cz - bz) > DROP_MAX_Z_STEP)
                continue;

            candidates.push_back({cx, cy, cz, nearest * 2.0f - dist * 0.5f});
        }
    }

    std::sort(candidates.begin(), candidates.end(),
              [](Candidate const& a, Candidate const& b) { return a.score > b.score; });

    // Navmesh check only for the best few: a full route, not much longer than the straight line (no detour round a
    // wall into the raid).
    uint32 checked = 0;
    for (Candidate const& c : candidates)
    {
        if (++checked > 4)
            break;
        PathGenerator path(bot);
        path.CalculatePath(c.x, c.y, c.z, false);
        if (!(path.GetPathType() & PATHFIND_NORMAL))
            continue;
        if (path.getPathLength() > bot->GetExactDist2d(c.x, c.y) * 1.6f + 5.0f)
            continue;
        x = c.x;
        y = c.y;
        z = c.z;
        return true;
    }
    return false;
}

bool GrobbulusDropCloudAction::Execute(Event /*event*/)
{
    Unit* boss = AI_VALUE(Unit*, "boss target");
    if (!boss)
        return false;

    uint32 const now = getMSTime();
    bool repick = spotMs == 0 || getMSTimeDiff(spotMs, now) > DROP_REPICK_MS ||
                  NaxxGrobbulus::InCloud(NaxxGrobbulus::FindClouds(bot), spotX, spotY, 2.0f);
    if (repick)
    {
        spotMs = now;
        if (!PickSpot(boss, spotX, spotY, spotZ))
        {
            // No free spot found: at least get off the boss, 18 yd straight out through the bot.
            float const angle = boss->GetAngle(bot);
            spotX = boss->GetPositionX() + std::cos(angle) * 18.0f;
            spotY = boss->GetPositionY() + std::sin(angle) * 18.0f;
            spotZ = bot->GetPositionZ();
        }
    }

    if (bot->GetExactDist2d(spotX, spotY) < 2.0f)
        return false;

    return MoveTo(bot->GetMapId(), spotX, spotY, spotZ, false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
}

// The next ring waypoint ahead; a waypoint inside a cloud or one the move to fails is skipped (old code stopped:
// 7 of 16 rotations FAILED on 11-23 and the boss stayed in its clouds).
bool GrobbulusRotateAction::Execute(Event /*event*/)
{
    std::list<Creature*> const clouds = NaxxGrobbulus::FindClouds(bot);
    uint32 point = GetCurrWaypoint();
    for (uint32 tries = 0; tries < 3; ++tries)
    {
        auto const& wp = waypoints[point];
        if (!NaxxGrobbulus::InCloud(clouds, wp.first, wp.second, ROTATE_CLOUD_MARGIN) &&
            MoveTo(bot->GetMapId(), wp.first, wp.second, bot->GetPositionZ(), false, false, false, false,
                   MovementPriority::MOVEMENT_COMBAT))
        {
            ++call_counters;
            return true;
        }
        point = clockwise ? (point + 1) % intervals : (point + intervals - 1) % intervals;
    }
    return false;
}

uint32 GrobbulusRotateAction::GetCurrWaypoint()
{
    uint32 current = FindNearestWaypoint();
    if (clockwise)
        return (current + 1) % intervals;

    return (current + intervals - 1) % intervals;
}

bool GrobbulusKillSlimeAction::Execute(Event /*event*/)
{
    Creature* slime = NaxxGrobbulus::NearestFalloutSlime(bot, 40.0f);
    if (!slime || AI_VALUE(Unit*, "current target") == slime)
        return false;

    return Attack(slime);
}

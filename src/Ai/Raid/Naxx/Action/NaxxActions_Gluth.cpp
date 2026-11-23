/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include <cmath>

#include "NaxxActions.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "SharedDefines.h"

namespace
{
    constexpr float GROUND_Z_TOLERANCE = 6.0f;     // no spot on a ledge / in a pit
    constexpr float RANGED_MAX_FROM_BOSS = 24.0f;  // ranged dps stay inside spell range of Gluth and the chows
    constexpr float HEAL_MAX_FROM_BOSS = 28.0f;
    constexpr float IDLE_RADIUS = 6.0f;
    constexpr float CHOW_SEARCH_RANGE = 40.0f;   // the off-tank goes and gets a chow this far away
    constexpr float TAUNT_RANGE = 25.0f;
    constexpr float KITE_MIN_FROM_BOSS = 10.0f;  // Gluth eats a chow that gets within 6.5 yd of him
    constexpr float TRAP_RANGE = 9.0f;           // Frost Trap slows everything within 10 yd of it
    constexpr float NOVA_RANGE = 8.0f;
    constexpr float SLOW_SHOT_RANGE = 30.0f;

    struct GluthRoom
    {
        Unit* boss = nullptr;
        std::vector<Unit*> chows;           // alive, not decimated: running at Gluth
        std::vector<Unit*> decimatedChows;  // 5% health, following Gluth
    };

    // Everything Gluth's fight cares about, from the possible-targets list (already limited to hostile units in
    // sight range). Actions only: this walks the list.
    GluthRoom ScanRoom(PlayerbotAI* botAI, Unit* knownBoss)
    {
        GluthRoom room;
        room.boss = knownBoss;
        GuidVector const attackers = botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets")->Get();
        for (ObjectGuid const& guid : attackers)
        {
            Unit* unit = botAI->GetUnit(guid);
            if (!unit || !unit->IsAlive())
                continue;

            if (NaxxGluth::IsChow(unit))
            {
                if (NaxxGluth::IsDecimated(unit))
                    room.decimatedChows.push_back(unit);
                else
                    room.chows.push_back(unit);
            }
            else if (unit->GetEntry() == NaxxGluth::NpcGluth)
                room.boss = unit;
        }
        return room;
    }

    // The unit closest to `from` in the plane.
    Unit* Nearest(std::vector<Unit*> const& units, WorldObject const* from)
    {
        Unit* best = nullptr;
        float bestDist = 0.0f;
        for (Unit* unit : units)
        {
            float const dist = unit->GetExactDist2d(from);
            if (!best || dist < bestDist)
            {
                best = unit;
                bestDist = dist;
            }
        }
        return best;
    }

    // True when there is ground at (x, y) at about the bot's height (the room is flat; this rejects spots outside it).
    bool HasGround(Player* bot, float x, float y)
    {
        float const z = bot->GetMap()->GetHeight(bot->GetPhaseMask(), x, y, bot->GetPositionZ() + 3.0f, true, 8.0f);
        return z > INVALID_HEIGHT && std::fabs(z - bot->GetPositionZ()) <= GROUND_Z_TOLERANCE;
    }
}  // namespace

// Who hits what:
//  - main tank / first off-tank: Gluth (they trade him on Mortal Wound).
//  - second off-tank: the chows, picked up and kited away from Gluth (a chow that reaches him is eaten: +5% boss
//    health). A chow's only threat target is Gluth, so it has to be taunted.
//  - hunters: chows on their way to Gluth, the one closest to him first.
//  - everyone else: after Decimate the chow closest to Gluth (the next one eaten), otherwise Gluth.
bool GluthChooseTargetAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    GluthRoom const room = ScanRoom(botAI, helper.Boss());
    Unit* boss = room.boss;
    Unit* current = AI_VALUE(Unit*, "current target");
    Unit* target = nullptr;
    WorldObject const* anchor = boss ? static_cast<WorldObject const*>(boss) : static_cast<WorldObject const*>(bot);

    if (NaxxGluth::IsSwapTank(bot))
        target = boss;
    else if (PlayerbotAI::IsAssistTankOfIndex(bot, 1))
    {
        // Keep the chow already following us; look for the next one only when we hold none.
        if (current && NaxxGluth::IsChow(current) && current->IsAlive() && !NaxxGluth::IsDecimated(current))
        {
            if (current->GetVictim() == bot)
                return false;

            target = current;
        }
        else
        {
            std::vector<Unit*> candidates;
            for (Unit* chow : room.chows)
                if (chow->GetVictim() != bot && bot->GetExactDist2d(chow) <= CHOW_SEARCH_RANGE)
                    candidates.push_back(chow);

            target = Nearest(candidates, anchor);
        }

        // The chow chases Gluth, not us, until our threat beats his (zero): taunt it.
        if (target && target == current && target->GetVictim() != bot && bot->GetExactDist2d(target) <= TAUNT_RANGE)
            return botAI->DoSpecificAction("taunt spell", Event(), true);
    }
    else if (botAI->GetClassIndex(bot, CLASS_HUNTER) == 0 || botAI->GetClassIndex(bot, CLASS_HUNTER) == 1)
    {
        // Slow and shoot the chows before they reach Gluth. A chow we hit turns on us: keep shooting it.
        std::vector<Unit*> candidates;
        for (Unit* chow : room.chows)
            if ((chow->GetVictim() == boss || chow->GetVictim() == bot) &&
                bot->GetExactDist2d(chow) <= sPlayerbotAIConfig.SpellDistance)
                candidates.push_back(chow);

        target = Nearest(candidates, anchor);
        if (!target)
            target = boss;
    }
    else
    {
        // After Decimate the chows follow Gluth. Kill the one closest to him first, it is the next one he eats.
        if (boss)
            target = Nearest(room.decimatedChows, boss);

        if (!target)
            target = boss;
    }

    if (!target || current == target)
        return false;

    return Attack(target, target == boss);
}

bool GluthPositionAction::HasGroundAt(float x, float y) { return HasGround(bot, x, y); }

// Spot for ranged dps and healers: the fixed room spot, but never farther than maxFromBoss from Gluth (in 10 man he
// stands 30+ yd from it, out of spell range, and the bots stood there casting nothing).
std::pair<float, float> GluthPositionAction::Staging(std::pair<float, float> const& fixed, float maxFromBoss)
{
    Unit* boss = helper.Boss();
    if (!boss)
        return fixed;

    float const dist = boss->GetExactDist2d(fixed.first, fixed.second);
    if (dist <= maxFromBoss)
        return fixed;

    float const k = maxFromBoss / dist;
    std::pair<float, float> const spot = {boss->GetPositionX() + (fixed.first - boss->GetPositionX()) * k,
                                          boss->GetPositionY() + (fixed.second - boss->GetPositionY()) * k};
    return HasGroundAt(spot.first, spot.second) ? spot : fixed;
}

bool GluthPositionAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    Unit* boss = helper.Boss();
    bool const raid25 = helper.Is25Man();
    float const z = bot->GetPositionZ();

    if (NaxxGluth::IsSwapTank(bot))
    {
        if (!AI_VALUE2(bool, "has aggro", "boss target"))
            return false;

        // Hold Gluth at the far spot so the chows have the whole room to cross.
        std::pair<float, float> const& spot = raid25 ? helper.mainTankPos25 : helper.mainTankPos10;
        if (!HasGroundAt(spot.first, spot.second))
            return false;

        if (MoveTo(NAXX_MAP_ID, spot.first, spot.second, z, false, false, false, false,
                   MovementPriority::MOVEMENT_COMBAT))
            return true;

        return MoveInside(NAXX_MAP_ID, spot.first, spot.second, z, 2.0f, MovementPriority::MOVEMENT_COMBAT);
    }

    if (PlayerbotAI::IsAssistTankOfIndex(bot, 1))
    {
        Unit* current = AI_VALUE(Unit*, "current target");
        bool const holdsChow =
            current && NaxxGluth::IsChow(current) && current->IsAlive() && !NaxxGluth::IsDecimated(current);
        if (holdsChow)
        {
            // Not holding it yet: Attack() closes in on it.
            if (current->GetVictim() != bot)
                return false;

            // Kite: run the ring ahead of the chow, skipping points close to Gluth or off the floor.
            uint32 point = (FindNearestWaypoint() + 1) % intervals;
            for (uint32 tries = 0; tries < 3; ++tries, point = (point + 1) % intervals)
            {
                auto const& wp = waypoints[point];
                if (boss && boss->GetExactDist2d(wp.first, wp.second) < KITE_MIN_FROM_BOSS)
                    continue;

                if (!HasGroundAt(wp.first, wp.second))
                    continue;

                if (MoveTo(bot->GetMapId(), wp.first, wp.second, z, false, false, false, false,
                           MovementPriority::MOVEMENT_COMBAT))
                    return true;
            }
            return false;
        }

        // Waiting for the next chow: stand in the middle of the room, between the pipes and Gluth.
        if (HasGroundAt(center_x, center_y))
            return MoveInside(NAXX_MAP_ID, center_x, center_y, z, IDLE_RADIUS, MovementPriority::MOVEMENT_COMBAT);

        return false;
    }

    // The tolerances matter: with a radius of 0 MoveInside never reports "arrived" and starves every
    // lower-relevance action (the slow-down and the class rotation).
    if (PlayerbotAI::IsRangedDps(bot))
    {
        uint32 const hunterIndex = botAI->GetClassIndex(bot, CLASS_HUNTER);
        if (raid25 && bot->getClass() == CLASS_HUNTER && hunterIndex <= 1)
        {
            // The two slow-down hunters stand on the chows' routes.
            auto const& spot = hunterIndex == 0 ? helper.leftSlowDownPos : helper.rightSlowDownPos;
            if (!HasGroundAt(spot.first, spot.second))
                return false;

            return MoveInside(NAXX_MAP_ID, spot.first, spot.second, z, 1.5f, MovementPriority::MOVEMENT_COMBAT);
        }

        auto const spot = Staging(helper.rangedPos, RANGED_MAX_FROM_BOSS);
        return MoveInside(NAXX_MAP_ID, spot.first, spot.second, z, 3.0f, MovementPriority::MOVEMENT_COMBAT);
    }

    if (PlayerbotAI::IsHeal(bot))
    {
        auto const spot = Staging(helper.healPos, HEAL_MAX_FROM_BOSS);
        return MoveInside(NAXX_MAP_ID, spot.first, spot.second, z, 3.0f, MovementPriority::MOVEMENT_COMBAT);
    }

    return false;
}

bool GluthSlowdownAction::isUseful() { return bot->getClass() == CLASS_HUNTER || bot->getClass() == CLASS_MAGE; }

// Hunters: Tranquilizing Shot on Gluth's Enrage (every 22 s, +100% attack speed), Frost Trap and Concussive Shot on
// the chows running at him. Mages: Frost Nova on a chow that reached them. Slowed or rooted, a chow dies before it
// is eaten.
bool GluthSlowdownAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    Unit* boss = helper.Boss();
    if (bot->getClass() == CLASS_HUNTER && boss && bot->GetExactDist2d(boss) <= SLOW_SHOT_RANGE &&
        NaxxSpellIds::GetAnyAura(boss, {NaxxSpellIds::Enrage10, NaxxSpellIds::Enrage25}) &&
        botAI->CastSpell("tranquilizing shot", boss))
        return true;

    GluthRoom const room = ScanRoom(botAI, boss);
    Unit* closest = Nearest(room.chows, bot);
    if (!closest)
        return false;

    float const dist = bot->GetExactDist2d(closest);
    if (bot->getClass() == CLASS_MAGE)
        return dist <= NOVA_RANGE && botAI->CastSpell("frost nova", bot);

    // Hunter. The trap goes under the hunter, so only when a chow is about to pass through it.
    if (dist <= TRAP_RANGE && botAI->CastSpell("frost trap", bot))
        return true;

    return dist <= SLOW_SHOT_RANGE && closest->GetVictim() == bot && botAI->CastSpell("concussive shot", closest);
}

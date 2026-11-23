/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_NAXXBOSSHELPER_H
#define PLAYERBOTS_NAXXBOSSHELPER_H

#include "AiObject.h"
#include "EventMap.h"
#include "Group.h"
#include "Log.h"
#include "NamedObjectContext.h"
#include "NaxxSpellIds.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "ScriptedCreature.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "Timer.h"
#include <array>
#include <cmath>
#include <string>

class Aura;

const uint32 NAXX_MAP_ID = 533;

template <class BossAiType>
class GenericBossHelper : public AiObject
{
public:
    GenericBossHelper(PlayerbotAI* botAI, std::string name) : AiObject(botAI), _name(name) {}
    virtual bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            _unit = nullptr;

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            _unit = nullptr;

        if (!_unit)
        {
            _unit = AI_VALUE2(Unit*, "find target", _name);
            if (!_unit)
                return false;

            _target = _unit->ToCreature();
            if (!_target)
                return false;

            _ai = dynamic_cast<BossAiType*>(_target->GetAI());
            if (!_ai)
                return false;

            _event_map = &_ai->events;
            if (!_event_map)
                return false;
        }
        if (!_event_map)
            return false;

        _timer = getMSTime();
        return true;
    }
    virtual void Reset()
    {
        _unit = nullptr;
        _target = nullptr;
        _ai = nullptr;
        _event_map = nullptr;
        _timer = 0;
    }

protected:
    std::string _name;
    Unit* _unit = nullptr;
    Creature* _target = nullptr;
    BossAiType* _ai = nullptr;
    EventMap* _event_map = nullptr;
    uint32 _timer = 0;
};

// Heigan the Unclean ("safety dance").
//
// Everything here is derived from observable state only; the core boss script (boss_heigan.cpp) is not touched.
// The fight is fully periodic:
//   * slow dance (starts on pull, 90s): eruptions at 15s then every 10s (8 eruptions);
//   * fast dance (45s): Heigan teleports onto his platform and channels Plague Cloud (29350, 45s aura, 1s after
//     the teleport), eruptions at 7s then every 4s (10 eruptions); then back to the slow dance.
// The eruption itself is cast by the floor gameobjects (never by the boss), so it cannot be seen as a boss cast;
// instead the safe spot is computed from the phase clock. In each phase the safe section walks
// waypoint 0 -> 1 -> 2 -> 3 -> 2 -> 1 -> 0 -> ... (the core's sections 3,2,1,0,1,2,3,...).
// The phase clock is exact during the fast dance (Plague Cloud remaining duration) and derived from that for the
// following slow dances; only the very first slow dance is anchored on the moment the raid saw the pull.
// The clock is shared between all bots fighting the same Heigan so a bot that died and got resurrected mid-fight
// (or joined late) picks the schedule up again.
class HeiganBossHelper : public AiObject
{
public:
    static constexpr uint32 WaypointCount = 4;
    // Section centres, index 0 is the section that is safe at the first eruption of every phase.
    static constexpr std::array<float, WaypointCount> WaypointX = {2794.88f, 2775.49f, 2762.30f, 2755.99f};
    static constexpr std::array<float, WaypointCount> WaypointY = {-3668.12f, -3674.43f, -3684.59f, -3703.96f};
    // Heigan's platform: ranged/healers stand here during the slow dance, nobody may be near it during the fast one.
    static constexpr float PlatformX = 2794.26f;
    static constexpr float PlatformY = -3706.67f;
    static constexpr float PlatformZ = 276.54f;
    static constexpr float PlatformRadius = 10.0f;

    static constexpr uint32 SlowFirstEruptionMs = 15000;
    static constexpr uint32 SlowEruptionIntervalMs = 10000;
    static constexpr uint32 SlowEruptionCount = 8;
    static constexpr uint32 SlowPhaseDurationMs = 90000;
    static constexpr uint32 FastFirstEruptionMs = 7000;
    static constexpr uint32 FastEruptionIntervalMs = 4000;
    static constexpr uint32 FastEruptionCount = 10;
    static constexpr uint32 FastPhaseDurationMs = 45000;
    static constexpr uint32 PlagueCloudDelayMs = 1000;    // Plague Cloud is cast 1s after the teleport
    // Do not leave the current safe spot until this long after the computed eruption time (scheduler jitter).
    static constexpr uint32 EruptionSafetyMarginMs = 300;
    static constexpr float SafeSpotTolerance = 4.0f;

    struct FightState
    {
        bool fastPhase = false;
        uint32 phaseStartMs = 0;
        bool exact = false;   // phaseStartMs derived from the Plague Cloud aura (directly or via the phase length)
        uint32 lastSeenMs = 0;
    };

    explicit HeiganBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}

    // Finds Heigan and refreshes the shared fight clock. False when the bot is not fighting Heigan.
    bool UpdateBossAI();
    Unit* GetBoss() const { return _unit; }
    bool IsFastPhase() const { return _fastPhase; }
    uint32 GetPhaseElapsedMs() const { return _phaseElapsedMs; }
    // Number of eruptions of the current phase that already happened (safety margin applied).
    uint32 GetEruptionIndex() const;
    // Waypoint (0..3) the bot has to stand at right now.
    uint32 GetSafeWaypoint() const;
    uint32 GetMsUntilNextEruption() const;
    bool IsAtWaypoint(uint32 index, float tolerance = SafeSpotTolerance) const;
    // Ranged bots wait on the platform during the slow dance until its last eruption is over, then head to the
    // first fast-dance spot.
    bool ShouldRangedHoldPlatform() const { return !_fastPhase && GetEruptionIndex() < SlowEruptionCount; }
    // Melee always dance, ranged only during the fast dance. A main tank without aggro is free to go get it.
    bool ShouldDance();
    // Safe to stand still (e.g. cast) for the given time without missing the next move.
    bool CanStandStillFor(uint32 ms);

private:
    void Reset()
    {
        _unit = nullptr;
        _fastPhase = false;
        _phaseElapsedMs = 0;
    }

    // Decide from the boss state whether the fast dance is on right now.
    bool DetectFastPhase(FightState const& state, bool plagueCloudUp, bool idleOnPlatform, bool firstObservation,
                         uint32 elapsed) const;
    // Move the shared clock to the phase we just observed.
    static void UpdateFightState(FightState& state, bool fast, Aura const* plagueCloud, bool firstObservation,
                                 uint32 now);

    Unit* _unit = nullptr;
    bool _fastPhase = false;
    uint32 _phaseElapsedMs = 0;
};

class KelthuzadBossHelper : public AiObject
{
public:
    KelthuzadBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    const std::pair<float, float> center = {3716.19f, -5106.58f};
    const std::pair<float, float> tank_pos = {3709.19f, -5104.86f};
    const std::pair<float, float> assist_tank_pos = {3746.05f, -5112.74f};
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            Reset();

        if (!_unit)
            _unit = AI_VALUE2(Unit*, "find target", "kel'thuzad");

        return _unit != nullptr;
    }
    bool IsPhaseOne() { return _unit && _unit->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE); }
    bool IsPhaseTwo() { return _unit && !_unit->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE); }
    Unit* GetAnyShadowFissure()
    {
        Unit* shadow_fissure = nullptr;
        GuidVector units = *context->GetValue<GuidVector>("nearest triggers");
        for (auto i = units.begin(); i != units.end(); i++)
        {
            Unit* unit = botAI->GetUnit(*i);
            if (!unit)
                continue;
            if (botAI->EqualLowercaseName(unit->GetName(), "shadow fissure"))
                shadow_fissure = unit;
        }
        return shadow_fissure;
    }

private:
    void Reset() { _unit = nullptr; }

    Unit* _unit = nullptr;
};

class RazuviousBossHelper : public AiObject
{
public:
    RazuviousBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            Reset();

        if (!_unit)
            _unit = AI_VALUE2(Unit*, "find target", "instructor razuvious");

        return _unit != nullptr;
    }

private:
    void Reset() { _unit = nullptr; }

    Unit* _unit = nullptr;
};

class SapphironBossHelper : public AiObject
{
public:
    const std::pair<float, float> mainTankPos = {3512.07f, -5274.06f};
    const std::pair<float, float> center = {3517.31f, -5253.74f};
    const float GENERIC_HEIGHT = 137.29f;
    SapphironBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            Reset();

        if (!_unit)
        {
            _unit = AI_VALUE2(Unit*, "find target", "sapphiron");
            if (!_unit)
                return false;
        }
        bool now_flying = _unit->IsFlying();
        if (_was_flying && !now_flying)
            _last_land_ms = getMSTime();

        _was_flying = now_flying;
        return true;
    }
    bool IsPhaseGround() { return _unit && !_unit->IsFlying(); }
    bool IsPhaseFlight() { return _unit && _unit->IsFlying(); }
    bool JustLanded()
    {
        if (!_last_land_ms)
            return false;

        return getMSTime() - _last_land_ms <= POSITION_TIME_AFTER_LANDED;
    }
    bool WaitForExplosion()
    {
        if (!IsPhaseFlight())
            return false;

        Group* group = bot->GetGroup();
        if (!group)
            return false;

        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member &&
                (NaxxSpellIds::HasAnyAura(member, {NaxxSpellIds::Icebolt10, NaxxSpellIds::Icebolt25}) ||
                 botAI->HasAura("icebolt", member, false, false, -1, true)))
            {
                return true;
            }
        }
        return false;
    }
    bool FindPosToAvoidChill(std::vector<float>& dest)
    {
        Aura* aura = NaxxSpellIds::GetAnyAura(bot, {NaxxSpellIds::Chill10, NaxxSpellIds::Chill25});
        if (!aura)
        {
            // Fallback to name for custom spell data.
            aura = botAI->GetAura("chill", bot);
        }
        if (!aura)
            return false;

        DynamicObject* dyn_obj = aura->GetDynobjOwner();
        if (!dyn_obj)
            return false;

        Unit* currentTarget = AI_VALUE(Unit*, "current target");
        float angle = 0;
        uint32 index = botAI->GetGroupSlotIndex(bot);
        if (currentTarget)
        {
            if (PlayerbotAI::IsRanged(bot))
            {
                if (bot->GetExactDist2d(currentTarget) <= 45.0f)
                    angle = bot->GetAngle(dyn_obj) - M_PI + (rand_norm() - 0.5) * M_PI / 2;
                else
                {
                    if (index % 2 == 0)
                        angle = bot->GetAngle(currentTarget) + M_PI / 2;
                    else
                        angle = bot->GetAngle(currentTarget) - M_PI / 2;
                }
            }
            else
            {
                if (index % 3 == 0)
                    angle = bot->GetAngle(currentTarget);
                else if (index % 3 == 1)
                    angle = bot->GetAngle(currentTarget) + M_PI / 2;
                else
                    angle = bot->GetAngle(currentTarget) - M_PI / 2;
            }
        }
        else
            angle = bot->GetAngle(dyn_obj) - M_PI + (rand_norm() - 0.5) * M_PI / 2;

        dest = {bot->GetPositionX() + cos(angle) * 5.0f, bot->GetPositionY() + sin(angle) * 5.0f, bot->GetPositionZ()};
        return true;
    }

private:
    void Reset()
    {
        _unit = nullptr;
        _was_flying = false;
        _last_land_ms = 0;
    }

    const uint32 POSITION_TIME_AFTER_LANDED = 5000;
    Unit* _unit = nullptr;
    bool _was_flying = false;
    uint32 _last_land_ms = 0;
};

// Gluth (boss_gluth.cpp). Zombie Chow npcs are summoned every 10 s (one at the south-west pipe in 10 man, two at the
// west and south pipes in 25 man) and run at Gluth, who eats one in melee range and heals 5% of his health. Decimate
// leaves every chow at 5% health, passive and following Gluth, so they have to be killed on their way to him.
namespace NaxxGluth
{
    static constexpr uint32 NpcGluth = 15932;
    static constexpr uint32 NpcZombieChow = 16360;
    // Mortal Wound (-10% healing taken per stack, refreshed by every cast): the tanks trade the boss at this many
    // stacks. The stacks fall off 15 s after the last cast, so the tank who just dropped the boss is clean again
    // long before the other one needs the swap back.
    static constexpr uint32 TankSwapStacks = 5;
    static constexpr uint32 TankFreshStacks = 3;
    static constexpr float DecimatedHealthPct = 10.0f;

    inline bool IsChow(Unit const* unit) { return unit && unit->GetEntry() == NpcZombieChow; }

    // A decimated chow is passive (the script sets REACT_PASSIVE) and sits at 5% health.
    inline bool IsDecimated(Unit const* chow)
    {
        if (!chow)
            return false;

        if (Creature const* creature = chow->ToCreature(); creature && creature->HasReactState(REACT_PASSIVE))
            return true;

        return chow->GetHealthPct() <= DecimatedHealthPct;
    }

    inline uint32 MortalWoundStacks(PlayerbotAI* botAI, Unit* unit)
    {
        if (!unit)
            return 0;

        Aura* aura = NaxxSpellIds::GetAnyAura(unit, {NaxxSpellIds::MortalWound10, NaxxSpellIds::MortalWound25});
        if (!aura)
        {
            // Fallback to name for custom spell data.
            aura = botAI->GetAura("mortal wound", unit, false, true);
        }
        return aura ? aura->GetStackAmount() : 0;
    }

    inline bool IsSwapTank(Player* player)
    {
        return PlayerbotAI::IsMainTank(player) || PlayerbotAI::IsAssistTankOfIndex(player, 0);
    }
}  // namespace NaxxGluth

class GluthBossHelper : public AiObject
{
public:
    // Room positions. The 25 man tank pulls Gluth far from the two chow pipes so the chows have a long way to run.
    // Not verified against the navmesh: every use is checked for ground first.
    const std::pair<float, float> mainTankPos25 = {3331.48f, -3109.06f};
    const std::pair<float, float> mainTankPos10 = {3278.29f, -3162.06f};
    const std::pair<float, float> leftSlowDownPos = {3290.68f, -3141.65f};
    const std::pair<float, float> rightSlowDownPos = {3300.78f, -3151.98f};
    const std::pair<float, float> rangedPos = {3301.45f, -3139.29f};
    const std::pair<float, float> healPos = {3303.09f, -3135.24f};

    GluthBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            Reset();

        if (!_unit)
        {
            _unit = AI_VALUE2(Unit*, "find target", "gluth");
            if (!_unit)
                return false;
        }
        return true;
    }
    Unit* Boss() const { return _unit; }
    bool Is25Man() const { return bot->GetMap() && bot->GetMap()->Is25ManRaid(); }

private:
    void Reset() { _unit = nullptr; }

    Unit* _unit = nullptr;
};

class LoathebBossHelper : public AiObject
{
public:
    const std::pair<float, float> mainTankPos = {2877.57f, -3967.00f};
    const std::pair<float, float> rangePos = {2896.96f, -3980.61f};
    LoathebBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            Reset();

        if (!_unit)
            _unit = AI_VALUE2(Unit*, "find target", "loatheb");

        return _unit != nullptr;
    }

private:
    void Reset() { _unit = nullptr; }

    Unit* _unit = nullptr;
};

class FourHorsemenBossHelper : public AiObject
{
public:
    const float posZ = 241.27f;
    const std::pair<float, float> attractPos[2] = {{2502.03f, -2910.90f},
                                                   {2484.61f, -2947.07f}};  // left (sir zeliek), right (lady blaumeux)
    FourHorsemenBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        else if (_combat_start_ms == 0)
            _combat_start_ms = getMSTime();

        if (_sir && (!_sir->IsInWorld() || !_sir->IsAlive()))
            Reset();

        if (!_sir)
        {
            _sir = AI_VALUE2(Unit*, "find target", "sir zeliek");
            if (!_sir)
                return false;
        }
        _lady = AI_VALUE2(Unit*, "find target", "lady blaumeux");
        return true;
    }
    void Reset()
    {
        _sir = nullptr;
        _lady = nullptr;
        _combat_start_ms = 0;
        posToGo = 0;
    }
    bool IsAttracter(Player* bot)
    {
        Difficulty diff = bot->GetRaidDifficulty();
        if (diff == RAID_DIFFICULTY_25MAN_NORMAL)
        {
            return PlayerbotAI::IsAssistRangedDpsOfIndex(bot, 0) || PlayerbotAI::IsAssistHealOfIndex(bot, 0) ||
                   PlayerbotAI::IsAssistHealOfIndex(bot, 1) || PlayerbotAI::IsAssistHealOfIndex(bot, 2);
        }
        return PlayerbotAI::IsAssistRangedDpsOfIndex(bot, 0) || PlayerbotAI::IsAssistHealOfIndex(bot, 0);
    }
    void CalculatePosToGo(Player* bot)
    {
        bool raid25 = bot->GetRaidDifficulty() == RAID_DIFFICULTY_25MAN_NORMAL;
        Unit* lady = _lady;
        if (!lady)
            posToGo = 0;
        else
        {
            uint32 elapsed_ms = _combat_start_ms ? getMSTime() - _combat_start_ms : 0;
            // Interval: 24s - 15s - 15s - ...
            posToGo = !(elapsed_ms <= 9000 || ((elapsed_ms - 9000) / 67500) % 2 == 0);
            if (PlayerbotAI::IsAssistRangedDpsOfIndex(bot, 0) || (raid25 && PlayerbotAI::IsAssistHealOfIndex(bot, 1)))
                posToGo = 1 - posToGo;
        }
    }
    std::pair<float, float> CurrentAttractPos()
    {
        bool raid25 = bot->GetRaidDifficulty() == RAID_DIFFICULTY_25MAN_NORMAL;
        float posX = attractPos[posToGo].first, posY = attractPos[posToGo].second;
        if (posToGo == 1)
        {
            float offset_x = 0.0f;
            float offset_y = 0.0f;
            float bias = 4.5f;
            if (raid25)
            {
                offset_x = -bias;
                offset_y = bias;
            }
            posX += offset_x;
            posY += offset_y;
        }
        return {posX, posY};
    }
    Unit* CurrentAttackTarget()
    {
        if (posToGo == 0)
            return _sir;

        return _lady;
    }

protected:
    Unit* _sir = nullptr;
    Unit* _lady = nullptr;
    uint32 _combat_start_ms = 0;
    int posToGo = 0;
};
class ThaddiusBossHelper : public AiObject
{
public:
    // Stalagg's platform is on the left (west), Feugen's on the right; each add leashes to its tesla coil.
    const std::pair<float, float> tankPosFeugen = {3522.94f, -3002.60f};
    const std::pair<float, float> tankPosStalagg = {3436.14f, -2919.98f};
    const std::pair<float, float> rangedPosFeugen = {3500.45f, -2997.92f};
    const std::pair<float, float> rangedPosStalagg = {3441.01f, -2942.04f};
    const float tankPosZ = 312.61f;
    // The pet platforms are ~8 yd above Thaddius' platform (adds spawn at z 312, the boss at z 303).
    static constexpr float PetPlatformMinZ = 309.0f;
    // boss_thaddius.cpp EVENT_MINION_CHECK_DISTANCE: an add more than 28 yd from its home overloads its tesla coil
    // (raid-wide Tesla Shock). The tank keeps the add well inside that.
    static constexpr float AddLeashHold = 22.0f;
    ThaddiusBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            Reset();

        if (!_unit)
        {
            _unit = AI_VALUE2(Unit*, "find target", "thaddius");
            if (!_unit)
                return false;
        }
        feugen = AI_VALUE2(Unit*, "find target", "feugen");
        stalagg = AI_VALUE2(Unit*, "find target", "stalagg");
        return true;
    }
    // Stalagg and Feugen only feign death: they stay alive at 1 HP, flagged NOT_SELECTABLE, until
    // Thaddius' tesla overload finishes them off or ACTION_RESTORE revives them. Testing IsAlive()
    // alone would latch the pet phase on forever.
    static bool IsPetActive(Unit* pet) { return pet && pet->IsAlive() && !pet->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE); }
    // Neither add found (out of this bot's sight at the pull, or already despawned) while Thaddius is still not
    // attackable: stay in the pet phase, so no bot jumps to Thaddius' platform early; the cross to his platform
    // also runs in his own phase.
    bool IsPhasePet()
    {
        if (!feugen && !stalagg)
            return _unit && _unit->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        return IsPetActive(feugen) || IsPetActive(stalagg);
    }
    bool IsPhaseTransition()
    {
        if (IsPhasePet())
            return false;

        return _unit && _unit->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
    }
    bool IsPhaseThaddius() { return !IsPhasePet() && !IsPhaseTransition(); }
    static bool OnPetPlatform(Unit* unit) { return unit->GetPositionZ() >= PetPlatformMinZ; }

    // Floor height at (x, y) near refZ, or INVALID_HEIGHT when there is no floor there (platform edge, pit).
    float FloorZ(float x, float y, float refZ)
    {
        Map* map = bot->GetMap();
        if (!map)
            return INVALID_HEIGHT;

        float const z = map->GetHeight(bot->GetPhaseMask(), x, y, refZ + 3.0f, true, 8.0f);
        if (z <= INVALID_HEIGHT || std::fabs(z - refZ) > 4.0f)
            return INVALID_HEIGHT;

        return z;
    }

    // Which add a non-tank works on: 0 = Stalagg, 1 = Feugen. Alternating inside the bot's own role (healers, ranged
    // and melee counted separately, in group order) so both adds get dps and heals and die inside the 5 s window;
    // the old "nearest add" sent the raid to whichever platform the bots reached first.
    uint32 ComputeSide()
    {
        Group* group = bot->GetGroup();
        if (!group)
            return 0;

        auto category = [](Player* player) -> uint32
        {
            if (PlayerbotAI::IsTank(player))
                return 0;
            if (PlayerbotAI::IsHeal(player))
                return 1;
            return PlayerbotAI::IsRanged(player) ? 2 : 3;
        };
        uint32 const mine = category(bot);
        uint32 rank = 0;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member == bot)
                break;
            if (member && category(member) == mine)
                ++rank;
        }
        return rank % 2;
    }

    // The add this bot works on. Tanks follow the threat: the add that has them as victim (Magnetic Pull swaps the
    // two tanks and their adds every 20 s, so the tank that lands on the other platform keeps the add it flew to),
    // else the add no other tank holds, else the main tank takes Stalagg and the other tanks Feugen.
    Unit* GetPetFor(uint32 side)
    {
        bool const hasFeugen = IsPetActive(feugen);
        bool const hasStalagg = IsPetActive(stalagg);
        if (!hasFeugen && !hasStalagg)
            return nullptr;
        if (hasFeugen != hasStalagg)
            return hasFeugen ? feugen : stalagg;

        if (PlayerbotAI::IsTank(bot))
        {
            if (stalagg->GetVictim() == bot)
                return stalagg;
            if (feugen->GetVictim() == bot)
                return feugen;

            bool const stalaggHeld = IsOtherTank(stalagg->GetVictim());
            bool const feugenHeld = IsOtherTank(feugen->GetVictim());
            if (stalaggHeld != feugenHeld)
                return stalaggHeld ? feugen : stalagg;

            return PlayerbotAI::IsMainTank(bot) ? stalagg : feugen;
        }
        return side == 0 ? stalagg : feugen;
    }

    // Where to stand for `pet`: the tank holds it on the outer side of its platform, ranged and healers behind that.
    // A spot with no floor under it, or an add already too far from its coil, falls back to the add's own home,
    // which is always on the platform and inside the leash.
    bool PetPhasePos(Unit* pet, bool tank, float& x, float& y, float& z)
    {
        bool const isFeugen = pet == feugen;
        std::pair<float, float> const& pos =
            tank ? (isFeugen ? tankPosFeugen : tankPosStalagg) : (isFeugen ? rangedPosFeugen : rangedPosStalagg);
        x = pos.first;
        y = pos.second;
        z = FloorZ(x, y, tankPosZ);

        Creature* creature = pet->ToCreature();
        if (!creature)
            return z > INVALID_HEIGHT;

        Position const& home = creature->GetHomePosition();
        bool const tooFar = tank && pet->GetExactDist2d(home.GetPositionX(), home.GetPositionY()) > AddLeashHold;
        if (tooFar || z <= INVALID_HEIGHT)
        {
            x = home.GetPositionX();
            y = home.GetPositionY();
            z = FloorZ(x, y, home.GetPositionZ());
            if (z <= INVALID_HEIGHT)
                z = home.GetPositionZ();
        }
        return true;
    }

protected:
    bool IsOtherTank(Unit* victim)
    {
        Player* player = victim ? victim->ToPlayer() : nullptr;
        return player && player != bot && PlayerbotAI::IsTank(player);
    }
    void Reset()
    {
        _unit = nullptr;
        feugen = nullptr;
        stalagg = nullptr;
    }

    Unit* _unit = nullptr;
    Unit* feugen = nullptr;
    Unit* stalagg = nullptr;
};

namespace NaxxGrobbulus
{
    // Poison Cloud npcs (boss_grobbulus_poison_cloud, 10 / 25 man). Their combat reach is the cloud's radius: 2 yd,
    // growing 0.25 yd per second (boss_grobbulus.cpp).
    static constexpr uint32 CloudEntry = 16363;
    static constexpr uint32 CloudEntryHeroic = 29379;
    static constexpr uint32 FalloutSlimeEntry = 16290;        // Slime Spray add (Disease Cloud aura)
    static constexpr uint32 FalloutSlimeEntryHeroic = 29388;

    // Nearest live Fallout Slime to the bot within range, or nullptr.
    inline Creature* NearestFalloutSlime(Player* bot, float range)
    {
        std::list<Creature*> slimes;
        bot->GetCreatureListWithEntryInGrid(slimes, std::vector<uint32>{FalloutSlimeEntry, FalloutSlimeEntryHeroic},
                                            range);
        Creature* best = nullptr;
        for (Creature* s : slimes)
            if (s && s->IsAlive() && s->IsInCombat() && (!best || bot->GetExactDist(s) < bot->GetExactDist(best)))
                best = s;
        return best;
    }

    inline std::list<Creature*> FindClouds(WorldObject const* from, float range = 80.0f)
    {
        std::list<Creature*> clouds;
        from->GetCreatureListWithEntryInGrid(clouds, std::vector<uint32>{CloudEntry, CloudEntryHeroic}, range);
        clouds.remove_if([](Creature* c) { return !c || !c->IsAlive(); });
        return clouds;
    }

    // True when (x, y) is inside a cloud or within margin of its edge.
    inline bool InCloud(std::list<Creature*> const& clouds, float x, float y, float margin)
    {
        for (Creature* c : clouds)
            if (c->GetExactDist2d(x, y) < c->GetCombatReach() + margin)
                return true;
        return false;
    }
}

#endif

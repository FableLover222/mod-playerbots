/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include <cmath>

#include "NaxxActions.h"
#include "NaxxSpellIds.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Timer.h"

namespace
{
    // The jump from a pet platform (z ~312) down onto Thaddius' platform (z ~303): the edge to run to, and the
    // landing spot on the other side of the gap. Left is Stalagg's platform, right Feugen's.
    constexpr float EDGE_LEFT_X = 3462.99f, EDGE_LEFT_Y = -2918.90f, EDGE_Z = 312.00f;
    constexpr float EDGE_RIGHT_X = 3520.65f, EDGE_RIGHT_Y = -2976.51f;
    constexpr float LAND_LEFT_X = 3471.36f, LAND_LEFT_Y = -2910.65f, LAND_Z = 304.02f;
    constexpr float LAND_RIGHT_X = 3528.80f, LAND_RIGHT_Y = -2967.04f;
    // Thaddius' platform, where the raid waits for him while he is still unattackable.
    constexpr float WAIT_X = 3512.19f, WAIT_Y = -2928.58f;
    constexpr float EDGE_REACHED = 2.5f;   // close enough to the edge to jump
    constexpr uint32 JUMP_LOCK_MS = 3000;  // the jump arc takes ~2 s; no new move may cut it short mid-air
    constexpr float POS_REACHED = 1.5f;

    enum Charge
    {
        CHARGE_NONE = 0,
        CHARGE_POSITIVE,
        CHARGE_NEGATIVE
    };

    // Polarity Shift rolls a new charge on every player each 30 s and does not remove the old polarity aura, so a
    // player can briefly carry both: the one with the longer remaining duration is the new one.
    Charge GetCharge(Player* bot, PlayerbotAI* botAI)
    {
        Aura* positive = bot->GetAura(NaxxSpellIds::PositiveCharge10);
        Aura* negative = bot->GetAura(NaxxSpellIds::NegativeCharge10);
        if (positive && negative)
        {
            auto remaining = [](Aura* aura) { return aura->GetDuration() < 0 ? INT32_MAX : aura->GetDuration(); };
            return remaining(positive) >= remaining(negative) ? CHARGE_POSITIVE : CHARGE_NEGATIVE;
        }
        if (positive)
            return CHARGE_POSITIVE;
        if (negative)
            return CHARGE_NEGATIVE;

        if (NaxxSpellIds::HasAnyAura(bot, {NaxxSpellIds::NegativeCharge25, NaxxSpellIds::NegativeChargeStack}) ||
            botAI->HasAura("negative charge", bot, false, false, -1, true))
            return CHARGE_NEGATIVE;
        if (NaxxSpellIds::HasAnyAura(bot, {NaxxSpellIds::PositiveCharge25, NaxxSpellIds::PositiveChargeStack}) ||
            botAI->HasAura("positive charge", bot, false, false, -1, true))
            return CHARGE_POSITIVE;

        return CHARGE_NONE;
    }
}

Unit* ThaddiusAttackNearestPetAction::PickPet()
{
    if (side < 0)
        side = static_cast<int32>(helper.ComputeSide());

    return helper.GetPetFor(static_cast<uint32>(side));
}

bool ThaddiusAttackNearestPetAction::isUseful()
{
    if (!helper.UpdateBossAI() || !helper.IsPhasePet())
    {
        side = -1;  // re-balance on the next pull: the group may have changed
        return false;
    }
    return true;
}

bool ThaddiusAttackNearestPetAction::Execute(Event /*event*/)
{
    Unit* target = PickPet();
    if (!target)
        return false;

    if (!bot->IsWithinLOSInMap(target))
        return MoveTo(target, 0, MovementPriority::MOVEMENT_COMBAT);

    if (AI_VALUE(Unit*, "current target") != target)
        return Attack(target);

    bool const tank = PlayerbotAI::IsTank(bot);
    // Tank: hold the add at the outer side of its platform. A tank that does not have the add yet stays put and the
    // "lose aggro" trigger taunts. Ranged and healers: behind the tank's spot, out of the add's reach.
    if (!(tank ? target->GetVictim() == bot : PlayerbotAI::IsRanged(bot)))
        return false;

    float x, y, z;
    if (!helper.PetPhasePos(target, tank, x, y, z) || bot->GetExactDist2d(x, y) < POS_REACHED)
        return false;

    return MoveTo(NAXX_MAP_ID, x, y, z, false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
}

// Both adds are down and Thaddius is still unattackable (12 s): from a pet platform run to the edge facing his
// platform and jump. The old code jumped only when MoveTo had just failed within ContactDistance of the edge, re-ran
// every tick while still in the air (z is above the pet-platform line for most of the arc, so it sent a fresh move
// to the edge and cut the jump short), and a bot that was late kept trying a navmesh path to his platform.
bool ThaddiusCrossAction::CrossToThaddiusPlatform()
{
    uint32 const now = getMSTime();
    if (jumpMs && getMSTimeDiff(jumpMs, now) < JUMP_LOCK_MS)
        return true;  // still flying, the lower actions must not move the bot now

    bool const left = bot->GetExactDist2d(EDGE_LEFT_X, EDGE_LEFT_Y) < bot->GetExactDist2d(EDGE_RIGHT_X, EDGE_RIGHT_Y);
    float const edgeX = left ? EDGE_LEFT_X : EDGE_RIGHT_X;
    float const edgeY = left ? EDGE_LEFT_Y : EDGE_RIGHT_Y;
    if (bot->GetExactDist2d(edgeX, edgeY) > EDGE_REACHED)
        return MoveTo(NAXX_MAP_ID, edgeX, edgeY, EDGE_Z, false, false, false, false, MovementPriority::MOVEMENT_COMBAT);

    float const landX = left ? LAND_LEFT_X : LAND_RIGHT_X;
    float const landY = left ? LAND_LEFT_Y : LAND_RIGHT_Y;
    float landZ = helper.FloorZ(landX, landY, LAND_Z);
    if (landZ <= INVALID_HEIGHT)
        landZ = LAND_Z;

    if (!JumpTo(NAXX_MAP_ID, landX, landY, landZ, MovementPriority::MOVEMENT_COMBAT))
        return false;

    jumpMs = now;
    return true;
}

bool ThaddiusMoveToPlatformAction::isUseful() { return true; }

bool ThaddiusMoveToPlatformAction::Execute(Event /*event*/)
{
    if (ThaddiusBossHelper::OnPetPlatform(bot) || (jumpMs && getMSTimeDiff(jumpMs, getMSTime()) < JUMP_LOCK_MS))
        return CrossToThaddiusPlatform();

    if (bot->GetExactDist2d(WAIT_X, WAIT_Y) < POS_REACHED * 2.0f)
        return false;

    float z = helper.FloorZ(WAIT_X, WAIT_Y, bot->GetPositionZ());
    if (z <= INVALID_HEIGHT)
        z = bot->GetPositionZ();

    return MoveTo(NAXX_MAP_ID, WAIT_X, WAIT_Y, z, false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
}

bool ThaddiusMovePolarityAction::isUseful() { return true; }

// Thaddius stands in the middle; melee on the two sides of him are ~8 yd from him (inside his large melee reach, so
// Ball Lightning never fires) but ~16 yd from each other, ranged further out. Same charge = same side: negative on
// the Stalagg side, positive on the Feugen side, uncharged (before the first Polarity Shift) at his feet. Tanks go
// to their side too, the boss stays put because he is in reach of both spots.
bool ThaddiusMovePolarityAction::Execute(Event /*event*/)
{
    // Thaddius is up and this bot still stands on a pet platform (late, or resurrected there).
    if (ThaddiusBossHelper::OnPetPlatform(bot) || (jumpMs && getMSTimeDiff(jumpMs, getMSTime()) < JUMP_LOCK_MS))
        return CrossToThaddiusPlatform();

    static constexpr std::pair<float, float> position[6] = {
        {3508.29f, -2920.12f},  // negative melee
        {3501.72f, -2913.36f},  // negative ranged
        {3519.74f, -2931.69f},  // positive melee
        {3524.32f, -2936.26f},  // positive ranged
        {3512.19f, -2928.58f},  // no charge, melee
        {3504.68f, -2936.68f},  // no charge, ranged
    };
    uint32 idx = 2;  // no charge
    switch (GetCharge(bot, botAI))
    {
        case CHARGE_NEGATIVE:
            idx = 0;
            break;
        case CHARGE_POSITIVE:
            idx = 1;
            break;
        default:
            break;
    }
    idx = idx * 2 + (PlayerbotAI::IsRanged(bot) ? 1 : 0);
    float const x = position[idx].first;
    float const y = position[idx].second;
    if (bot->GetExactDist2d(x, y) < POS_REACHED)
        return false;

    float z = helper.FloorZ(x, y, bot->GetPositionZ());
    if (z <= INVALID_HEIGHT)
        z = bot->GetPositionZ();

    return MoveTo(NAXX_MAP_ID, x, y, z, false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
}

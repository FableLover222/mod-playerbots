/*
 * Naxxramas pull gate (our change). Heigan's entrance door closes on engage and stays closed; bots that are still
 * outside then never take part (no dance). With Playerbots.Naxx.PullGate.Enable=1:
 *  - before the pull, bots gather at a staging point just inside the room and stay out of Heigan's aggro range until
 *    every living group member is inside the room (or Playerbots.Naxx.PullGate.TimeoutSec has passed);
 *  - if the fight starts anyway, bots stuck outside are moved inside after a short delay
 *    (Playerbots.Naxx.PullGate.RescueOutside=1; bots only, never real players).
 * Revert path: set Playerbots.Naxx.PullGate.Enable = 0 (default).
 */
#ifndef PLAYERBOTS_NAXXPULLGATE_H
#define PLAYERBOTS_NAXXPULLGATE_H

#include "Action.h"
#include "MovementActions.h"
#include "Trigger.h"

namespace NaxxPullGate
{
    struct Settings
    {
        bool enabled = false;
        bool rescueOutside = true;
        uint32 timeoutMs = 120000;
        float holdRadius = 42.0f;
    };
    Settings const& Conf();

    // Heigan room: boundary rectangle of the core script, the entrance gate (GO 181202) sits at x = 2822.9.
    constexpr float RoomMinX = 2723.0f, RoomMaxX = 2819.0f, RoomMinY = -3736.0f, RoomMaxY = -3641.0f;
    constexpr float StageX = 2814.0f, StageY = -3686.5f, StageZ = 273.6f;
    bool IsInsideRoom(Position const& p);
}

// Before the pull: gate closed -> hold / gather at the staging point.
class NaxxPullGateHoldTrigger : public Trigger
{
public:
    explicit NaxxPullGateHoldTrigger(PlayerbotAI* botAI) : Trigger(botAI, "naxx pull gate hold", 2) {}
    bool IsActive() override;
};

class NaxxPullGateHoldAction : public MovementAction
{
public:
    explicit NaxxPullGateHoldAction(PlayerbotAI* botAI) : MovementAction(botAI, "naxx pull gate hold") {}
    bool Execute(Event event) override;
};

// After the pull: bot is locked out by the closed door.
class NaxxLockedOutTrigger : public Trigger
{
public:
    explicit NaxxLockedOutTrigger(PlayerbotAI* botAI) : Trigger(botAI, "naxx locked out", 2) {}
    bool IsActive() override;
};

class NaxxLockedOutAction : public Action
{
public:
    explicit NaxxLockedOutAction(PlayerbotAI* botAI) : Action(botAI, "naxx locked out") {}
    bool Execute(Event event) override;
};

#endif

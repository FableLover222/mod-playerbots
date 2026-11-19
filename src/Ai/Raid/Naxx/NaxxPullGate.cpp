/*
 * Naxxramas pull gate, see NaxxPullGate.h. Heigan is the first (and only) boss handled; the structure is
 * table-ready for other bosses with a closing entrance door (Anub'Rekhan, Faerlina web, Maexxna, Noth, Loatheb,
 * Gothik, Thaddius, Four Horsemen, Kel'Thuzad) by adding a room rectangle + staging point per boss entry.
 */

#include "NaxxPullGate.h"

#include <mutex>
#include <unordered_map>

#include "Group.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"

namespace NaxxPullGate
{
    static constexpr uint32 NPC_HEIGAN = 15936;
    static constexpr float SearchRadius = 160.0f;
    static constexpr uint32 RescueDelayMs = 8000;

    Settings const& Conf()
    {
        static Settings const s = []
        {
            Settings c;
            c.enabled = sConfigMgr->GetOption<bool>("Playerbots.Naxx.PullGate.Enable", false, false);
            c.rescueOutside = sConfigMgr->GetOption<bool>("Playerbots.Naxx.PullGate.RescueOutside", true, false);
            c.timeoutMs = sConfigMgr->GetOption<uint32>("Playerbots.Naxx.PullGate.TimeoutSec", 120, false) * 1000;
            c.holdRadius = sConfigMgr->GetOption<float>("Playerbots.Naxx.PullGate.HoldRadius", 42.0f, false);
            return c;
        }();
        return s;
    }

    bool IsInsideRoom(Position const& p)
    {
        return p.GetPositionX() >= RoomMinX && p.GetPositionX() <= RoomMaxX && p.GetPositionY() >= RoomMinY &&
               p.GetPositionY() <= RoomMaxY;
    }

    struct GateState
    {
        uint32 firstMs = 0;
        bool released = false;
    };
    static std::mutex lockMutex;
    static std::unordered_map<ObjectGuid, GateState> gates;         // by group guid
    static std::unordered_map<ObjectGuid, uint32> lockedSince;      // by bot guid

    static Creature* FindHeigan(Player* bot)
    {
        return bot->FindNearestCreature(NPC_HEIGAN, SearchRadius, true);
    }

    static bool EveryoneInside(Group* group, Player* bot)
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* m = ref->GetSource();
            if (!m || !m->IsAlive() || m->GetMapId() != bot->GetMapId())
                continue;  // dead / elsewhere members cannot be waited for
            if (!IsInsideRoom(m->GetPosition()))
                return false;
        }
        return true;
    }

    static void StagePoint(Player* bot, float& x, float& y)
    {
        uint32 n = uint32(bot->GetGUID().GetCounter());
        x = StageX + float(n % 5) - 2.0f;           // 2812..2816, never closer than ~27 yd to Heigan
        y = StageY + float((n / 5) % 5) * 2.0f - 4.0f;
    }
}

using namespace NaxxPullGate;

bool NaxxPullGateHoldTrigger::IsActive()
{
    Settings const& c = Conf();
    if (!c.enabled || bot->GetMapId() != 533 || !bot->IsAlive() || bot->IsInCombat())
        return false;
    Group* group = bot->GetGroup();
    if (!group || !group->isRaidGroup())
        return false;

    Creature* heigan = FindHeigan(bot);
    std::scoped_lock lock(lockMutex);
    if (!heigan || heigan->IsInCombat() || heigan->IsInEvadeMode())
    {
        gates.erase(group->GetGUID());
        return false;
    }

    GateState& st = gates[group->GetGUID()];
    if (st.released)
        return false;
    uint32 now = getMSTime();
    if (st.firstMs == 0)
        st.firstMs = now;
    if (EveryoneInside(group, bot) || now - st.firstMs >= c.timeoutMs)
    {
        st.released = true;
        return false;
    }
    return true;
}

bool NaxxPullGateHoldAction::Execute(Event /*event*/)
{
    float x, y;
    StagePoint(bot, x, y);
    if (bot->GetDistance2d(x, y) > 3.0f)
        MoveTo(bot->GetMapId(), x, y, StageZ, false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
    return true;  // holding: lower-priority follow/pull actions must not run
}

bool NaxxLockedOutTrigger::IsActive()
{
    Settings const& c = Conf();
    if (!c.enabled || !c.rescueOutside || bot->GetMapId() != 533 || !bot->IsAlive())
        return false;

    Creature* heigan = FindHeigan(bot);
    uint32 now = getMSTime();
    std::scoped_lock lock(lockMutex);
    if (!heigan || !heigan->IsInCombat() || IsInsideRoom(bot->GetPosition()) ||
        std::fabs(bot->GetPositionZ() - StageZ) > 20.0f)
    {
        lockedSince.erase(bot->GetGUID());
        return false;
    }
    uint32& since = lockedSince[bot->GetGUID()];
    if (since == 0)
        since = now;
    return now - since >= RescueDelayMs;
}

bool NaxxLockedOutAction::Execute(Event /*event*/)
{
    float x, y;
    StagePoint(bot, x, y);
    bot->StopMoving();
    bot->NearTeleportTo(x, y, StageZ, bot->GetOrientation());
    return true;
}

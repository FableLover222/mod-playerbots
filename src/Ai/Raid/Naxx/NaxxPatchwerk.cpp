/*
 * Naxxramas Patchwerk soaker selection, see NaxxPatchwerk.h.
 */

#include "NaxxPatchwerk.h"

#include <algorithm>
#include <utility>

#include "Group.h"
#include "Map.h"
#include "Playerbots.h"

namespace NaxxPatchwerk
{
    Settings const& Conf()
    {
        static Settings const s = []
        {
            Settings c;
            c.enabled = sConfigMgr->GetOption<bool>("Playerbots.Naxx.Patchwerk.Enable", true, false);
            c.dpsHoldMs = sConfigMgr->GetOption<uint32>("Playerbots.Naxx.Patchwerk.DpsHoldSec", 10, false) * 1000;
            return c;
        }();
        return s;
    }

    bool IsSoaker(Player* bot, Unit* boss)
    {
        Group* group = bot->GetGroup();
        if (!group || !boss || !group->isRaidGroup())
            return false;

        Unit* victim = boss->GetVictim();
        if (victim == bot)
            return false;

        uint32 const slots = bot->GetMap() && bot->GetMap()->Is25ManRaid() ? 2 : 1;

        using Entry = std::pair<uint32, Player*>;  // max health, member
        Entry tanks[40];
        Entry plates[40];
        uint32 nTanks = 0, nPlates = 0;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* m = ref->GetSource();
            if (!m || m == victim || !m->IsAlive() || !m->IsInWorld() || m->GetMapId() != bot->GetMapId() ||
                nTanks >= 40 || nPlates >= 40)
                continue;
            if (PlayerbotAI::IsTank(m))
                tanks[nTanks++] = {m->GetMaxHealth(), m};
            else if (PlayerbotAI::IsMelee(m) && !PlayerbotAI::IsHeal(m) &&
                     (m->getClass() == CLASS_WARRIOR || m->getClass() == CLASS_PALADIN ||
                      m->getClass() == CLASS_DEATH_KNIGHT))
                plates[nPlates++] = {m->GetMaxHealth(), m};
        }

        auto byHealth = [](Entry const& a, Entry const& b) { return a.first > b.first; };
        std::sort(tanks, tanks + nTanks, byHealth);
        std::sort(plates, plates + nPlates, byHealth);

        uint32 picked = 0;
        for (uint32 i = 0; i < nTanks && picked < slots; ++i, ++picked)
            if (tanks[i].second == bot)
                return true;
        for (uint32 i = 0; i < nPlates && picked < slots; ++i, ++picked)
            if (plates[i].second == bot)
                return true;
        return false;
    }
}

/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PartyMemberToDispel.h"
#include "PlayerbotAI.h"
#include "PvpUtils.h"

class PartyMemberToDispelPredicate : public FindPlayerPredicate, public PlayerbotAIAware
{
public:
    PartyMemberToDispelPredicate(PlayerbotAI* botAI, uint32 dispelType)
        : FindPlayerPredicate(), PlayerbotAIAware(botAI), dispelType(dispelType)
    {
    }

    bool Check(Unit* unit) override { return unit->IsAlive() && botAI->HasAuraToDispel(unit, dispelType); }

private:
    uint32 dispelType;
};

// PvP cleanse ASAP: only members held by a control of this dispel type (ai::pvp::HasUrgentDispel; roots count on melee).
class PartyMemberToDispelControlPredicate : public PartyMemberToDispelPredicate
{
public:
    PartyMemberToDispelControlPredicate(PlayerbotAI* botAI, uint32 dispelType)
        : PartyMemberToDispelPredicate(botAI, dispelType), dispelMask(SpellInfo::GetDispelMask(DispelType(dispelType)))
    {
    }

    bool Check(Unit* unit) override
    {
        Player* player = unit->ToPlayer();
        return ai::pvp::HasUrgentDispel(unit, dispelMask, player && PlayerbotAI::IsMelee(player)) &&
               PartyMemberToDispelPredicate::Check(unit);
    }

private:
    uint32 dispelMask;
};

Unit* PartyMemberToDispel::Calculate()
{
    uint32 dispelType = atoi(qualifier.c_str());

    // PvP: a teammate under a dispellable control (healers first, FindPartyMember order) before any other debuff.
    if (dispelType < DISPEL_MAX && !botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot))
    {
        PartyMemberToDispelControlPredicate controlPredicate(botAI, dispelType);
        if (Unit* controlled = FindPartyMember(controlPredicate))
            return controlled;
    }

    PartyMemberToDispelPredicate predicate(botAI, dispelType);
    return FindPartyMember(predicate);
}

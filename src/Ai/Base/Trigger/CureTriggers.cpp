/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "CureTriggers.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "WorldBuffAction.h"

bool NeedCureTrigger::IsActive()
{
    Unit* target = GetTarget();
    return target && target->IsInWorld() && botAI->HasAuraToDispel(target, dispelType);
}

Value<Unit*>* PartyMemberNeedCureTrigger::GetTargetValue()
{
    return context->GetValue<Unit*>("party member to dispel", dispelType);
}

bool PartyMemberNeedCureTrigger::IsActive()
{
    Unit* target = GetTarget();
    return target && target->IsInWorld();
}

bool PartyMemberControlDispelTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || dispelType >= DISPEL_MAX)
        return false;

    Unit* target = GetTarget();
    if (!target || !target->IsInWorld())
        return false;

    Player* player = target->ToPlayer();
    return ai::pvp::HasUrgentDispel(target, SpellInfo::GetDispelMask(DispelType(dispelType)),
                                    player && PlayerbotAI::IsMelee(player));
}

bool NeedWorldBuffTrigger::IsActive() { return !WorldBuffAction::NeedWorldBuffs(bot).empty(); }

/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PriestActions.h"
#include "Event.h"
#include "Playerbots.h"
#include "PriestTriggers.h"

Unit* CastPowerWordShieldOnPressuredAction::GetTarget() { return FindPvpShieldTarget(botAI); }

Unit* CastDispelMagicOnEnemyAction::GetTarget() { return FindPvpOffensiveDispelTarget(botAI); }

Unit* CastPsychicHorrorOnMeleeAction::GetTarget() { return FindPvpPsychicHorrorTarget(botAI); }

Unit* CastPowerInfusionOnPvpPartnerAction::GetTarget() { return FindPvpPowerInfusionTarget(botAI); }

Unit* CastMassDispelOnImmuneAction::GetTarget() { return FindPvpMassDispelTarget(botAI); }

bool CastMassDispelOnImmuneAction::isUseful() { return GetTarget() != nullptr; }

bool CastMassDispelOnImmuneAction::isPossible()
{
    if (bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || bot->isMoving() || bot->IsNonMeleeSpellCast(false))
        return false;

    uint32 spellId = AI_VALUE2(uint32, "spell id", spell);
    return spellId && !bot->HasSpellCooldown(spellId);
}

bool CastMassDispelOnImmuneAction::Execute(Event /*event*/)
{
    Unit* target = GetTarget();
    uint32 spellId = AI_VALUE2(uint32, "spell id", spell);
    if (!target || !spellId)
        return false;

    return botAI->CastSpell(spellId, target->GetPositionX(), target->GetPositionY(), target->GetPositionZ());
}

Unit* CastFlashHealOnPvpCriticalAction::GetTarget() { return FindPvpShadowEmergencyHealTarget(botAI); }

Unit* CastShadowWordDeathCcBreakAction::GetTarget() { return FindPvpShadowWordDeathBreakTarget(botAI); }

bool CastShadowWordDeathCcBreakAction::isPossible()
{
    // Channeling: CanCastSpell refuses outright; Execute drops the channel first.
    if (!bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        return CastSpellAction::isPossible();

    uint32 const spellId = AI_VALUE2(uint32, "spell id", spell);
    return spellId && GetTarget() && !bot->HasSpellCooldown(spellId) && !bot->HasUnitState(UNIT_STATE_LOST_CONTROL);
}

bool CastShadowWordDeathCcBreakAction::Execute(Event event)
{
    if (bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);

    return CastSpellAction::Execute(event);
}

bool CastRemoveShadowformAction::Execute(Event /*event*/)
{
    botAI->RemoveAura("shadowform");
    return true;
}

bool CastFadeAction::isUseful()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    return bot->GetGroup() && !(target && target->IsPlayer());  // players have no threat
}

bool CastRemoveShadowformAction::isUseful() { return botAI->HasAura("shadowform", AI_VALUE(Unit*, "self target")); }

Unit* CastPowerWordShieldOnAlmostFullHealthBelowAction::GetTarget()
{
    Group* group = bot->GetGroup();
    for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
    {
        Player* player = gref->GetSource();
        if (!player)
            continue;
        if (player->isDead())
        {
            continue;
        }
        if (player->GetHealthPct() > sPlayerbotAIConfig.AlmostFullHealth)
        {
            continue;
        }
        if (player->GetDistance2d(bot) > sPlayerbotAIConfig.SpellDistance)
        {
            continue;
        }
        if (botAI->HasAnyAuraOf(player, "weakened soul", "power word: shield", nullptr))
        {
            continue;
        }
        return player;
    }
    return nullptr;
}

bool CastPowerWordShieldOnAlmostFullHealthBelowAction::isUseful()
{
    Group* group = bot->GetGroup();
    for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
    {
        Player* player = gref->GetSource();
        if (!player)
            continue;
        if (player->isDead())
        {
            continue;
        }
        if (player->GetHealthPct() > sPlayerbotAIConfig.AlmostFullHealth)
        {
            continue;
        }
        if (player->GetDistance2d(bot) > sPlayerbotAIConfig.SpellDistance)
        {
            continue;
        }
        if (botAI->HasAnyAuraOf(player, "weakened soul", "power word: shield", nullptr))
        {
            continue;
        }
        return true;
    }
    return false;
}

Unit* CastPowerWordShieldOnNotFullAction::GetTarget()
{
    Group* group = bot->GetGroup();
    MinValueCalculator calc(100);
    for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
    {
        Player* player = gref->GetSource();
        if (!player)
            continue;
        if (player->isDead() || player->IsFullHealth())
        {
            continue;
        }
        if (player->GetDistance2d(bot) > sPlayerbotAIConfig.SpellDistance)
        {
            continue;
        }
        if (botAI->HasAnyAuraOf(player, "weakened soul", "power word: shield", nullptr))
        {
            continue;
        }
        calc.probe(player->GetHealthPct(), player);
    }
    return (Unit*)calc.param;
}

bool CastPowerWordShieldOnNotFullAction::isUseful()
{
    return GetTarget();
}

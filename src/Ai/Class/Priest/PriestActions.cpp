/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PriestActions.h"
#include "Event.h"
#include "Playerbots.h"
#include "PriestTriggers.h"
#include "ObjectAccessor.h"
#include "PvpMovement.h"
#include "PvpUtils.h"

Unit* CastPowerWordShieldOnPressuredAction::GetTarget() { return FindPvpShieldTarget(botAI); }

Unit* CastDispelMagicOnEnemyAction::GetTarget() { return FindPvpOffensiveDispelTarget(botAI, &memory); }

bool CastDispelMagicOnEnemyAction::Execute(Event event)
{
    uint32 buffSpellId = 0;
    Unit* target = FindPvpOffensiveDispelTarget(botAI, &memory, &buffSpellId);
    if (!CastSpellAction::Execute(event))
        return false;

    memory.Note(target, buffSpellId);
    return true;
}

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

// PvP (bench3, rogue vs shadow priest): the priest toggled Shadowform ~9 times a match for Renew / Flash Heal / Shield
// (207 drops in 128 rounds: 99 "pvp shadow emergency heal", 89 Inner Fire, the rest heals at 40-100% health). In PvP the
// form only drops when the priest or a group member in range is critical (PRIEST_SHADOWFORM_DROP_HEALTH).
bool CastRemoveShadowformAction::isUseful()
{
    if (!botAI->HasAura("shadowform", AI_VALUE(Unit*, "self target")))
        return false;

    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
        return true;

    constexpr float PRIEST_SHADOWFORM_DROP_HEALTH = 35.0f;
    for (Player* member : ai::pvp::GroupMembersInRange(bot, 40.0f, true))
        if (member->GetHealthPct() < PRIEST_SHADOWFORM_DROP_HEALTH)
            return true;

    return false;
}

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

// ---- v52: healer Shadow Word: Pain discipline (PvP, not legacy) ----------------------------------------------------

namespace
{
constexpr float SWP_HOLD_MEMBER_HEALTH = 80.0f;
constexpr float SWP_HOLD_MELEE_RANGE = 8.0f;
constexpr uint32 SWP_RECAST_HOLD_MS = 15 * IN_MILLISECONDS;  // 18 s DoT: a recast this soon means it was dispelled
}  // namespace

bool PvpHealerShadowWordPainGate::Allows(PlayerbotAI* botAI, Unit* target) const
{
    Player* bot = botAI->GetBot();
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || !PlayerbotAI::IsHeal(bot))
        return true;

    for (Player* member : ai::pvp::GroupMembersInRange(bot, sPlayerbotAIConfig.SightDistance, true))
        if (member->GetHealthPct() < SWP_HOLD_MEMBER_HEALTH)
            return false;

    if (ai::pvp::CountPlayerMeleeOn(bot))
        return false;

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    for (ObjectGuid const& guid : enemies)
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (enemy && enemy->IsAlive() && enemy->IsInMap(bot) && PlayerbotAI::IsMelee(enemy, true) &&
            !ai::pvp::IsHardControlled(enemy) && bot->GetDistance(enemy) <= SWP_HOLD_MELEE_RANGE)
            return false;
    }

    return !target || !lastCastMs || target->GetGUID() != lastTarget ||
           getMSTimeDiff(lastCastMs, getMSTime()) >= SWP_RECAST_HOLD_MS;
}

void PvpHealerShadowWordPainGate::Cast(Unit* target)
{
    if (!target)
        return;

    lastTarget = target->GetGUID();
    lastCastMs = getMSTime();
}

bool CastPvpDiscFlashHealAction::isPossible()
{
    if (!botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot) && bot->isMoving() && !bot->HasRootAura() &&
        !bot->HasUnitState(UNIT_STATE_LOST_CONTROL) && !ai::pvp::FindEnemyPlayerOnBot(bot, ai::pvp::CASTER_KITE_RANGE, true))
        bot->StopMoving();

    return HealPartyMemberAction::isPossible();
}

// ---- v54: Disc self heals under melee pressure (PvP, not legacy) ---------------------------------------------------

bool CastPvpDiscSelfHealAction::isUseful()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || bot->GetHealthPct() >= belowPct)
        return false;

    if (spell == "power word: shield" && botAI->HasAura("weakened soul", bot))
        return false;

    return CastHealingSpellAction::isUseful();
}

bool CastRemoveShadowformForBuffAction::isUseful()
{
    if (!botAI->IsLegacyPvp() && PriestEnemyPlayerNear(botAI))
        return false;

    return CastRemoveShadowformAction::isUseful();
}

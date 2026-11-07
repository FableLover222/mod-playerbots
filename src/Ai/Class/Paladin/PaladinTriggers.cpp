/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PaladinTriggers.h"
#include "GenericBuffUtils.h"
#include "PaladinHelper.h"
#include "Playerbots.h"
#include "PvpUtils.h"

namespace
{
constexpr float HAND_OF_SACRIFICE_TARGET_HEALTH = 45.0f;
constexpr float HAND_OF_SACRIFICE_SELF_HEALTH = 60.0f;
constexpr float HAND_RANGE = 30.0f;
constexpr float BEACON_RANGE = 40.0f;
constexpr uint8 DIVINE_SHIELD_STUNNED_HEALTH = 40;
constexpr float AURA_MASTERY_HEAL_PUSH_HEALTH = 40.0f;
constexpr float SACRED_SHIELD_KEEP_HEALTH = 80.0f;
constexpr float SACRED_SHIELD_MOVE_HEALTH = 50.0f;
}  // namespace

Unit* FindHandOfSacrificeTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot->IsInCombat() || bot->GetHealthPct() < HAND_OF_SACRIFICE_SELF_HEALTH)
        return nullptr;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get();
    if (!target || target == bot || !target->IsPlayer() || !target->IsAlive() ||
        target->GetHealthPct() >= HAND_OF_SACRIFICE_TARGET_HEALTH || bot->GetExactDist2d(target) > HAND_RANGE)
        return nullptr;

    if (!ai::pvp::IsInPvpCombat(bot) && !PlayerbotAI::IsTank(target->ToPlayer()))
        return nullptr;

    if (ai::paladin::HasHandFromCaster(target, bot, {ai::paladin::SPELL_HAND_OF_SACRIFICE}) ||
        botAI->HasAura("hand of protection", target) || botAI->HasAura("divine shield", target))
        return nullptr;

    return target;
}

Unit* FindPvpBeaconTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) ||
        ai::paladin::FindGroupMemberWithAuraFromCaster(bot, ai::paladin::SPELL_BEACON_OF_LIGHT, false))
        return nullptr;

    return ai::paladin::FindPvpPartner(bot, BEACON_RANGE);
}

Unit* FindPvpSacredShieldTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot))
        return nullptr;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get();
    if (!target || !target->IsAlive() || bot->GetExactDist2d(target) > BEACON_RANGE)
        return nullptr;

    // One Sacred Shield per paladin: keep it up, and move it only when its holder is healthy and someone is focused.
    Player* holder = ai::paladin::FindGroupMemberWithAuraFromCaster(bot, ai::paladin::SPELL_SACRED_SHIELD, true);
    if (!holder)
        return target;

    if (holder != target && holder->GetHealthPct() > SACRED_SHIELD_KEEP_HEALTH &&
        target->GetHealthPct() < SACRED_SHIELD_MOVE_HEALTH)
        return target;

    return nullptr;
}

bool HandOfSacrificeOnPartyTrigger::IsActive() { return FindHandOfSacrificeTarget(botAI) != nullptr; }

bool DivineShieldStunnedTrigger::IsActive()
{
    return bot->IsInCombat() && bot->HasAuraType(SPELL_AURA_MOD_STUN) &&
           AI_VALUE2(uint8, "health", "self target") < DIVINE_SHIELD_STUNNED_HEALTH &&
           !ai::paladin::HasImmunityLockout(bot);
}

bool DivineProtectionPressureTrigger::IsActive()
{
    if (!bot->IsInCombat() || AI_VALUE2(uint8, "health", "self target") >= sPlayerbotAIConfig.LowHealth)
        return false;

    if (!ai::pvp::IsInPvpCombat(bot) && bot->getAttackers().empty())
        return false;

    if (ai::paladin::HasImmunityLockout(bot) || botAI->HasAura("divine shield", bot) ||
        botAI->HasAura("divine protection", bot))
        return false;

    uint32 divineShieldId = AI_VALUE2(uint32, "spell id", "divine shield");
    return !divineShieldId || bot->HasSpellCooldown(divineShieldId);
}

bool AuraMasteryTrigger::IsActive()
{
    if (!bot->IsInCombat() || !ai::pvp::IsInPvpCombat(bot) || !botAI->HasAura("concentration aura", bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "party member to heal");
    return target && target->IsAlive() && target->GetHealthPct() < AURA_MASTERY_HEAL_PUSH_HEALTH;
}

bool SealTrigger::IsActive()
{
    Unit* target = GetTarget();
    return !botAI->HasAura("seal of justice", target) && !botAI->HasAura("seal of command", target) &&
           !botAI->HasAura("seal of vengeance", target) && !botAI->HasAura("seal of corruption", target) &&
           !botAI->HasAura("seal of righteousness", target) && !botAI->HasAura("seal of light", target) &&
           (!botAI->HasAura("seal of wisdom", target) || AI_VALUE2(uint8, "mana", "self target") > 70);
}

bool CrusaderAuraTrigger::IsActive()
{
    Unit* target = GetTarget();
    return AI_VALUE2(bool, "mounted", "self target") && !botAI->HasAura("crusader aura", target);
}

bool DivineShieldLowHealthTrigger::IsActive()
{
    return botAI->HasAura("divine shield", bot) && AI_VALUE2(uint8, "health", "self target") < 80;
}

Unit* HandOfFreedomOnPartyTrigger::GetTarget()
{
    bool const selfImpaired = botAI->IsMovementImpaired(bot);
    bool const hasSelfHand = selfImpaired && ai::paladin::HasAnyPaladinHandFromCaster(bot, bot);

    if (!bot->GetGroup())
    {
        if (selfImpaired && !hasSelfHand)
            return bot;

        return nullptr;
    }

    if (selfImpaired && !hasSelfHand)
        return bot;

    return Trigger::GetTarget();
}

bool HandOfFreedomOnPartyTrigger::IsActive()
{
    Unit* target = GetTarget();
    if (!target)
        return false;

    if (target != bot &&
        bot->GetExactDist2dSq(target->GetPositionX(), target->GetPositionY()) > 30.0f * 30.0f)
        return false;

    if (!botAI->CanCastSpell("hand of freedom", target))
        return false;

    return !ai::paladin::HasAnyPaladinHandFromCaster(target, bot) && botAI->IsMovementImpaired(target);
}

bool NotSensingUndeadTrigger::IsActive()
{
    return !botAI->HasAura("sense undead", bot);
}

namespace
{
constexpr float AVENGING_WRATH_KEEP_BUBBLE_HEALTH = 50.0f;
constexpr float ART_OF_WAR_HEAL_HEALTH = 50.0f;
constexpr float CLEANSE_RANGE = 30.0f;
constexpr float DIVINE_FAVOR_EMERGENCY_HEALTH = 35.0f;
}  // namespace

bool AvengingWrathTrigger::IsActive()
{
    if (!BoostTrigger::IsActive())
        return false;

    if (!ai::pvp::IsInPvpCombat(bot) || bot->GetHealthPct() >= AVENGING_WRATH_KEEP_BUBBLE_HEALTH ||
        ai::paladin::HasImmunityLockout(bot))
        return true;

    uint32 divineShieldId = AI_VALUE2(uint32, "spell id", "divine shield");
    return !divineShieldId || bot->HasSpellCooldown(divineShieldId);
}

bool ArtOfWarHealTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !botAI->HasAura("the art of war", bot, false, false, -1, true))
        return false;

    Unit* target = AI_VALUE(Unit*, "party member to heal");
    return target && target->IsAlive() && target->GetHealthPct() < ART_OF_WAR_HEAL_HEALTH &&
           bot->GetExactDist2d(target) <= BEACON_RANGE;
}

bool SacredShieldOnSelfTrigger::IsActive()
{
    return ai::pvp::IsInPvpCombat(bot) && bot->IsInCombat() &&
           !ai::paladin::FindGroupMemberWithAuraFromCaster(bot, ai::paladin::SPELL_SACRED_SHIELD, true);
}

bool RepentanceOnHealerPvpTrigger::IsActive()
{
    // Stand down when mod-bot-tactics "bt pvp" runs (arena / war-bands): its team CC chain owns healer CC
    // timing, and an uncoordinated Repentance would overlap or waste DR.
    if (botAI->HasStrategy("bt pvp", BOT_STATE_COMBAT))
        return false;
    return ai::pvp::IsInPvpCombat(bot) && InterruptEnemyHealerTrigger::IsActive();
}

Unit* FindCleanseControlTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group || !ai::pvp::IsInPvpCombat(bot))
        return nullptr;

    uint32 const dispelMask = SpellInfo::GetDispelMask(DISPEL_MAGIC) | SpellInfo::GetDispelMask(DISPEL_POISON);
    Player* best = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !member->IsInMap(bot) ||
            bot->GetExactDist2d(member) > CLEANSE_RANGE || !bot->IsWithinLOSInMap(member))
            continue;

        if (!ai::pvp::HasDispellableControl(member, dispelMask))
            continue;

        // A controlled healer first, then the lowest member.
        if (!best || (PlayerbotAI::IsHeal(member) && !PlayerbotAI::IsHeal(best)) ||
            (PlayerbotAI::IsHeal(member) == PlayerbotAI::IsHeal(best) && member->GetHealthPct() < best->GetHealthPct()))
            best = member;
    }

    return best;
}

bool DivineFavorEmergencyTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->HasAura("divine favor", bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "party member to heal");
    return target && target->IsAlive() && target->GetHealthPct() < DIVINE_FAVOR_EMERGENCY_HEALTH &&
           bot->GetExactDist2d(target) <= BEACON_RANGE;
}

bool SealOfRighteousnessPvpTrigger::IsActive()
{
    return ai::pvp::IsInPvpCombat(bot) && !botAI->HasAura("seal of righteousness", bot) &&
           AI_VALUE2(uint8, "mana", "self target") >= sPlayerbotAIConfig.LowMana &&
           // Hysteresis: back from Seal of Wisdom only once mana is comfortable again.
           (!botAI->HasAura("seal of wisdom", bot) || AI_VALUE2(uint8, "mana", "self target") >= sPlayerbotAIConfig.MediumMana);
}

bool HolyShockPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "party member to heal");
    return target && target->IsAlive() && target->GetHealthPct() < 70.0f && bot->GetExactDist2d(target) <= BEACON_RANGE;
}

/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "WarriorActions.h"
#include "AiFactory.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "WarriorPvpHelper.h"
#include "WarriorTriggers.h"

namespace
{
constexpr uint32 SPELL_RETALIATION = 20230;
constexpr uint32 SPELL_DIVINE_SHIELD = 642;
constexpr uint32 SPELL_ICE_BLOCK = 45438;
// Hand of Protection ranks 1-3 (41450 is an NPC-only "Blessing of Protection", never seen on players in 3.3.5)
constexpr uint32 SPELL_HAND_OF_PROTECTION_RANKS[] = { 1022, 5599, 10278 };
constexpr uint32 SPELL_VIGILANCE = 50720;
constexpr uint32 SPELL_SHATTERING_THROW = 64382;

bool HasShatterableImmunity(Unit* unit)
{
    if (unit->HasAura(SPELL_DIVINE_SHIELD) || unit->HasAura(SPELL_ICE_BLOCK))
        return true;

    for (uint32 spellId : SPELL_HAND_OF_PROTECTION_RANKS)
        if (unit->HasAura(spellId))
            return true;

    return false;
}
}

bool CastBerserkerRageAction::isPossible()
{
    if (botAI->IsInVehicle() && !botAI->IsInVehicle(false, false, true))
        return false;

    uint32 spellId = AI_VALUE2(uint32, "spell id", spell);
    if (!spellId)
        return false;

    if (!bot->HasSpell(spellId))
        return false;

    if (bot->HasSpellCooldown(spellId))
        return false;

    return true;
}

bool CastBerserkerRageAction::isUseful()
{
    // PvP: exactly the controls Berserker Rage breaks (fear, sap, incapacitate such as Gouge or Repentance); a sleep
    // (Wyvern Sting) is not one of them, so the cast would fail every tick.
    if (ai::pvp::IsInPvpCombat(bot) && !botAI->IsLegacyPvp())
        return PvpBerserkerRageBreaksControl(botAI) && !botAI->HasAura("berserker rage", bot) &&
               CastSpellAction::isUseful();

    return (bot->HasAuraType(SPELL_AURA_MOD_FEAR) ||
           bot->HasAuraWithMechanic(1 << MECHANIC_SLEEP) ||
           bot->HasAuraWithMechanic(1 << MECHANIC_SAPPED))
        && !botAI->HasAura("berserker rage", bot)
        && CastSpellAction::isUseful();
}

bool CastSunderArmorAction::isUseful()
{
    // PvP: 15 rage for an armor debuff on a target that is swapped or healed through; the rage belongs to
    // Mortal Strike / Overpower (an arena group has no warrior tank, so the stack used to be built every fight).
    if (ai::pvp::IsInPvpCombat(bot) && !botAI->IsLegacyPvp())
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    if (!PlayerbotAI::IsTank(bot, false))
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == bot || !member->IsAlive() || !member->IsInWorld() ||
                member->GetMapId() != bot->GetMapId())
            {
                continue;
            }

            if (member->getClass() == CLASS_WARRIOR &&
                PlayerbotAI::IsTank(member, false))
                return false;
        }
    }

    Aura* aura = botAI->GetAura("sunder armor", GetTarget(), false, true);
    return !aura || aura->GetStackAmount() < 5 || aura->GetDuration() <= 6000;
}

Unit* CastVigilanceAction::GetTarget()
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Player* vigilanceTarget = nullptr;
    uint32 highestGearScore = 0;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive())
            continue;

        // Same as trigger: early return if the bot's own Vigilance is already applied to a member.
        if (member->HasAura(SPELL_VIGILANCE, bot->GetGUID()))
            return nullptr;

        // A valid target must not have Vigilance from any source, not just the bot...
        if (member->HasAura(SPELL_VIGILANCE))
            continue;

        // And it must be in range and be a dps.
        if (member->GetMapId() != bot->GetMapId() || !PlayerbotAI::IsDps(member) ||
            bot->GetDistance(member) > sPlayerbotAIConfig.SpellDistance)
        {
            continue;
        }

        uint32 gearScore = botAI->GetEquipGearScore(member);
        if (gearScore > highestGearScore)
        {
            highestGearScore = gearScore;
            vigilanceTarget = member;
        }
    }

    return vigilanceTarget;
}

bool CastSlamAction::isUseful()
{
    if (ai::pvp::IsInPvpCombat(bot) && !botAI->IsLegacyPvp() && !botAI->HasAura("slam!", bot))
        return false;

    return CastMeleeSpellAction::isUseful();
}

bool CastRetaliationAction::isUseful()
{
    // PvP: enemy melee players on the bot (PvpRetaliationWanted), not the creature-oriented "attackers" count.
    if (ai::pvp::IsInPvpCombat(bot) && !botAI->IsLegacyPvp())
        return PvpRetaliationWanted(botAI);

    if (!bot->HasSpell(SPELL_RETALIATION) || bot->HasSpellCooldown(SPELL_RETALIATION) ||
        bot->HasAura(SPELL_RETALIATION))
    {
        return false;
    }

    uint8 meleeAttackers = 0;
    GuidVector attackers = AI_VALUE(GuidVector, "attackers");

    for (ObjectGuid const& guid : attackers)
    {
        Unit* attacker = botAI->GetUnit(guid);
        if (!attacker || !attacker->IsAlive() || attacker->GetVictim() != bot)
            continue;

        // Check if the attacker is melee-based using unit_class
        if (attacker->IsCreature())
        {
            Creature* creature = attacker->ToCreature();
            if (creature && (creature->IsClass(CLASS_WARRIOR)
                || creature->IsClass(CLASS_ROGUE)
                || creature->IsClass(CLASS_PALADIN)))
            {
                ++meleeAttackers;
            }
        }
        else if (attacker->IsPlayer())
        {
            Player* playerAttacker = attacker->ToPlayer();
            if (playerAttacker && PlayerbotAI::IsMelee(playerAttacker)) // Reuse existing Player melee check
            {
                ++meleeAttackers;
            }
        }

        // Early exit if we already have enough melee attackers
        if (meleeAttackers >= 2)
            break;
    }

    // Only cast Retaliation if there are at least 2 melee attackers
    return meleeAttackers >= 2;
}

Unit* CastShatteringThrowAction::GetTarget()
{
    if (ai::pvp::IsInPvpCombat(bot) && !botAI->IsLegacyPvp())
        return FindPvpShatteringThrowTarget(botAI);

    GuidVector enemies = AI_VALUE(GuidVector, "possible targets");

    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = botAI->GetUnit(guid);
        if (!enemy || !enemy->IsAlive() || enemy->IsFriendlyTo(bot))
            continue;

        if (bot->IsWithinDistInMap(enemy, 25.0f) &&
            HasShatterableImmunity(enemy))
        {
            return enemy;
        }
    }

    return nullptr;
}

bool CastShatteringThrowAction::Execute(Event /*event*/)
{
    Unit* target = GetTarget();
    if (!target)
        return false;

    return botAI->CastSpell("shattering throw", target);
}

bool CastShatteringThrowAction::isUseful()
{
    if (ai::pvp::IsInPvpCombat(bot) && !botAI->IsLegacyPvp())
        return FindPvpShatteringThrowTarget(botAI) != nullptr;

    if (!bot->HasSpell(SPELL_SHATTERING_THROW) || bot->HasSpellCooldown(SPELL_SHATTERING_THROW))
        return false;

    GuidVector enemies = AI_VALUE(GuidVector, "possible targets");

    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = botAI->GetUnit(guid);
        if (!enemy || !enemy->IsAlive() || enemy->IsFriendlyTo(bot))
            continue;

        if (bot->IsWithinDistInMap(enemy, 25.0f) &&
            HasShatterableImmunity(enemy))
        {
            return true;
        }
    }

    return false;
}

bool CastShatteringThrowAction::isPossible()
{
    Unit* target = GetTarget();
    if (!target)
        return false;

    // Range check: Shattering Throw is 30 yards
    if (!bot->IsWithinDistInMap(target, 30.0f))
        return false;

    // Check line of sight
    if (!bot->IsWithinLOSInMap(target))
        return false;

    // If the minimal checks above pass, simply return true.
    return true;
}

bool CastPvpStanceSpellAction::isUseful()
{
    return ai::pvp::IsInPvpCombat(bot) && CastSpellAction::isUseful();
}

bool CastPvpStanceSpellAction::isPossible()
{
    if (botAI->IsInVehicle() && !botAI->IsInVehicle(false, false, true))
        return false;

    return ai::warrior::CanUseIgnoringStance(botAI, spell, GetTarget(), minRange, maxRange);
}

std::vector<NextAction> CastPvpStanceSpellAction::getPrerequisites()
{
    if (botAI->HasAura(stance, bot))
        return {};

    return { NextAction(stance) };
}

Value<Unit*>* CastPvpPummelOnEnemyHealerAction::GetTargetValue()
{
    return context->GetValue<Unit*>("enemy healer target", spell);
}

Unit* CastIntimidatingShoutPeelAction::GetTarget() { return FindIntimidatingShoutPeelTarget(botAI); }

bool CastIntimidatingShoutPeelAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

// ---- Arms PvP round 5 ----

Unit* CastPvpDisarmBurstAction::GetTarget() { return FindPvpDisarmBurstTarget(botAI); }

Unit* CastPvpIntimidatingShoutSelfAction::GetTarget() { return FindPvpIntimidatingShoutSelfTarget(botAI); }

bool CastPvpIntimidatingShoutSelfAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

bool UsePvpHealingPotionAction::Execute(Event /*event*/)
{
    Item* potion = FindPvpHealingPotion(botAI);
    return potion && UseItemAuto(potion);
}

bool UsePvpHealingPotionAction::isPossible() { return FindPvpHealingPotion(botAI) != nullptr; }

bool UsePvpHealingPotionAction::isUseful() { return bot->IsInCombat(); }

bool CastPvpAntiStealthAoeAction::Execute(Event /*event*/)
{
    uint32 const spellId = FindAntiStealthAoe(botAI);
    if (!spellId || !botAI->CastSpell(spellId, bot))
        return false;

    NoteAntiStealthTry(bot);
    return true;
}

bool CastPvpAntiStealthAoeAction::isUseful() { return FindAntiStealthAoe(botAI) != 0; }

/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RogueTriggers.h"
#include "GenericTriggers.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "ServerFacade.h"

namespace
{
constexpr uint32 SPELL_STEALTH = 1784;
constexpr uint32 SPELL_SPRINT_RANK_1 = 2983;
}

// bool AdrenalineRushTrigger::isPossible()
// {
//     return !botAI->HasAura("stealth", bot);
// }

bool UnstealthTrigger::IsActive()
{
    if (!botAI->HasAura("stealth", bot))
        return false;

    if (!AI_VALUE2(bool, "moving", "self target"))
        return false;

    if (!AI_VALUE(uint8, "attacker count"))
        return true;

    return botAI->GetMaster() &&
           ServerFacade::instance().IsDistanceGreaterThan(AI_VALUE2(float, "distance", "group leader"), 10.0f) &&
           AI_VALUE2(bool, "moving", "group leader");
}

bool StealthTrigger::IsActive()
{
    if (bot->HasAura(SPELL_STEALTH) || bot->IsInCombat() || bot->HasSpellCooldown(SPELL_STEALTH))
        return false;

    float distance = 30.f;

    Unit* target = AI_VALUE(Unit*, "enemy player target");
    if (target && !target->IsInWorld())
    {
        return false;
    }
    if (!target)
        target = AI_VALUE(Unit*, "grind target");

    if (!target)
        target = AI_VALUE(Unit*, "dps target");

    if (!target)
        return false;

    if (target && target->GetVictim())
        distance -= 10;

    if (target->isMoving() && target->GetVictim())
        distance -= 10;

    if (bot->InBattleground())
        distance += 15;

    if (bot->InArena())
        distance += 15;

    return target && ServerFacade::instance().GetDistance2d(bot, target) < distance;
}

bool SapTrigger::IsPossible() { return bot->GetLevel() > 10 && botAI->HasSpell("sap") && !bot->IsInCombat(); }

bool SprintTrigger::IsPossible() { return bot->HasSpell(SPELL_SPRINT_RANK_1); }

bool SprintTrigger::IsActive()
{
    if (bot->HasSpellCooldown(SPELL_SPRINT_RANK_1))
        return false;

    float distance = botAI->GetMaster() ? 45.0f : 35.0f;
    if (botAI->HasAura("stealth", bot))
        distance -= 10;

    bool targeted = false;

    Unit* dps = AI_VALUE(Unit*, "dps target");
    Unit* enemyPlayer = AI_VALUE(Unit*, "enemy player target");

    if (enemyPlayer && !enemyPlayer->IsInWorld())
    {
        return false;
    }
    if (dps)
        targeted = (dps == AI_VALUE(Unit*, "current target"));

    if (enemyPlayer && !targeted)
        targeted = (enemyPlayer == AI_VALUE(Unit*, "current target"));

    if (!targeted)
        return false;

    if ((dps && dps->IsInCombat()) || enemyPlayer)
        distance -= 10;

    return AI_VALUE2(bool, "moving", "self target") &&
           (AI_VALUE2(bool, "moving", "dps target") || AI_VALUE2(bool, "moving", "enemy player target")) && targeted &&
           (ServerFacade::instance().IsDistanceGreaterThan(AI_VALUE2(float, "distance", "dps target"), distance) ||
            ServerFacade::instance().IsDistanceGreaterThan(AI_VALUE2(float, "distance", "enemy player target"), distance));
}

bool ExposeArmorTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    return DebuffTrigger::IsActive() && !botAI->HasAura("sunder armor", target, false, false, -1, true) &&
           AI_VALUE2(uint8, "combo", "current target") <= 3;
}

bool MainHandWeaponNoEnchantTrigger::IsActive()
{
    Item* const itemForSpell = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    if (!itemForSpell || itemForSpell->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT))
        return false;
    return true;
}

bool OffHandWeaponNoEnchantTrigger::IsActive()
{
    Item* const itemForSpell = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    if (!itemForSpell || itemForSpell->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT))
        return false;
    return true;
}

namespace
{
constexpr float PRESSURE_HEALTH = 75.0f;
constexpr float EVASION_HEALTH = 70.0f;
constexpr float CLOAK_DOT_HEALTH = 50.0f;
constexpr uint8 CLOAK_MAGIC_DOTS = 3;
constexpr float SHADOWSTEP_MIN_RANGE = 10.0f;
constexpr float SHADOWSTEP_MAX_RANGE = 25.0f;
constexpr uint8 PREPARATION_SPENT_COOLDOWNS = 2;

// Known by the bot and off cooldown; nullptr otherwise.
SpellInfo const* ReadySpell(PlayerbotAI* botAI, std::string const& name)
{
    Player* bot = botAI->GetBot();
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    if (!spellId || !bot->HasSpell(spellId) || bot->HasSpellCooldown(spellId))
        return nullptr;

    return sSpellMgr->GetSpellInfo(spellId);
}

// CanCastSpell skips the power check (energy for rogues).
bool HasPowerFor(Player* bot, SpellInfo const* info)
{
    return info &&
           int32(bot->GetPower(Powers(info->PowerType))) >= info->CalcPowerCost(bot, info->GetSchoolMask());
}

// A player whose damage comes from weapons (Evasion / Dismantle worth it).
bool IsWeaponDamagePlayer(Unit* unit)
{
    Player* player = unit ? unit->ToPlayer() : nullptr;
    if (!player)
        return false;

    switch (player->getClass())
    {
        case CLASS_WARRIOR:
        case CLASS_ROGUE:
        case CLASS_DEATH_KNIGHT:
        case CLASS_HUNTER:
            return true;
        case CLASS_PALADIN:
        case CLASS_SHAMAN:
            return PlayerbotAI::IsMelee(player, true);
        default:
            return false;
    }
}

bool IsPvpPlayerTarget(Unit* target) { return target && target->IsPlayer() && target->IsAlive(); }
}  // namespace

bool PvpOpenerTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || (!bot->HasAura(SPELL_STEALTH) && !botAI->HasAura("shadow dance", bot)))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!IsPvpPlayerTarget(target) || !bot->IsWithinMeleeRange(target) || target->HasAuraType(SPELL_AURA_MOD_STUN))
        return false;

    return HasPowerFor(bot, ReadySpell(botAI, "cheap shot"));
}

bool PvpCloakOfShadowsTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->HasAura("cloak of shadows", bot) ||
        bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || !ReadySpell(botAI, "cloak of shadows"))
        return false;

    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");
    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = botAI->GetUnit(guid);
        if (!enemy || !enemy->IsAlive())
            continue;

        Spell* spell = ai::pvp::GetHarmfulCastAt(enemy, bot);
        if (spell && (spell->m_spellInfo->GetSchoolMask() & SPELL_SCHOOL_MASK_MAGIC) &&
            ai::pvp::IsLossOfControlSpell(spell->m_spellInfo))
            return true;
    }

    uint8 magicDots = ai::pvp::CountMagicPeriodicDamage(bot);
    if (magicDots >= CLOAK_MAGIC_DOTS || (magicDots && bot->GetHealthPct() < CLOAK_DOT_HEALTH))
        return true;

    // Magic root (Frost Nova, Entangling Roots) while the target is out of reach.
    Unit* target = AI_VALUE(Unit*, "current target");
    return target && !bot->IsWithinMeleeRange(target) &&
           ai::pvp::HasDispellableControl(bot, SpellInfo::GetDispelMask(DISPEL_MAGIC));
}

bool PvpEvasionTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->GetHealthPct() >= EVASION_HEALTH || botAI->HasAura("evasion", bot) ||
        !ReadySpell(botAI, "evasion"))
        return false;

    for (Unit* attacker : bot->getAttackers())
        if (attacker && attacker->IsAlive() && IsWeaponDamagePlayer(attacker))
            return true;

    return false;
}

bool PvpDismantleTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!IsWeaponDamagePlayer(target) || !target->IsAlive() || !bot->IsWithinMeleeRange(target) ||
        target->HasAuraType(SPELL_AURA_MOD_DISARM) || target->HasAuraType(SPELL_AURA_MOD_STUN))
        return false;

    SpellInfo const* dismantle = ReadySpell(botAI, "dismantle");
    if (!HasPowerFor(bot, dismantle) || target->IsImmunedToSpell(dismantle))
        return false;

    Unit* victim = target->GetVictim();
    if (!victim || !victim->IsPlayer())
        return false;

    if (victim != bot && !victim->ToPlayer()->IsInSameGroupWith(bot))
        return false;

    return victim->GetHealthPct() < PRESSURE_HEALTH;
}

bool PvpShadowstepTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_ROOT))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!IsPvpPlayerTarget(target))
        return false;

    float distance = bot->GetDistance(target);
    if (distance < SHADOWSTEP_MIN_RANGE || distance > SHADOWSTEP_MAX_RANGE || !bot->IsWithinLOSInMap(target))
        return false;

    SpellInfo const* shadowstep = ReadySpell(botAI, "shadowstep");
    return HasPowerFor(bot, shadowstep) && !target->IsImmunedToSpell(shadowstep);
}

bool PvpShadowDanceTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasAura(SPELL_STEALTH) || botAI->HasAura("shadow dance", bot) ||
        !ReadySpell(botAI, "shadow dance"))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!IsPvpPlayerTarget(target) || !bot->IsWithinMeleeRange(target) || target->HasAuraType(SPELL_AURA_MOD_STUN))
        return false;

    return HasPowerFor(bot, ReadySpell(botAI, "cheap shot"));
}

bool PvpPreparationTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !bot->IsInCombat() || !ReadySpell(botAI, "preparation"))
        return false;

    uint8 spent = 0;
    for (char const* name : {"evasion", "sprint", "vanish", "shadowstep"})
    {
        uint32 spellId = AI_VALUE2(uint32, "spell id", name);
        if (spellId && bot->HasSpell(spellId) && bot->HasSpellCooldown(spellId))
            ++spent;
    }

    return spent >= PREPARATION_SPENT_COOLDOWNS;
}

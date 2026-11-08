/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DruidTriggers.h"
#include "AiFactory.h"
#include "DynamicObject.h"
#include "Player.h"
#include "Playerbots.h"
#include "PvpPeel.h"
#include "PvpUtils.h"
#include "ServerFacade.h"
#include "TargetValue.h"
#include <algorithm>

bool MarkOfTheWildTrigger::IsActive()
{
    return BuffTrigger::IsActive() && !botAI->HasAura("gift of the wild", GetTarget());
}

bool ThornsOnPartyTrigger::IsActive()
{
    return BuffOnPartyTrigger::IsActive() && !botAI->HasAura("thorns", GetTarget());
}

bool EntanglingRootsKiteTrigger::IsActive()
{
    return DebuffTrigger::IsActive() && AI_VALUE(uint8, "attacker count") < 3 && !GetTarget()->GetPower(POWER_MANA);
}

bool ThornsTrigger::IsActive() { return BuffTrigger::IsActive() && !botAI->HasAura("thorns", GetTarget()); }

bool BearFormTrigger::IsActive() { return !botAI->HasAnyAuraOf(bot, "bear form", "dire bear form", nullptr); }

bool TreeFormTrigger::IsActive()
{
    return !bot->HasAura(SPELL_TREE_OF_LIFE);
}

bool CatFormTrigger::IsActive() { return !botAI->HasAura("cat form", bot); }

bool HealerShouldAttackAndNotBlanketingTrigger::IsActive()
{
    if (bot->GetGroup() && bot->HasSpell(SPELL_TREE_OF_LIFE) && botAI->HasStrategy("blanketing", BOT_STATE_COMBAT))
        return false;

    return HealerShouldAttackTrigger::IsActive();
}

Unit* BlanketHotTrigger::GetTarget() { return botAI->GetUnit(AI_VALUE2(ObjectGuid, "blanket hot target", _spell)); }

bool BlanketHotTrigger::IsActive()
{
    if (!bot->GetGroup() || !botAI->HasStrategy("resto", BOT_STATE_COMBAT))
        return false;

    return GetTarget();
}

bool AquaticFormTrigger::IsActive()
{
    return !bot->IsInCombat() && !botAI->HasAura("aquatic form", bot) &&
           bot->GetLiquidData().Status == LIQUID_MAP_UNDER_WATER;
}

bool ProwlTrigger::IsActive()
{
    if (botAI->HasAura("prowl", bot) || bot->IsInCombat())
        return false;

    if (!botAI->HasSpell("prowl"))
        return false;

    uint32 const prowlId = AI_VALUE2(uint32, "spell id", "prowl");
    if (bot->HasSpellCooldown(prowlId))
        return false;

    float distance = 30.f;

    Unit* target = AI_VALUE(Unit*, "enemy player target");
    if (target && !target->IsInWorld())
        return false;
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

const std::set<uint32> HurricaneChannelCheckTrigger::HURRICANE_SPELL_IDS = {
    16914,  // Hurricane Rank 1
    17401,  // Hurricane Rank 2
    17402,  // Hurricane Rank 3
    27012,  // Hurricane Rank 4
    48467   // Hurricane Rank 5
};

bool HurricaneChannelCheckTrigger::IsActive()
{
    if (Spell* spell = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
    {
        if (!HURRICANE_SPELL_IDS.count(spell->m_spellInfo->Id))
            return false;

        // Find this bot's own Hurricane DynamicObject
        DynamicObject* dynObj = nullptr;
        for (uint32 spellId : HURRICANE_SPELL_IDS)
        {
            dynObj = bot->GetDynObject(spellId);
            if (dynObj)
                break;
        }

        if (!dynObj)
            return false;

        // Count attackers actually inside the Hurricane AoE
        return !HasEnoughAoeTargets(botAI, dynObj->GetPosition(), dynObj->GetRadius(), minEnemies);
    }

    return false;
}

namespace
{
constexpr float LIFEBLOOM_RANGE = 40.0f;
constexpr uint8 LIFEBLOOM_MIN_MANA = 25;
constexpr uint8 LIFEBLOOM_MAX_STACKS = 3;
constexpr int32 LIFEBLOOM_REFRESH_MS = 2000;
constexpr float POWERSHIFT_MAX_TARGET_RANGE = 30.0f;
}  // namespace

bool PvpPowershiftTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        bot->GetShapeshiftForm() != FORM_CAT)
        return false;

    if (!bot->HasAuraType(SPELL_AURA_MOD_ROOT) && !bot->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive() || bot->IsWithinMeleeRange(target) ||
        bot->GetDistance(target) > POWERSHIFT_MAX_TARGET_RANGE)
        return false;

    uint32 catFormId = AI_VALUE2(uint32, "spell id", "cat form");
    SpellInfo const* catForm = catFormId ? sSpellMgr->GetSpellInfo(catFormId) : nullptr;
    if (!catForm || bot->HasSpellCooldown(catFormId))
        return false;

    // Keep enough mana to shift back into Cat Form after a later heal.
    return int32(bot->GetPower(POWER_MANA)) >= 2 * catForm->CalcPowerCost(bot, catForm->GetSchoolMask());
}

Unit* FindPvpLifebloomTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) ||
        botAI->GetAiObjectContext()->GetValue<uint8>("mana", "self target")->Get() < LIFEBLOOM_MIN_MANA)
        return nullptr;

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    Player* target = ai::pvp::FindMostTargetedMember(bot, enemies, LIFEBLOOM_RANGE, true);
    if (!target)
        return nullptr;

    Aura* lifebloom = botAI->GetAura("lifebloom", target, true, true);
    if (lifebloom && lifebloom->GetStackAmount() >= LIFEBLOOM_MAX_STACKS &&
        lifebloom->GetDuration() >= LIFEBLOOM_REFRESH_MS)
        return nullptr;

    return target;
}

bool PvpLifebloomTrigger::IsActive() { return FindPvpLifebloomTarget(botAI) != nullptr; }

// ---- PvP round 2 (Balance / Restoration) ---------------------------------------------------------------------------

namespace
{
constexpr float BARKSKIN_PRESSURE_HEALTH = 70.0f;
constexpr float BARKSKIN_CONTROLLED_HEALTH = 85.0f;
constexpr float ROOTS_MELEE_RANGE = 10.0f;
constexpr float ROOTS_MIN_HEALTH = 35.0f;  // below this mod-bot-tactics "bt peel self" owns the escape CC

bool IsWeaponMeleeEnemy(Unit* unit)
{
    Player* player = unit ? unit->ToPlayer() : nullptr;
    return player && PlayerbotAI::IsMelee(player, true);
}
}  // namespace

bool DruidPvpBarkskinNeeded(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || AiFactory::GetPlayerSpecTab(bot) == DRUID_TAB_FERAL ||
        botAI->HasAura("barkskin", bot))
        return false;

    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "barkskin")->Get();
    if (!spellId || bot->HasSpellCooldown(spellId))
        return false;

    float const health = bot->GetHealthPct();
    bool const controlled = bot->HasAuraType(SPELL_AURA_MOD_STUN) || bot->HasAuraType(SPELL_AURA_MOD_FEAR) ||
                            bot->HasAuraType(SPELL_AURA_MOD_CONFUSE);
    if (controlled && health < BARKSKIN_CONTROLLED_HEALTH)
        return true;

    if (health >= BARKSKIN_PRESSURE_HEALTH)
        return false;

    if (ai::pvp::CountPlayerMeleeOn(bot))
        return true;

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    return ai::pvp::CountEnemiesTargeting(bot, bot, enemies) > 0;
}

Unit* FindDruidPvpRootTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || AiFactory::GetPlayerSpecTab(bot) == DRUID_TAB_FERAL ||
        bot->GetHealthPct() < ROOTS_MIN_HEALTH || !botAI->HasSpell("entangling roots") ||
        botAI->HasAura("nature's grasp", bot))
        return nullptr;

    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "entangling roots")->Get();
    SpellInfo const* roots = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!roots)
        return nullptr;

    for (Unit* attacker : bot->getAttackers())
    {
        if (!attacker || !attacker->IsAlive() || attacker->GetVictim() != bot || !IsWeaponMeleeEnemy(attacker) ||
            bot->GetDistance(attacker) > ROOTS_MELEE_RANGE || !bot->IsWithinLOSInMap(attacker))
            continue;

        if (ai::pvp::IsMovementImpaired(attacker) || attacker->HasAuraType(SPELL_AURA_PERIODIC_DAMAGE) ||
            attacker->IsImmunedToDamage(SPELL_SCHOOL_MASK_NATURE) || !ai::pvp::DrAllowsSpell(attacker, roots))
            continue;

        return attacker;
    }

    return nullptr;
}

// ---- Feral PvP round 2 ----------------------------------------------------------------------------------------------

namespace
{
constexpr float FAERIE_FIRE_FERAL_RANGE = 30.0f;

// Known, off cooldown and affordable (energy / rage in form).
bool IsFeralSpellReady(PlayerbotAI* botAI, std::string const& name)
{
    Player* bot = botAI->GetBot();
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    return spellId && bot->HasSpell(spellId) && !bot->HasSpellCooldown(spellId) &&
           ai::pvp::HasPowerForSpell(bot, sSpellMgr->GetSpellInfo(spellId));
}
}  // namespace

bool PvpPounceTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->GetShapeshiftForm() != FORM_CAT || !botAI->HasAura("prowl", bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsPlayer() || !target->IsAlive() || !bot->IsWithinMeleeRange(target) ||
        target->HasAuraType(SPELL_AURA_MOD_STUN) || !ai::pvp::DrAllows(target, DIMINISHING_OPENING_STUN))
        return false;

    return IsFeralSpellReady(botAI, "pounce");
}

bool PvpBerserkFearTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !bot->HasAuraType(SPELL_AURA_MOD_FEAR))
        return false;

    ShapeshiftForm const form = bot->GetShapeshiftForm();
    if (form != FORM_CAT && form != FORM_BEAR && form != FORM_DIREBEAR)
        return false;

    uint32 berserkId = AI_VALUE2(uint32, "spell id", "berserk");
    return berserkId && bot->HasSpell(berserkId) && !bot->HasSpellCooldown(berserkId);
}

bool PvpFaerieFireStealtherTrigger::IsActive()
{
    // Not from Prowl: the opener comes first.
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->HasAura("prowl", bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    Player* player = target ? target->ToPlayer() : nullptr;
    if (!player || !player->IsAlive() || (player->getClass() != CLASS_ROGUE && player->getClass() != CLASS_DRUID))
        return false;

    if (botAI->HasAura("faerie fire (feral)", target) || botAI->HasAura("faerie fire", target) ||
        bot->GetDistance(target) > FAERIE_FIRE_FERAL_RANGE || !bot->IsWithinLOSInMap(target))
        return false;

    return IsFeralSpellReady(botAI, "faerie fire (feral)");
}
// ---- end Feral PvP round 2 ------------------------------------------------------------------------------------------

// ---- Caster comp fixes (5v5 telemetry: Cyclone never cast; its only node is the RTI-mark "cyclone" trigger) ------

namespace
{
constexpr float PVP_CYCLONE_RANGE = 20.0f;
}  // namespace

Unit* FindPvpCycloneTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || AiFactory::GetPlayerSpecTab(bot) != DRUID_TAB_BALANCE ||
        !botAI->HasSpell("cyclone") || ai::pvp::CountPlayerMeleeOn(bot) > 0)
        return nullptr;

    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "cyclone")->Get();
    if (!spellId || bot->HasSpellCooldown(spellId))
        return nullptr;

    Unit* killTarget = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    std::vector<Player*> const members = ai::pvp::GroupMembersInRange(bot, ai::pvp::CURE_HOLD_RANGE, true);

    auto cycloneable = [botAI, bot, killTarget](Player* enemy)
    {
        return enemy != killTarget && !ai::pvp::IsHardControlled(enemy) && !ai::pvp::IsStealthed(enemy) &&
               !ai::pvp::HasTeamBreakableControl(bot, enemy) && !ai::pvp::IsTeamBurstTarget(bot, enemy) &&
               ai::pvp::CanPeelWith(botAI, enemy, "cyclone");
    };

    // First the off-target melee: an enemy melee player beating on one of our members while we burst someone else.
    Player* target = ai::pvp::FindEnemyPlayerInRange(
        bot, enemies, PVP_CYCLONE_RANGE,
        [&](Player* enemy)
        {
            Unit* victim = enemy->GetVictim();
            if (!victim || !PlayerbotAI::IsMelee(enemy, true) ||
                std::find(members.begin(), members.end(), victim) == members.end())
                return false;

            return cycloneable(enemy);
        });
    if (target)
        return target;

    // Then the enemy healer nobody on our side is aiming at (a 6 s heal break).
    return ai::pvp::FindEnemyPlayerInRange(bot, enemies, PVP_CYCLONE_RANGE,
                                           [&](Player* enemy)
                                           {
                                               if (!PlayerbotAI::IsHeal(enemy, true))
                                                   return false;

                                               for (Player* member : members)
                                                   if (ai::pvp::IsTargeting(member, enemy))
                                                       return false;

                                               return cycloneable(enemy);
                                           });
}
// ---- end caster comp fixes ------------------------------------------------------------------------------------------

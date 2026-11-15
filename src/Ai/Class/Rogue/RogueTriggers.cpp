/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RogueTriggers.h"
#include "GenericTriggers.h"
#include "ImbueAction.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "ServerFacade.h"
#include "SpellAuraEffects.h"

#include <algorithm>
#include <climits>

namespace
{
constexpr uint32 SPELL_STEALTH = 1784;
constexpr uint32 SPELL_SPRINT_RANK_1 = 2983;
constexpr uint32 SPELL_KILLING_SPREE = 51690;
constexpr uint32 SPELL_ADRENALINE_RUSH = 13750;
constexpr uint32 SPELL_BLADE_FLURRY = 13877;
constexpr uint32 SPELL_SHADOW_DANCE = 51713;

// Known in the ACTIVE talent group. "spell id" also returns the other dual-spec group's talent spells (they stay in
// the spell map, Player::HasSpell checks the spec mask): Blade Flurry / Adrenaline Rush were pushed and IMPOSSIBLE
// every tick on an Assassination rogue with a Combat second spec, Mutilate / Hunger for Blood on a Combat one.
bool RogueKnows(PlayerbotAI* botAI, Player* bot, std::string const& spell)
{
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    return spellId && bot->HasSpell(spellId);
}

// Known in the active talent group (any rank) and off cooldown.
bool RogueSpellReady(PlayerbotAI* botAI, Player* bot, std::string const& spell)
{
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    return spellId && bot->HasSpell(spellId) && !bot->HasSpellCooldown(spellId);
}

// PvE rotation target: the current target, a creature that is not a player's pet / guardian, in melee reach, out of
// PvP combat. nullptr otherwise.
Unit* RoguePveMeleeTarget(PlayerbotAI* botAI, Player* bot)
{
    if (ai::pvp::IsInPvpCombat(bot))
        return nullptr;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsAlive() || !target->IsInWorld() || target->GetMapId() != bot->GetMapId())
        return nullptr;

    if (target->GetCharmerOrOwnerPlayerOrPlayerItself() || !bot->IsWithinMeleeRange(target))
        return nullptr;

    return target;
}

// A dungeon / raid boss, a world boss, or an elite with 6x the rogue's health.
bool RogueIsBossFight(Player* bot, Unit* target)
{
    Creature* creature = target->ToCreature();
    if (!creature)
        return false;

    if (creature->IsDungeonBoss() || creature->isWorldBoss())
        return true;

    return creature->isElite() && creature->GetMaxHealth() >= 6 * bot->GetMaxHealth();
}

// The target lives `seconds` more at the group's estimated damage, or is a boss.
bool RogueTargetLasts(PlayerbotAI* botAI, Player* bot, Unit* target, float seconds)
{
    if (RogueIsBossFight(bot, target))
        return true;

    float const dps = botAI->GetAiObjectContext()->GetValue<float>("estimated group dps")->Get();
    return dps <= 0.0f || target->GetHealth() / dps >= seconds;
}

// An enemy within `range` yd of the rogue under a crowd control that damage breaks (Sap, Polymorph, Blind, ...).
// Only called with the cooldown ready, so the scan runs a few times per cooldown.
bool RogueBreakableCcNear(PlayerbotAI* botAI, Player* bot, float range)
{
    GuidVector const targets = botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets")->Get();
    for (ObjectGuid const& guid : targets)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || !bot->IsWithinDistInMap(unit, range))
            continue;

        if (unit->HasBreakableByDamageCrowdControlAura())
            return true;
    }

    return false;
}
}  // namespace

// bool AdrenalineRushTrigger::isPossible()
// {
//     return !botAI->HasAura("stealth", bot);
// }

bool UnstealthTrigger::IsActive()
{
    if (!botAI->HasAura("stealth", bot) || RogueKeepsStealthForPvp(botAI))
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

bool SliceAndDiceTrigger::IsActive()
{
    return BuffTrigger::IsActive() && AI_VALUE2(uint8, "combo", "current target") >= 2;
}

bool ExposeArmorTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    // Never on players: a 1-3 point Expose Armor lasts 6-18 s and ate ~4 finishers/min in arenas.
    if (!target || target->IsPlayer() || ai::pvp::IsInPvpCombat(bot))
        return false;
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
constexpr float CLOAK_NUKE_HEALTH = 60.0f;  // round 4: a magic cast or channel at a rogue under 60% (TuanHA 60%)
constexpr uint32 PREPARATION_VANISH_LEFT_MS = 20000;  // round 4: Preparation only once Vanish is >= 20 s away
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

// Stealth abilities usable: any stealth aura (Stealth, Vanish) or Shadow Dance.
bool IsStealthedOrDancing(PlayerbotAI* botAI, Player* bot)
{
    return ai::pvp::IsStealthed(bot) || botAI->HasAura("shadow dance", bot);
}
}  // namespace

bool PvpOpenerTrigger::IsActive()
{
    // Any stealth aura: Stealth, and Vanish (its own stealth aura, the opener after a defensive Vanish).
    if (!ai::pvp::IsInPvpCombat(bot) || !IsStealthedOrDancing(botAI, bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!IsPvpPlayerTarget(target) || !bot->IsWithinMeleeRange(target) || target->HasAuraType(SPELL_AURA_MOD_STUN))
        return false;

    // Round 4: no Cheap Shot into a quarter-duration (or immune) stun DR; Ambush / Garrote open instead.
    SpellInfo const* cheapShot = ReadySpell(botAI, "cheap shot");
    return HasPowerFor(bot, cheapShot) && ai::pvp::DrAllowsSpell(target, cheapShot);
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
            (ai::pvp::IsLossOfControlSpell(spell->m_spellInfo) || bot->GetHealthPct() < CLOAK_NUKE_HEALTH))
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

    // Round 4: the second Vanish is what Preparation buys; never spend it while Vanish is (nearly) ready.
    uint32 const vanishId = AI_VALUE2(uint32, "spell id", "vanish");
    if (vanishId && bot->HasSpell(vanishId) && bot->GetSpellCooldownDelay(vanishId) < PREPARATION_VANISH_LEFT_MS)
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

// ---- PvP round 2 ----------------------------------------------------------------------------------------------------

namespace
{
constexpr float PREMEDITATION_RANGE = 20.0f;
constexpr float RUPTURE_MIN_TARGET_HEALTH = 70.0f;     // a fresh target: the bleed ticks out; else Eviscerate burst
constexpr float RUPTURE_STEALTHER_MIN_HEALTH = 35.0f;  // rogue / druid: the bleed stops a restealth
constexpr uint8 RUPTURE_MIN_COMBO = 4;
constexpr float VANISH_HEALTH = 30.0f;
constexpr int32 VANISH_CONTROL_LANDING_MS = 500;

// Rogue / druid: classes that restealth (Vanish, Shadowmeld, Prowl) unless a bleed keeps them in combat.
bool IsStealthClass(Unit* unit)
{
    Player* player = unit ? unit->ToPlayer() : nullptr;
    return player && (player->getClass() == CLASS_ROGUE || player->getClass() == CLASS_DRUID);
}
}  // namespace

bool PvpHemorrhageTrigger::IsActive()
{
    // Subtlety builder: only a rogue with the Hemorrhage talent, never from stealth (the openers own that).
    if (!ai::pvp::IsInPvpCombat(bot) || IsStealthedOrDancing(botAI, bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!IsPvpPlayerTarget(target) || !bot->IsWithinMeleeRange(target) ||
        AI_VALUE2(uint8, "combo", "current target") >= 5)
        return false;

    return HasPowerFor(bot, ReadySpell(botAI, "hemorrhage"));
}

bool PvpRuptureTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!IsPvpPlayerTarget(target) || !bot->IsWithinMeleeRange(target) ||
        AI_VALUE2(uint8, "combo", "current target") < RUPTURE_MIN_COMBO ||
        botAI->HasAura("rupture", target, false, true))
        return false;

    float const minHealth = IsStealthClass(target) ? RUPTURE_STEALTHER_MIN_HEALTH : RUPTURE_MIN_TARGET_HEALTH;
    if (target->GetHealthPct() < minHealth)
        return false;

    return HasPowerFor(bot, ReadySpell(botAI, "rupture"));
}

bool PvpPremeditationTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !IsStealthedOrDancing(botAI, bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!IsPvpPlayerTarget(target) || bot->GetDistance(target) > PREMEDITATION_RANGE ||
        AI_VALUE2(uint8, "combo", "current target") > 0)
        return false;

    return ReadySpell(botAI, "premeditation") != nullptr;
}

bool PvpAmbushTrigger::IsActive()
{
    // Shadow Dance on a target our Cheap Shot already holds: Ambush hits (the core checks dagger and position).
    if (!ai::pvp::IsInPvpCombat(bot) || !botAI->HasAura("shadow dance", bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!IsPvpPlayerTarget(target) || !bot->IsWithinMeleeRange(target) || !target->HasAuraType(SPELL_AURA_MOD_STUN))
        return false;

    return HasPowerFor(bot, ReadySpell(botAI, "ambush"));
}

bool PvpVanishTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || ai::pvp::IsStealthed(bot) ||
        !ReadySpell(botAI, "vanish"))
        return false;

    // A control spell about to land with Cloak of Shadows spent: Vanish drops every target on the rogue.
    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");
    if (!ReadySpell(botAI, "cloak of shadows") &&
        ai::pvp::IsControlCastLanding(bot, bot, enemies, VANISH_CONTROL_LANDING_MS))
        return true;

    // Low and beaten on by players: drop combat, shed roots and snares, reset with an opener.
    if (bot->GetHealthPct() >= VANISH_HEALTH)
        return false;

    for (Unit* attacker : bot->getAttackers())
        if (attacker && attacker->IsAlive() && attacker->IsPlayer())
            return true;

    return false;
}

// ---- PvP round 3 -------------------------------------------------------------------------------------------------

namespace
{
constexpr float STEALTH_KEEP_ENEMY_RANGE = 40.0f;
}

bool RogueKeepsStealthForPvp(PlayerbotAI* botAI)
{
    if (botAI->IsLegacyPvp())
        return false;

    Player* bot = botAI->GetBot();
    if (bot->InArena())
        return true;

    if (!bot->InBattleground() && !ai::pvp::IsInPvpCombat(bot))
        return false;

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    return ai::pvp::CountEnemyPlayersNear(bot, enemies, STEALTH_KEEP_ENEMY_RANGE, false) > 0;
}

// ---- PvP round 4 -------------------------------------------------------------------------------------------------

namespace
{
constexpr uint8 KIDNEY_COMBO = 5;
constexpr int32 KIDNEY_CHAIN_STUN_LEFT_MS = 500;      // chain onto a stun about to end (TuanHA "stun left" 500 ms)
constexpr int32 KIDNEY_OTHER_CONTROL_LEFT_MS = 1000;  // never over a fear / incapacitate with more than 1 s left
constexpr float GOUGE_PEEL_HEALTH = 40.0f;

// Longest time left (ms) of the `type` auras on `unit`; 0 without one, INT32_MAX for a permanent one.
int32 LongestAuraLeftMs(Unit* unit, AuraType type)
{
    int32 longest = 0;
    for (AuraEffect const* effect : unit->GetAuraEffectsByType(type))
    {
        int32 const left = effect->GetBase()->GetDuration();
        if (left < 0)
            return INT32_MAX;

        longest = std::max(longest, left);
    }

    return longest;
}

bool IsLivingHostilePlayer(Player* bot, Unit* unit)
{
    return unit && unit->IsPlayer() && unit->IsAlive() && unit->IsInWorld() && unit->IsInMap(bot) &&
           unit->IsHostileTo(bot);
}

// `caster` is casting (cast bar) or channeling right now.
bool IsCastingNow(Unit* caster)
{
    if (Spell* channel = caster->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        if (channel->getState() == SPELL_STATE_CASTING)
            return true;

    Spell* spell = caster->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    return spell && spell->getState() == SPELL_STATE_PREPARING;
}
}  // namespace

bool PvpKidneyShotTrigger::IsActive()
{
    // mod-bot-tactics' "bt pvp" times the kill-target stuns with the team (BtCcChain): leave Kidney Shot to it.
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        botAI->HasStrategy("bt pvp", BOT_STATE_COMBAT))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!IsPvpPlayerTarget(target) || !bot->IsWithinMeleeRange(target) ||
        AI_VALUE2(uint8, "combo", "current target") < KIDNEY_COMBO)
        return false;

    SpellInfo const* kidney = ReadySpell(botAI, "kidney shot");
    if (!HasPowerFor(bot, kidney) || target->IsImmunedToSpell(kidney) || !ai::pvp::DrAllowsSpell(target, kidney))
        return false;

    // Chain, never overlap: a running stun must be about to end, other control must not hold the target for long.
    if (LongestAuraLeftMs(target, SPELL_AURA_MOD_STUN) > KIDNEY_CHAIN_STUN_LEFT_MS ||
        LongestAuraLeftMs(target, SPELL_AURA_MOD_FEAR) > KIDNEY_OTHER_CONTROL_LEFT_MS ||
        LongestAuraLeftMs(target, SPELL_AURA_MOD_CONFUSE) > KIDNEY_OTHER_CONTROL_LEFT_MS)
        return false;

    // Evasion dodges it from the front.
    return !(botAI->HasAura("evasion", target) && target->HasInArc(float(M_PI), bot));
}

Unit* FindRogueGougeTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        IsStealthedOrDancing(botAI, bot))
        return nullptr;

    SpellInfo const* gouge = ReadySpell(botAI, "gouge");
    if (!HasPowerFor(bot, gouge))
        return nullptr;

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* current = context->GetValue<Unit*>("current target")->Get();
    bool const kickReady = ReadySpell(botAI, "kick") != nullptr;
    bool const facingRequired = gouge->HasAttribute(SPELL_ATTR0_CU_REQ_TARGET_FACING_CASTER);

    GuidVector const enemies = context->GetValue<GuidVector>("nearest enemy players")->Get();
    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = botAI->GetUnit(guid);
        if (!IsLivingHostilePlayer(bot, enemy) || !bot->IsWithinMeleeRange(enemy) ||
            (facingRequired && !enemy->HasInArc(float(M_PI), bot)) || ai::pvp::IsHardControlled(enemy) ||
            enemy->IsImmunedToSpell(gouge) || !ai::pvp::DrAllowsSpell(enemy, gouge) || !bot->IsWithinLOSInMap(enemy))
            continue;

        // Interrupt with Kick on cooldown (the Kick -> Kidney Shot node outranks this one when Kidney can land).
        if (!kickReady && IsCastingNow(enemy) && ai::pvp::InterruptTimingAllows(enemy))
            return enemy;

        // Peel: a player beating on a hurt group member, not the rogue's own target and without a DoT that breaks it.
        if (enemy == current || enemy->HasAuraType(SPELL_AURA_PERIODIC_DAMAGE))
            continue;

        Unit* victim = enemy->GetVictim();
        Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
        if (victimPlayer && victimPlayer->IsAlive() && (victimPlayer == bot || victimPlayer->IsInSameGroupWith(bot)) &&
            victimPlayer->GetHealthPct() < GOUGE_PEEL_HEALTH)
            return enemy;
    }

    return nullptr;
}
// ---- end PvP round 4 ---------------------------------------------------------------------------------------------

bool HungerForBloodTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->HasAuraState(AURA_STATE_BLEEDING) || !RogueKnows(botAI, bot, "hunger for blood"))
        return false;

    return BuffTrigger::IsActive();
}

bool AdrenalineRushTrigger::IsActive()
{
    return RogueSpellReady(botAI, bot, "adrenaline rush") && BoostTrigger::IsActive();
}

bool BladeFlurryTrigger::IsActive() { return RogueSpellReady(botAI, bot, "blade flurry") && BoostTrigger::IsActive(); }

// ---- PvE rotation ----------------------------------------------------------------------------------------------

bool RoguePveKillingSpreeTrigger::IsActive()
{
    Unit* target = RoguePveMeleeTarget(botAI, bot);
    if (!target || !RogueSpellReady(botAI, bot, "killing spree"))
        return false;

    if (bot->HasAura(SPELL_ADRENALINE_RUSH) || bot->GetPower(POWER_ENERGY) > 60)
        return false;

    return RogueTargetLasts(botAI, bot, target, 8.0f) && !RogueBreakableCcNear(botAI, bot, 12.0f);
}

bool RoguePveAdrenalineRushTrigger::IsActive()
{
    Unit* target = RoguePveMeleeTarget(botAI, bot);
    if (!target || bot->HasAura(SPELL_ADRENALINE_RUSH) || bot->HasAura(SPELL_KILLING_SPREE))
        return false;

    if (bot->GetPower(POWER_ENERGY) > 50 || !RogueIsBossFight(bot, target))
        return false;

    return RogueSpellReady(botAI, bot, "adrenaline rush");
}

bool RoguePveBladeFlurryTrigger::IsActive()
{
    Unit* target = RoguePveMeleeTarget(botAI, bot);
    if (!target || bot->HasAura(SPELL_BLADE_FLURRY) || !RogueSpellReady(botAI, bot, "blade flurry"))
        return false;

    if (!RogueIsBossFight(bot, target) && AI_VALUE(uint8, "aoe count") < 2)
        return false;

    return !RogueBreakableCcNear(botAI, bot, 10.0f);
}

bool RoguePveRuptureTrigger::IsActive()
{
    Unit* target = RoguePveMeleeTarget(botAI, bot);
    if (!target || AI_VALUE2(uint8, "combo", "current target") < 4 || !RogueKnows(botAI, bot, "rupture"))
        return false;

    // Slice and Dice first (its own trigger, from 2 combo points).
    if (!botAI->HasAura("slice and dice", bot) && RogueKnows(botAI, bot, "slice and dice"))
        return false;

    Aura* rupture = botAI->GetAura("rupture", target, true);
    if (rupture && rupture->GetDuration() > 2 * IN_MILLISECONDS)
        return false;

    if (!RogueTargetLasts(botAI, bot, target, 12.0f))
        return false;

    // The Rupture action's own gates (its 6 s lifetime estimate, the debuff refresh window): the trigger fired while
    // the action was USELESS (boss bypass above / Rupture still ticking), so Hunger for Blood never got its bleed.
    Action* action = botAI->GetAiObjectContext()->GetAction("rupture");
    return action && action->isUseful() && action->isPossible();
}

bool RoguePveShadowDanceTrigger::IsActive()
{
    Unit* target = RoguePveMeleeTarget(botAI, bot);
    if (!target || bot->HasAura(SPELL_SHADOW_DANCE) || bot->HasAura(SPELL_STEALTH))
        return false;

    if (bot->GetPower(POWER_ENERGY) < 60 || !RogueSpellReady(botAI, bot, "shadow dance"))
        return false;

    return RogueTargetLasts(botAI, bot, target, 8.0f);
}

bool RoguePveShadowDanceAmbushTrigger::IsActive()
{
    return bot->HasAura(SPELL_SHADOW_DANCE) && bot->GetPower(POWER_ENERGY) >= 60 && RoguePveMeleeTarget(botAI, bot);
}

bool RoguePveHemorrhageTrigger::IsActive()
{
    Unit* target = RoguePveMeleeTarget(botAI, bot);
    if (!target || !RogueKnows(botAI, bot, "hemorrhage") || botAI->HasAura("hemorrhage", target))
        return false;

    return RogueTargetLasts(botAI, bot, target, 8.0f);
}
// ---- end PvE rotation --------------------------------------------------------------------------------------------

bool PvpMainHandPoisonTrigger::IsActive()
{
    constexpr float PVP_POISON_CLEAR = 15.0f;  // nobody this close while the poison goes on
    if (bot->IsInCombat() || bot->IsNonMeleeSpellCast(false, false, true) || bot->IsMounted() || bot->GetVehicle())
        return false;

    Item* const weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    uint32 const enchant = PoisonItemEnchant(PvpMainHandPoison(botAI));
    if (!weapon || !enchant || weapon->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT) == enchant)
        return false;

    for (ObjectGuid const& guid : AI_VALUE(GuidVector, "nearest enemy players"))
        if (Player* enemy = ObjectAccessor::GetPlayer(*bot, guid))
            if (enemy->IsAlive() && enemy->IsInMap(bot) && bot->GetDistance(enemy) < PVP_POISON_CLEAR)
                return false;

    return true;
}
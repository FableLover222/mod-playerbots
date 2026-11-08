/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "WarriorTriggers.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "WarriorPvpHelper.h"
#include "GenericBuffUtils.h"

#include <algorithm>
#include <cstdint>

namespace
{
constexpr uint32 SPELL_VIGILANCE = 50720;
constexpr uint32 SPELL_SHATTERING_THROW = 64382;
constexpr uint32 SPELL_DIVINE_SHIELD = 642;
constexpr uint32 SPELL_ICE_BLOCK = 45438;
// Hand of Protection ranks 1-3 (41450 is an NPC-only "Blessing of Protection", never seen on players in 3.3.5)
constexpr uint32 SPELL_HAND_OF_PROTECTION_RANKS[] = { 1022, 5599, 10278 };
constexpr uint32 SPELL_COMMANDING_PRESENCE_RANKS[] = { 12318, 12857, 12858, 12860, 12861 };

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

bool BloodrageBuffTrigger::IsActive()
{
    return AI_VALUE2(uint8, "health", "self target") >= sPlayerbotAIConfig.MediumHealth &&
           AI_VALUE2(uint8, "rage", "self target") < 20;
}

bool VigilanceTrigger::IsActive()
{
    if (!bot->HasSpell(SPELL_VIGILANCE))
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive())
            continue;

        // The action casts Vigilance on dps, but the trigger fails if any party member has
        // Vigilance from the bot (so the player can have a bot cast Vigilance on any group member).
        if (member->HasAura(SPELL_VIGILANCE, bot->GetGUID()))
            return false;
    }

    return true;
}

bool ShatteringThrowTrigger::IsActive()
{
    // PvP: also stance, rage, 30 yd range and line of sight, so a cast that cannot start never holds the slot.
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

bool BattleShoutTrigger::IsActive()
{
    if (!BuffTrigger::IsActive())
        return false;

    uint32 battleShoutSpellId = AI_VALUE2(uint32, "spell id", "battle shout");
    if (!battleShoutSpellId)
        return false;

    SpellInfo const* bsInfo = sSpellMgr->GetSpellInfo(battleShoutSpellId);
    if (!bsInfo)
        return false;

    int32 bsApValue = 0;
    for (uint8 eff = 0; eff < MAX_SPELL_EFFECTS; ++eff)
    {
        if (bsInfo->Effects[eff].ApplyAuraName == SPELL_AURA_MOD_ATTACK_POWER)
        {
            bsApValue = bsInfo->Effects[eff].BasePoints + 1;
            break;
        }
    }
    if (!bsApValue)
        return false;

    static const float commandingPresenceBonus[]   = {
        0.05f, 0.10f, 0.15f, 0.20f, 0.25f };

    float cpBonus = 0.0f;
    for (int rank = 4; rank >= 0; --rank)
    {
        if (bot->HasAura(SPELL_COMMANDING_PRESENCE_RANKS[rank]))
        {
            cpBonus = commandingPresenceBonus[rank];
            break;
        }
    }
    int32 effectiveBsAp = int32(bsApValue * (1.0f + cpBonus));

    static char const* blessingNames[] = {
        "blessing of might", "greater blessing of might", nullptr
    };
    for (int i = 0; blessingNames[i] != nullptr; ++i)
    {
        Aura* bom = botAI->GetAura(blessingNames[i], bot);
        if (!bom)
            continue;

        SpellInfo const* bomInfo = bom->GetSpellInfo();
        if (!bomInfo)
            continue;

        for (uint8 eff = 0; eff < MAX_SPELL_EFFECTS; ++eff)
        {
            if (bomInfo->Effects[eff].ApplyAuraName == SPELL_AURA_MOD_ATTACK_POWER)
            {
                int32 bomApValue = bomInfo->Effects[eff].BasePoints + 1;
                if (bomApValue >= effectiveBsAp)
                    return false;
                break;
            }
        }
    }

    return true;
}

namespace
{
constexpr float INTERCEPT_MIN_RANGE = 8.0f;
constexpr float INTERCEPT_MAX_RANGE = 25.0f;
constexpr float DISARM_PRESSURE_HEALTH = 75.0f;
// Swap to Berserker Stance + Pummel takes two AI ticks; a heal closer to landing than this is not worth the swap.
constexpr int32 PUMMEL_SWAP_MIN_CAST_LEFT_MS = 400;

// Arms PvP stance discipline: Pummel needs Berserker Stance and every swap dumps rage (twice, counting the swap back
// to Battle Stance). Telemetry showed ~13 Berserker swaps per arena match, one per Pummel on anything casting. The
// swap is only worth it to stop a healer-spec player's heal; once in Berserker Stance any interruptible cast is fine.
bool PummelWorthStanceSwap(PlayerbotAI* botAI, Unit* target)
{
    if (botAI->HasAura("berserker stance", botAI->GetBot()))
        return true;

    Player* player = target ? target->ToPlayer() : nullptr;
    if (!player || !PlayerbotAI::IsHeal(player, true))
        return false;

    if (Spell* spell = player->GetCurrentSpell(CURRENT_GENERIC_SPELL))
        if (spell->m_spellInfo->IsPositive() && spell->GetCastTimeRemaining() >= PUMMEL_SWAP_MIN_CAST_LEFT_MS)
            return true;

    Spell* channel = player->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    return channel && channel->m_spellInfo->IsPositive();
}
}

bool SuddenDeathTrigger::IsActive()
{
    if (!HasAuraTrigger::IsActive())
        return false;

    if (botAI->IsLegacyPvp())
        return true;

    if (!ai::pvp::IsInPvpCombat(bot))
        return true;

    // PvP: Mortal Strike (healing debuff, higher damage) first when it is castable; the proc lasts long enough.
    uint32 msId = AI_VALUE2(uint32, "spell id", "mortal strike");
    if (!msId || !bot->HasSpell(msId) || bot->HasSpellCooldown(msId))
        return true;

    SpellInfo const* msInfo = sSpellMgr->GetSpellInfo(msId);
    return !msInfo || !ai::pvp::HasPowerForSpell(bot, msInfo);
}

bool PvpPummelTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    return target && botAI->IsInterruptableSpellCasting(target, "pummel") &&
           ai::warrior::CanUseIgnoringStance(botAI, "pummel", target) && PummelWorthStanceSwap(botAI, target);
}

bool PvpPummelOnEnemyHealerTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* healer = AI_VALUE2(Unit*, "enemy healer target", "pummel");
    return healer && ai::warrior::CanUseIgnoringStance(botAI, "pummel", healer) &&
           PummelWorthStanceSwap(botAI, healer);
}

bool PvpInterceptTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsPlayer() ||
        !ai::warrior::CanUseIgnoringStance(botAI, "intercept", target, INTERCEPT_MIN_RANGE, INTERCEPT_MAX_RANGE))
        return false;

    // Arena leash: do not jump onto a target our healer cannot reach.
    if (bot->InArena())
        if (Player* healer = ai::warrior::FindGroupHealer(bot))
            if (healer->GetDistance(target) > ai::warrior::PVP_HEALER_LEASH)
                return false;

    return true;
}

namespace
{
// Hamstring is renewed when the target's longest snare or root ends within this window.
constexpr int32 HAMSTRING_REFRESH_MS = 2000;

// Milliseconds left on the longest movement slow or root on `unit`: 0 when none, INT32_MAX for one without a timer.
int32 LongestSnareRemainingMs(Unit* unit)
{
    int32 longest = 0;
    for (AuraType type : { SPELL_AURA_MOD_DECREASE_SPEED, SPELL_AURA_MOD_ROOT })
    {
        for (AuraEffect const* effect : unit->GetAuraEffectsByType(type))
        {
            if (type == SPELL_AURA_MOD_DECREASE_SPEED && effect->GetAmount() >= 0)
                continue;

            Aura const* aura = effect->GetBase();
            int32 const remaining = aura->GetDuration() < 0 ? INT32_MAX : aura->GetDuration();
            longest = std::max(longest, remaining);
        }
    }

    return longest;
}
}  // namespace

bool PvpHamstringTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->IsLegacyPvp() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsPlayer() || !target->IsAlive() || !bot->IsWithinMeleeRange(target))
        return false;

    // Only when the target has no snare (any source) or the longest one is about to run out: telemetry showed ~23
    // Hamstrings per match. A stunned target is fine (the snare is in place when the stun breaks).
    if (LongestSnareRemainingMs(target) >= HAMSTRING_REFRESH_MS)
        return false;

    // Battle or Berserker Stance, known, rage (CanCastSpell skips power), and the target not immune to it (Hand of
    // Freedom, Divine Shield, Bladestorm...): a refused Hamstring is a wasted GCD and keeps the trigger firing.
    if (!botAI->HasAura("battle stance", bot) && !botAI->HasAura("berserker stance", bot))
        return false;

    uint32 hamstringId = AI_VALUE2(uint32, "spell id", "hamstring");
    SpellInfo const* info = hamstringId ? sSpellMgr->GetSpellInfo(hamstringId) : nullptr;
    return info && bot->HasSpell(hamstringId) && ai::pvp::HasPowerForSpell(bot, info) &&
           !target->IsImmunedToSpell(info);
}

bool PvpDisarmTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!ai::warrior::IsWeaponMeleePlayer(target) || target->HasAuraType(SPELL_AURA_MOD_DISARM) ||
        target->HasAuraType(SPELL_AURA_MOD_STUN) || !ai::warrior::CanUseIgnoringStance(botAI, "disarm", target))
        return false;

    Unit* victim = target->GetVictim();
    if (!victim || !victim->IsPlayer())
        return false;

    if (victim != bot && !(bot->GetGroup() && victim->ToPlayer()->IsInSameGroupWith(bot)))
        return false;

    return victim->GetHealthPct() < DISARM_PRESSURE_HEALTH;
}

// ---- PvP round 2 ----------------------------------------------------------------------------------------------------

namespace
{
constexpr float INTIMIDATING_SHOUT_RANGE = 8.0f;
constexpr float PEEL_HEALER_HEALTH = 80.0f;
constexpr float PEEL_PARTNER_HEALTH = 60.0f;
constexpr float PIERCING_HOWL_RADIUS = 9.0f;  // 10 yd spell radius, a little margin for movement
constexpr uint8 PIERCING_HOWL_MIN_PLAYERS = 2;
constexpr int32 SPELL_REFLECTION_LANDING_MS = 1000;

// Known, off cooldown and affordable (rage); nullptr otherwise. Stance is not checked.
SpellInfo const* ReadyWarriorSpell(PlayerbotAI* botAI, std::string const& name)
{
    Player* bot = botAI->GetBot();
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    if (!spellId || !bot->HasSpell(spellId) || bot->HasSpellCooldown(spellId))
        return nullptr;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    return ai::pvp::HasPowerForSpell(bot, info) ? info : nullptr;
}
}  // namespace

Unit* FindIntimidatingShoutPeelTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group || !ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return nullptr;

    SpellInfo const* shout = ReadyWarriorSpell(botAI, "intimidating shout");
    if (!shout)
        return nullptr;

    // The kill target is excluded: the bot keeps hitting it and would break the fear at once.
    Unit* killTarget = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !member->IsInMap(bot))
            continue;

        float const threshold = PlayerbotAI::IsHeal(member) ? PEEL_HEALER_HEALTH : PEEL_PARTNER_HEALTH;
        if (member->GetHealthPct() >= threshold)
            continue;

        Unit* enemy = ai::pvp::FindEnemyPlayerMeleeing(bot, member, INTIMIDATING_SHOUT_RANGE, killTarget);
        if (enemy && ai::pvp::DrAllows(enemy, DIMINISHING_FEAR) && !enemy->IsImmunedToSpell(shout) &&
            bot->IsWithinLOSInMap(enemy))
            return enemy;
    }

    return nullptr;
}

bool PvpPiercingHowlTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->IsLegacyPvp() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !ReadyWarriorSpell(botAI, "piercing howl"))
        return false;

    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");
    return ai::pvp::CountEnemyPlayersNear(bot, enemies, PIERCING_HOWL_RADIUS, true) >= PIERCING_HOWL_MIN_PLAYERS;
}

bool PvpSpellReflectionTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->IsLegacyPvp() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        botAI->HasAura("spell reflection", bot))
        return false;

    // Spell Reflection needs a shield and Battle or Defensive Stance (a two-hander Arms warrior never gets here).
    Item* offhand = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    if (!offhand || offhand->GetTemplate()->InventoryType != INVTYPE_SHIELD)
        return false;

    if (!botAI->HasAura("battle stance", bot) && !botAI->HasAura("defensive stance", bot))
        return false;

    if (!ReadyWarriorSpell(botAI, "spell reflection"))
        return false;

    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");
    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = botAI->GetUnit(guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsHostileTo(bot) || !bot->IsWithinDistInMap(enemy, 30.0f))
            continue;

        // A cast (not a channel, which cannot be reflected once running) aimed at the bot itself (Chaos Bolt,
        // Polymorph, Fear, Frostbolt, Hex...), that the core would reflect (Spell::m_canReflect), about to land.
        Spell* spell = enemy->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!spell || spell->m_targets.GetUnitTarget() != bot || spell->GetCastTimeRemaining() <= 0 ||
            spell->GetCastTimeRemaining() > SPELL_REFLECTION_LANDING_MS)
            continue;

        SpellInfo const* info = spell->m_spellInfo;
        if (info->DmgClass == SPELL_DAMAGE_CLASS_MAGIC && !info->IsPositive() &&
            !info->HasAttribute(SPELL_ATTR0_IS_ABILITY) && !info->HasAttribute(SPELL_ATTR1_NO_REFLECTION) &&
            !info->HasAttribute(SPELL_ATTR0_NO_IMMUNITIES) && !info->IsPassive())
            return true;
    }

    return false;
}

// ---- Arms PvP round 4 (Warcraft Tavern guide + bench telemetry) -----------------------------------------------------

namespace
{
constexpr float EXECUTE_RANGE_PCT = 20.0f;
constexpr float RETALIATION_SOLO_HEALTH = 60.0f;
constexpr float SHATTERING_THROW_RANGE = 30.0f;

// Known, off spell and category cooldown, affordable; nullptr otherwise. Stance is not checked.
SpellInfo const* ReadyPvpSpell(PlayerbotAI* botAI, std::string const& name)
{
    Player* bot = botAI->GetBot();
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    if (!spellId || !bot->HasSpell(spellId) || ai::spell::HasSpellOrCategoryCooldown(bot, spellId))
        return nullptr;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    return ai::pvp::HasPowerForSpell(bot, info) ? info : nullptr;
}

bool ArmsPvpActive(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return ai::pvp::IsInPvpCombat(bot) && !botAI->IsLegacyPvp();
}

// Current target: a living player in melee reach.
Unit* MeleePlayerTarget(PlayerbotAI* botAI)
{
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsPlayer() || !target->IsAlive() || !target->IsInWorld() ||
        !botAI->GetBot()->IsWithinMeleeRange(target))
        return nullptr;

    return target;
}
}  // namespace

bool PvpRendTrigger::IsActive()
{
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    // Rend: Battle or Defensive Stance (Arms lives in Battle Stance in PvP).
    if (!botAI->HasAura("battle stance", bot) && !botAI->HasAura("defensive stance", bot))
        return false;

    Unit* target = MeleePlayerTarget(botAI);
    if (!target || target->GetHealthPct() < EXECUTE_RANGE_PCT || botAI->GetAura("rend", target, true))
        return false;

    SpellInfo const* info = ReadyPvpSpell(botAI, "rend");
    return info && !target->IsImmunedToSpell(info);
}

bool PvpOverpowerTrigger::IsActive()
{
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || !botAI->HasAura("battle stance", bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive() || !bot->IsWithinMeleeRange(target) || !ReadyPvpSpell(botAI, "overpower"))
        return false;

    // The core cast check: the dodge / Taste for Blood window (aura state), immunity, line of sight.
    return botAI->CanCastSpell("overpower", target);
}

bool PvpRetaliationWanted(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    // Retaliation: Battle Stance only; not while one is already up.
    if (!botAI->HasAura("battle stance", bot) || botAI->HasAura("retaliation", bot) ||
        !ReadyPvpSpell(botAI, "retaliation"))
        return false;

    uint8 meleePlayers = 0;
    for (Unit* attacker : bot->getAttackers())
    {
        Player* player = attacker ? attacker->ToPlayer() : nullptr;
        if (!player || !player->IsAlive() || player->GetVictim() != bot || !player->IsHostileTo(bot) ||
            ai::pvp::IsHardControlled(player) || !PlayerbotAI::IsMelee(player, true) ||
            !player->IsWithinMeleeRange(bot))
            continue;

        ++meleePlayers;
    }

    return meleePlayers >= 2 || (meleePlayers == 1 && bot->GetHealthPct() < RETALIATION_SOLO_HEALTH);
}

bool PvpBerserkerRageBreaksControl(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "berserker rage")->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info)
        return false;

    // Spell::CheckCasterAuras: a stunned / confused / feared caster may cast a spell whose immunity covers every
    // control on it (SPELL_ATTR1_IMMUNITY_PURGES_EFFECT); a fear alone is also fine with ALLOW_WHILE_FLEEING.
    uint64 mask = 0;
    if (info->HasAttribute(SPELL_ATTR1_IMMUNITY_PURGES_EFFECT))
    {
        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        {
            if (info->Effects[i].ApplyAuraName == SPELL_AURA_MECHANIC_IMMUNITY)
                mask |= 1ULL << uint32(info->Effects[i].MiscValue);
            else if (info->Effects[i].ApplyAuraName == SPELL_AURA_MECHANIC_IMMUNITY_MASK)
                mask |= uint64(uint32(info->Effects[i].MiscValue));
        }
    }

    bool const fleeingOk = info->HasAttribute(SPELL_ATTR5_ALLOW_WHILE_FLEEING);
    bool controlled = false;
    for (AuraType type : { SPELL_AURA_MOD_STUN, SPELL_AURA_MOD_CONFUSE, SPELL_AURA_MOD_FEAR })
    {
        for (AuraEffect const* effect : bot->GetAuraEffectsByType(type))
        {
            controlled = true;
            if (effect->GetSpellInfo()->GetAllEffectsMechanicMask() & mask)
                continue;

            if (type == SPELL_AURA_MOD_FEAR && fleeingOk)
                continue;

            return false;  // a control Berserker Rage does not break: the cast would fail
        }
    }

    return controlled;
}

bool PvpBerserkerRageTrigger::IsActive()
{
    if (!ArmsPvpActive(botAI) || botAI->HasAura("berserker rage", bot))
        return false;

    // No rage cost; known and off cooldown. ReadyPvpSpell checks no control state.
    return ReadyPvpSpell(botAI, "berserker rage") && PvpBerserkerRageBreaksControl(botAI);
}

Unit* FindPvpShatteringThrowTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !botAI->HasAura("battle stance", bot) || !ReadyPvpSpell(botAI, "shattering throw"))
        return nullptr;

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = botAI->GetUnit(guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsHostileTo(bot) ||
            !bot->IsWithinDistInMap(enemy, SHATTERING_THROW_RANGE) || !HasShatterableImmunity(enemy) ||
            !bot->IsWithinLOSInMap(enemy))
            continue;

        return enemy;
    }

    return nullptr;
}

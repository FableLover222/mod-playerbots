/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PriestTriggers.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "PvpBurst.h"
#include "PvpUtils.h"
#include "TargetValue.h"

// ---- PvP -------------------------------------------------------------------------------------------------------

namespace
{
constexpr float PRIEST_SHIELD_RANGE = 40.0f;
constexpr float PRIEST_DISPEL_RANGE = 30.0f;
constexpr float FEAR_WARD_THREAT_RANGE = 40.0f;
constexpr float MASS_DISPEL_RANGE = 28.0f;            // 30 yd spell, 15 yd radius around the impact point
constexpr float MASS_DISPEL_HEAL_FIRST_HEALTH = 40.0f;  // a teammate this low gets the global cooldown instead
constexpr float PSYCHIC_SCREAM_RANGE = 7.0f;          // 8 yd radius
constexpr float PSYCHIC_SCREAM_SINGLE_HEALTH = 80.0f;
constexpr float PSYCHIC_SCREAM_SINGLE_REDUCED_HEALTH = 90.0f;  // v54: under a healing reduction
constexpr float PSYCHIC_HORROR_RANGE = 8.0f;
constexpr float PSYCHIC_HORROR_HEALTH = 70.0f;
constexpr float DISPERSION_CONTROLLED_HEALTH = 60.0f;
constexpr uint8 OFFENSIVE_DISPEL_MIN_MANA = 20;          // a damage priest keeps the mana for its DoTs / Mind Blast

// Alive enemy players auto-attacking `unit`.
uint8 CountPlayerAttackers(Unit* unit)
{
    uint8 count = 0;
    for (Unit* attacker : unit->getAttackers())
        if (attacker && attacker->IsAlive() && attacker->IsPlayer() && attacker->GetVictim() == unit)
            ++count;

    return count;
}

// First enemy player from "nearest enemy players" within `range` and line of sight that `accept` takes.
template <typename Accept>
Unit* FindEnemyPlayer(PlayerbotAI* botAI, float range, Accept accept)
{
    Player* bot = botAI->GetBot();
    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    for (ObjectGuid const& guid : enemies)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || !unit->IsPlayer() || !unit->IsInWorld() ||
            unit->GetMapId() != bot->GetMapId() || bot->GetDistance(unit) > range || !bot->IsWithinLOSInMap(unit))
            continue;

        if (accept(unit))
            return unit;
    }

    return nullptr;
}

bool KnowsReadySpell(PlayerbotAI* botAI, std::string const& name)
{
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    return spellId && !botAI->GetBot()->HasSpellCooldown(spellId);
}

// v54: `unit` would ignore the priest's fear (Berserker Rage, Fear Ward, Will of the Forsaken, Divine Shield...).
bool IsImmuneToScream(PlayerbotAI* botAI, Unit* unit)
{
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "psychic scream")->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return !info || unit->IsImmunedToSpell(info) || botAI->HasAura("fear ward", unit);
}
}  // namespace

Unit* FindPvpShieldTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot))
        return nullptr;

    std::vector<Player*> candidates{bot};
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource(); member && member != bot)
                candidates.push_back(member);

    Unit* best = nullptr;
    uint8 bestAttackers = 0;
    for (Player* member : candidates)
    {
        if (!member->IsAlive() || !member->IsInWorld() || member->GetMapId() != bot->GetMapId() ||
            !member->IsInCombat() || (member != bot && (bot->GetDistance(member) > PRIEST_SHIELD_RANGE ||
                                                        !bot->IsWithinLOSInMap(member))))
            continue;

        if (botAI->HasAnyAuraOf(member, "power word: shield", "weakened soul", nullptr))
            continue;

        uint8 const attackers = CountPlayerAttackers(member);
        if (!attackers)
            continue;

        // Most enemy players on it first, the lower health on a tie.
        if (!best || attackers > bestAttackers ||
            (attackers == bestAttackers && member->GetHealthPct() < best->GetHealthPct()))
        {
            best = member;
            bestAttackers = attackers;
        }
    }

    return best;
}

Unit* FindPvpOffensiveDispelTarget(PlayerbotAI* botAI, ai::pvp::OffensiveDispelMemory const* memory,
                                   uint32* buffSpellId)
{
    if (!ai::pvp::IsInPvpCombat(botAI->GetBot()))
        return nullptr;

    // v54 (not legacy): healing first, strict buff list, kill-target-only shields, random-pick odds, per-buff backoff
    // (PvpOffensiveDispel.h).
    if (!botAI->IsLegacyPvp())
        return ai::pvp::FindOffensiveDispelTarget(botAI, "dispel magic", PRIEST_DISPEL_RANGE, memory, buffSpellId);

    return FindEnemyPlayer(botAI, PRIEST_DISPEL_RANGE,
                           [](Unit* unit) { return ai::pvp::FindHighValueMagicBuff(unit, false) != nullptr; });
}

Unit* FindPvpMassDispelTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || !KnowsReadySpell(botAI, "mass dispel"))
        return nullptr;

    if (Unit* hurt = botAI->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get())
        if (hurt->IsAlive() && hurt->GetHealthPct() < MASS_DISPEL_HEAL_FIRST_HEALTH)
            return nullptr;

    return FindEnemyPlayer(botAI, MASS_DISPEL_RANGE, [botAI](Unit* unit)
                           { return botAI->HasAura("divine shield", unit) || botAI->HasAura("ice block", unit); });
}

Unit* FindPvpPsychicHorrorTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || bot->GetHealthPct() >= PSYCHIC_HORROR_HEALTH ||
        !KnowsReadySpell(botAI, "psychic horror"))
        return nullptr;

    Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, PSYCHIC_HORROR_RANGE);
    if (!melee || ai::pvp::IsHardControlled(melee) || !ai::pvp::DrAllows(melee, DIMINISHING_HORROR))
        return nullptr;

    return melee;
}

bool PvpShieldPressuredTrigger::IsActive() { return FindPvpShieldTarget(botAI) != nullptr; }

bool PvpPsychicScreamTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !KnowsReadySpell(botAI, "psychic scream"))
        return false;

    uint8 fearable = 0;
    for (Unit* attacker : bot->getAttackers())
    {
        if (attacker && attacker->IsAlive() && attacker->IsPlayer() && attacker->GetVictim() == bot &&
            bot->GetDistance(attacker) <= PSYCHIC_SCREAM_RANGE && !ai::pvp::IsHardControlled(attacker) &&
            ai::pvp::DrAllows(attacker, DIMINISHING_FEAR) &&
            (botAI->IsLegacyPvp() || !IsImmuneToScream(botAI, attacker)))  // v54: Berserker Rage, Fear Ward, ...
            ++fearable;
    }

    // v54 (not legacy): one melee while the priest is under a healing reduction (Mortal Strike, Wound Poison...) is
    // feared from 90% (was 80%): every heal is halved and the next Mortal Strike keeps it so.
    float threshold = PSYCHIC_SCREAM_SINGLE_HEALTH;
    if (!botAI->IsLegacyPvp() && ai::pvp::HasHealingReduction(bot))
        threshold = PSYCHIC_SCREAM_SINGLE_REDUCED_HEALTH;

    return fearable >= 2 || (fearable == 1 && bot->GetHealthPct() < threshold);
}

bool PvpFearWardTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !KnowsReadySpell(botAI, "fear ward") || botAI->HasAura("fear ward", bot))
        return false;

    return FindEnemyPlayer(botAI, FEAR_WARD_THREAT_RANGE, [](Unit* unit)
                           {
                               uint8 const cls = unit->getClass();
                               return cls == CLASS_WARLOCK || cls == CLASS_PRIEST || cls == CLASS_WARRIOR;
                           }) != nullptr;
}

bool PvpOffensiveDispelTrigger::IsActive()
{
    // Caster comp fixes: Dispel Magic on enemies was the shadow priest's most cast spell. Gated like the shaman's Purge
    // for a damage priest: held while a group member in range is below 60% and below 20% mana.
    if (!botAI->IsLegacyPvp() && !PlayerbotAI::IsHeal(bot) &&
        (ai::pvp::ShouldHoldCure(bot, bot, DISPEL_MAGIC) ||
         AI_VALUE2(uint8, "mana", "self target") < OFFENSIVE_DISPEL_MIN_MANA))
        return false;

    // v54: the held conditions (melee on the priest, priest below 80%, teammate below 70%) live in the finder.
    return FindPvpOffensiveDispelTarget(botAI) != nullptr;
}

bool PvpMassDispelImmunityTrigger::IsActive() { return FindPvpMassDispelTarget(botAI) != nullptr; }

bool PvpPsychicHorrorTrigger::IsActive() { return FindPvpPsychicHorrorTarget(botAI) != nullptr; }

bool PvpDispersionControlledTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->GetHealthPct() >= DISPERSION_CONTROLLED_HEALTH ||
        botAI->HasAura("dispersion", bot) || !KnowsReadySpell(botAI, "dispersion"))
        return false;

    return bot->HasAuraType(SPELL_AURA_MOD_STUN) || bot->HasAuraType(SPELL_AURA_MOD_FEAR);
}

bool ShadowProtectionTrigger::IsActive()
{
    return BuffTrigger::IsActive() && !botAI->HasAura("prayer of shadow protection", GetTarget());
}

bool PowerWordFortitudeTrigger::IsActive()
{
    return BuffTrigger::IsActive() && !botAI->HasAura("power word: fortitude", GetTarget()) &&
           !botAI->HasAura("prayer of fortitude", GetTarget());
}

bool DivineSpiritTrigger::IsActive()
{
    return BuffTrigger::IsActive() && !botAI->HasAura("divine spirit", GetTarget()) &&
           !botAI->HasAura("prayer of spirit", GetTarget());
}

bool InnerFireTrigger::IsActive()
{
    Unit* target = GetTarget();
    return SpellTrigger::IsActive() && !botAI->HasAura(spell, target);
}

bool FearWardOnMainTankTrigger::IsActive()
{
    uint32 const spellId = AI_VALUE2(uint32, "spell id", spell);
    if (!spellId || bot->HasSpellCooldown(spellId))
        return false;

    return BuffOnMainTankTrigger::IsActive();
}

bool ShadowformTrigger::IsActive() { return !botAI->HasAura("shadowform", bot); }

bool ShadowfiendTrigger::IsActive() { return BoostTrigger::IsActive() && !bot->HasSpellCooldown(34433); }

BindingHealTrigger::BindingHealTrigger(PlayerbotAI* botAI)
    : PartyMemberLowHealthTrigger(botAI, "binding heal", sPlayerbotAIConfig.LowHealth, 0)
{
}

bool BindingHealTrigger::IsActive()
{
    return PartyMemberLowHealthTrigger::IsActive() &&
           AI_VALUE2(uint8, "health", "self target") < sPlayerbotAIConfig.MediumHealth;
}

const std::set<uint32> MindSearChannelCheckTrigger::MIND_SEAR_SPELL_IDS = {
    48045,  // Mind Sear Rank 1
    53023   // Mind Sear Rank 2
};

bool MindSearChannelCheckTrigger::IsActive()
{
    Player* bot = botAI->GetBot();

    // Check if the bot is channeling a spell
    if (Spell* spell = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
    {
        // Only trigger if the spell being channeled is Mind Sear
        if (MIND_SEAR_SPELL_IDS.count(spell->m_spellInfo->Id))
            return !HasEnoughAoeTargets(botAI, bot->GetPosition(), sPlayerbotAIConfig.SightDistance, minEnemies);
    }

    // Not channeling Mind Sear
    return false;
}

// ---- PvP round 2 ---------------------------------------------------------------------------------------------------

namespace
{
constexpr float POWER_INFUSION_RANGE = 30.0f;
constexpr float POWER_INFUSION_KILL_HEALTH = 60.0f;
constexpr float POWER_INFUSION_SELF_HEALTH = 50.0f;
constexpr float PRIEST_HEAL_RANGE = 40.0f;
constexpr float INNER_FOCUS_EMERGENCY_HEALTH = 35.0f;
constexpr float DESPERATE_PRAYER_PVP_HEALTH = 45.0f;
constexpr float DESPERATE_PRAYER_PVP_V52_HEALTH = 60.0f;  // v52 (not legacy): earlier, before the execute range
}  // namespace

bool PowerInfusionTrigger::IsActive()
{
    if (botAI->IsLegacyPvp())
        return BoostTrigger::IsActive();

    if (!BoostTrigger::IsActive())
        return false;

    // PvE and Shadow keep the stock boost behaviour.
    if (!ai::pvp::IsInPvpCombat(bot) || !PlayerbotAI::IsHeal(bot))
        return true;

    for (Player* member : ai::pvp::GroupMembersInRange(bot, PRIEST_HEAL_RANGE, true))
        if (member->GetHealthPct() < POWER_INFUSION_SELF_HEALTH)
            return true;

    return false;
}

Unit* FindPvpPowerInfusionTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || !KnowsReadySpell(botAI, "power infusion"))
        return nullptr;

    for (Player* member : ai::pvp::GroupMembersInRange(bot, POWER_INFUSION_RANGE, false))
    {
        if (!member->IsInCombat() || !PlayerbotAI::IsCaster(member, true) || PlayerbotAI::IsHeal(member, true) ||
            !bot->IsWithinLOSInMap(member))
            continue;

        if (botAI->HasAnyAuraOf(member, "power infusion", "heroism", "bloodlust", "arcane power", nullptr))
            continue;

        Unit* target = ObjectAccessor::GetUnit(*member, member->GetTarget());
        if (target && target->IsAlive() && target->IsPlayer() && target->IsHostileTo(member) &&
            target->GetHealthPct() < POWER_INFUSION_KILL_HEALTH)
            return member;
    }

    return nullptr;
}

bool PvpInnerFocusEmergencyTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->HasAura("inner focus", bot) || !KnowsReadySpell(botAI, "inner focus"))
        return false;

    for (Player* member : ai::pvp::GroupMembersInRange(bot, PRIEST_HEAL_RANGE, true))
        if (member->GetHealthPct() < INNER_FOCUS_EMERGENCY_HEALTH && (member == bot || bot->IsWithinLOSInMap(member)))
            return true;

    return false;
}

bool PvpDesperatePrayerTrigger::IsActive()
{
    float const threshold = botAI->IsLegacyPvp() ? DESPERATE_PRAYER_PVP_HEALTH : DESPERATE_PRAYER_PVP_V52_HEALTH;
    if (!ai::pvp::IsInPvpCombat(bot) || bot->GetHealthPct() >= threshold ||
        !KnowsReadySpell(botAI, "desperate prayer"))
        return false;

    if (ai::pvp::CountPlayerMeleeOn(bot))
        return true;

    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");
    return ai::pvp::CountEnemiesTargeting(bot, bot, enemies) > 0;
}

// ---- v47 Icy Veins audit, Shadow (PvP only, not legacy) -----------------------------------------------------------

namespace
{
constexpr float SHADOW_EMERGENCY_HEAL_HEALTH = 30.0f;
constexpr float SHADOW_EMERGENCY_HEAL_MIN_MANA = 10.0f;
constexpr float FRIENDLY_HEALER_SEARCH_RANGE = 80.0f;  // our healer may stand far from the priest, near the member
constexpr float SWD_BREAK_MIN_HEALTH = 30.0f;          // the backlash must not kill the priest
constexpr float FADE_SNARE_MELEE_RANGE = 10.0f;
constexpr uint32 IMPROVED_SHADOWFORM_R1 = 47569;
constexpr uint32 IMPROVED_SHADOWFORM_R2 = 47570;
}  // namespace

Unit* FindPvpShadowEmergencyHealTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || PlayerbotAI::IsHeal(bot) ||
        !botAI->HasSpell("flash heal") || ai::pvp::IsCastLockedOut(bot) ||
        bot->GetPowerPct(POWER_MANA) < SHADOW_EMERGENCY_HEAL_MIN_MANA)
        return nullptr;

    Player* critical = nullptr;
    for (Player* member : ai::pvp::GroupMembersInRange(bot, PRIEST_HEAL_RANGE, true))
    {
        if (member->GetHealthPct() >= SHADOW_EMERGENCY_HEAL_HEALTH || ai::pvp::IsHealImmune(member) ||
            (member != bot && !bot->IsWithinLOSInMap(member)))
            continue;

        if (!critical || member->GetHealthPct() < critical->GetHealthPct())
            critical = member;
    }

    if (!critical)
        return nullptr;

    // A healer of ours that is alive and able takes it.
    for (Player* member : ai::pvp::GroupMembersInRange(bot, FRIENDLY_HEALER_SEARCH_RANGE, false))
        if (PlayerbotAI::IsHeal(member, true) && !ai::pvp::IsCastLockedOut(member) &&
            member->GetDistance(critical) <= PRIEST_HEAL_RANGE && (member == critical || member->IsWithinLOSInMap(critical)))
            return nullptr;

    return critical;
}

Unit* FindPvpShadowWordDeathBreakTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "shadow word: death")->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info)
        return nullptr;

    float const range = info->GetMaxRange(false, bot);
    auto usable = [bot, range](Unit* unit)
    {
        return unit && unit->IsAlive() && unit->IsInWorld() && unit->IsInMap(bot) && bot->IsValidAttackTarget(unit) &&
               bot->GetDistance(unit) <= range && bot->IsWithinLOSInMap(unit) &&
               !ai::pvp::IsImmuneToBotDamage(unit, true) && !ai::pvp::IsDamageImmuneTurtle(unit) &&
               !ai::pvp::HasTeamBreakableControl(bot, unit);
    };

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (usable(target))
        return target;

    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get())
        if (Unit* enemy = botAI->GetUnit(guid); usable(enemy))
            return enemy;

    for (Unit* attacker : bot->getAttackers())
        if (usable(attacker))
            return attacker;

    return nullptr;
}

bool PvpShadowWordDeathCcBreakTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        bot->GetHealthPct() < SWD_BREAK_MIN_HEALTH || !KnowsReadySpell(botAI, "shadow word: death"))
        return false;

    int32 const landing = ai::pvp::BreakableControlLandingMs(bot, AI_VALUE(GuidVector, "nearest enemy players"));
    return landing >= ai::pvp::SWD_BREAK_MIN_MS && landing <= ai::pvp::SWD_BREAK_MAX_MS &&
           FindPvpShadowWordDeathBreakTarget(botAI) != nullptr;
}

bool PvpFadeSnareTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || !botAI->HasAura("shadowform", bot) ||
        (!bot->HasAura(IMPROVED_SHADOWFORM_R1) && !bot->HasAura(IMPROVED_SHADOWFORM_R2)) ||
        bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || !KnowsReadySpell(botAI, "fade"))
        return false;

    if (!bot->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED) && !bot->HasRootAura())
        return false;

    return ai::pvp::FindEnemyPlayerOnBot(bot, FADE_SNARE_MELEE_RANGE) ||
           ai::pvp::FindEnemyMeleePlayerNear(bot, AI_VALUE(GuidVector, "nearest enemy players"),
                                             FADE_SNARE_MELEE_RANGE);
}
// ---- end v47 Icy Veins audit ---------------------------------------------------------------------------------------

// ---- v48 Disc PvP healing (PvP only, not legacy) -------------------------------------------------------------------

namespace
{
constexpr float DISC_FLASH_HEAL_HEALTH = 80.0f;  // v52: was 70
constexpr float DISC_FLASH_HEAL_MIN_MANA = 5.0f;
}  // namespace

bool PvpDiscFlashHealTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || !botAI->HasSpell("flash heal") ||
        ai::pvp::IsCastLockedOut(bot) || bot->GetPowerPct(POWER_MANA) < DISC_FLASH_HEAL_MIN_MANA)
        return false;

    Unit* target = AI_VALUE(Unit*, "party member to heal");
    if (!target || !target->IsAlive() || target->GetHealthPct() >= DISC_FLASH_HEAL_HEALTH ||
        ai::pvp::IsHealImmune(target) || bot->GetDistance(target) > PRIEST_HEAL_RANGE ||
        (target != bot && !bot->IsWithinLOSInMap(target)))
        return false;

    // The instants first: Power Word: Shield (when it can go on), then Penance. v52: a moving priest cannot channel
    // Penance either - the Flash Heal action stops the movement and casts (CastPvpDiscFlashHealAction).
    if (!botAI->HasAnyAuraOf(target, "power word: shield", "weakened soul", nullptr))
        return false;

    return !KnowsReadySpell(botAI, "penance") || bot->isMoving();
}

// ---- v52: Disc defensives earlier (PvP only, not legacy) -----------------------------------------------------------

namespace
{
constexpr float PAIN_SUPPRESSION_SELF_HEALTH = 50.0f;          // v54: was 45
constexpr float PAIN_SUPPRESSION_SELF_REDUCED_HEALTH = 60.0f;  // v54: a melee on the priest under a healing reduction
constexpr float PAIN_SUPPRESSION_SELF_TWO_HEALTH = 65.0f;      // v54: was 60
}  // namespace

bool PvpPainSuppressionSelfTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || !KnowsReadySpell(botAI, "pain suppression") ||
        botAI->HasAura("pain suppression", bot))
        return false;

    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");
    uint8 const melee = ai::pvp::CountPlayerMeleeOn(bot);
    uint8 const aiming = ai::pvp::CountEnemiesTargeting(bot, bot, enemies);
    if (!melee && !aiming)
        return false;

    float const health = bot->GetHealthPct();
    return health < PAIN_SUPPRESSION_SELF_HEALTH || (aiming >= 2 && health < PAIN_SUPPRESSION_SELF_TWO_HEALTH) ||
           (melee && ai::pvp::HasHealingReduction(bot) && health < PAIN_SUPPRESSION_SELF_REDUCED_HEALTH);
}

// ---- v54: Disc under melee pressure (PvP only, not legacy) ----------------------------------------------------------

namespace
{
constexpr float DISC_SELF_PRESSURE_MAX_HEALTH = 95.0f;
constexpr float DISC_SELF_PRESSURE_PARTNER_HEALTH = 50.0f;  // a lower partner below this: the party heals decide
}  // namespace

bool PvpDiscSelfPressureTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || !PlayerbotAI::IsHeal(bot) ||
        bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || bot->GetHealthPct() >= DISC_SELF_PRESSURE_MAX_HEALTH)
        return false;

    float const health = bot->GetHealthPct();
    for (Player* member : ai::pvp::GroupMembersInRange(bot, PRIEST_HEAL_RANGE, false))
        if (member->GetHealthPct() < DISC_SELF_PRESSURE_PARTNER_HEALTH && member->GetHealthPct() < health)
            return false;

    return ai::pvp::FindPressuringMelee(botAI) != nullptr;
}

bool PriestEnemyPlayerNear(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    // arena / battleground preparation: gates closed, nothing fights yet - the team is buffed (the brain also does it)
    if (Battleground* prep = bot->GetBattleground())
        if (prep->GetStatus() == STATUS_WAIT_JOIN)
            return false;
    if (ai::pvp::IsInPvpCombat(bot))
        return true;

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    for (ObjectGuid const& guid : enemies)
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (enemy && enemy->IsAlive() && enemy->IsInMap(bot) && bot->GetDistance(enemy) <= PRIEST_REBUFF_ENEMY_RANGE)
            return true;
    }

    return false;
}

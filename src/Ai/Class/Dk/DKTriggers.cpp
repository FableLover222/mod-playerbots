/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DKTriggers.h"
#include "GenericTriggers.h"
#include "Pet.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "SharedDefines.h"
#include "SpellAuraEffects.h"
#include <string>

namespace
{
constexpr uint32 DEATH_COIL_RUNIC_POWER = 400;  // runic power is stored x10
constexpr uint8 ANTI_MAGIC_SHELL_MAGIC_DOTS = 3;
constexpr uint8 ICEBOUND_STUNNED_HEALTH = 60;
constexpr uint8 LICHBORNE_LOW_HEALTH = 35;
constexpr uint8 LICHBORNE_HEAL_HEALTH = 60;
constexpr float GNAW_KILL_WINDOW_HEALTH = 40.0f;
constexpr float STRANGULATE_KILL_WINDOW_HEALTH = 60.0f;
constexpr float DEATH_GRIP_MIN_DISTANCE = 8.0f;
constexpr float DEATH_GRIP_RANGE = 30.0f;
constexpr uint64 FEAR_CHARM_SLEEP_MECHANICS =
    (1ULL << MECHANIC_FEAR) | (1ULL << MECHANIC_CHARM) | (1ULL << MECHANIC_SLEEP);

// True when any attacker is casting a harmful spell at the bot that `match` accepts.
template <typename Match>
bool IsAttackerCastingAtBot(PlayerbotAI* botAI, Player* bot, Match match)
{
    GuidVector const attackers = botAI->GetAiObjectContext()->GetValue<GuidVector>("attackers")->Get();
    for (ObjectGuid const& guid : attackers)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;

        if (Spell* spell = ai::pvp::GetHarmfulCastAt(unit, bot))
            if (match(spell->m_spellInfo))
                return true;
    }

    return false;
}
}  // namespace

bool StrangulateOnEnemyHealerTrigger::IsActive()
{
    if (!InterruptEnemyHealerTrigger::IsActive())
        return false;

    if (!ai::pvp::IsInPvpCombat(bot))
        return true;

    Unit* target = AI_VALUE(Unit*, "current target");
    return target && target->GetHealthPct() < STRANGULATE_KILL_WINDOW_HEALTH;
}

bool AntiMagicShellTrigger::IsActive()
{
    if (!bot->IsInCombat() || botAI->HasAura("anti-magic shell", bot))
        return false;

    if (!ai::pvp::IsInPvpCombat(bot) &&
        AI_VALUE2(uint8, "health", "self target") > sPlayerbotAIConfig.MediumHealth)
        return false;

    if (IsAttackerCastingAtBot(botAI, bot, [](SpellInfo const* info)
                               { return (info->GetSchoolMask() & SPELL_SCHOOL_MASK_MAGIC) != 0; }))
        return true;

    uint8 magicDots = 0;
    for (AuraEffect const* effect : bot->GetAuraEffectsByType(SPELL_AURA_PERIODIC_DAMAGE))
        if (effect->GetSpellInfo()->GetSchoolMask() & SPELL_SCHOOL_MASK_MAGIC)
            ++magicDots;

    return magicDots >= ANTI_MAGIC_SHELL_MAGIC_DOTS;
}

bool IceboundFortitudeStunnedTrigger::IsActive()
{
    return bot->IsInCombat() && bot->HasAuraType(SPELL_AURA_MOD_STUN) &&
           AI_VALUE2(uint8, "health", "self target") < ICEBOUND_STUNNED_HEALTH;
}

bool LichborneIncomingCcTrigger::IsActive()
{
    if (!bot->IsInCombat() || botAI->HasAura("lichborne", bot) || botAI->HasAura("anti-magic shell", bot))
        return false;

    return IsAttackerCastingAtBot(botAI, bot, [](SpellInfo const* info)
                                  { return (info->GetAllEffectsMechanicMask() & FEAR_CHARM_SLEEP_MECHANICS) != 0; });
}

bool LichborneLowHealthTrigger::IsActive()
{
    return ai::pvp::IsInPvpCombat(bot) && bot->IsInCombat() &&
           AI_VALUE2(uint8, "health", "self target") < LICHBORNE_LOW_HEALTH &&
           bot->GetPower(POWER_RUNIC_POWER) >= DEATH_COIL_RUNIC_POWER && !botAI->HasAura("lichborne", bot);
}

bool LichborneHealTrigger::IsActive()
{
    return bot->IsInCombat() && botAI->HasAura("lichborne", bot) &&
           AI_VALUE2(uint8, "health", "self target") < LICHBORNE_HEAL_HEALTH;
}

Unit* FindGnawTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Pet* pet = bot->GetPet();
    if (!pet || !pet->IsAlive() || !pet->HasSpell(SPELL_GHOUL_GNAW) || pet->HasSpellCooldown(SPELL_GHOUL_GNAW) ||
        pet->HasUnitState(UNIT_STATE_CONTROLLED))
        return nullptr;

    Unit* target = pet->GetVictim();
    if (!target)
        target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();

    if (!target || !target->IsAlive() || !pet->IsWithinMeleeRange(target) || target->HasAuraType(SPELL_AURA_MOD_STUN))
        return nullptr;

    if (target->IsNonMeleeSpellCast(false))
        return target;

    if (target->IsPlayer() && target->GetHealthPct() < GNAW_KILL_WINDOW_HEALTH && ai::pvp::IsInPvpCombat(bot))
        return target;

    return nullptr;
}

bool GnawTrigger::IsActive() { return FindGnawTarget(botAI) != nullptr; }

bool DeathGripKillTargetTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    // Ready check here: on cooldown the node's Icy Touch alternative would outrank chasing every tick.
    uint32 deathGripId = AI_VALUE2(uint32, "spell id", "death grip");
    if (!deathGripId || bot->HasSpellCooldown(deathGripId))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsPlayer() || !target->IsAlive())
        return false;

    float const distance = bot->GetDistance(target);
    if (distance < DEATH_GRIP_MIN_DISTANCE || distance > DEATH_GRIP_RANGE)
        return false;

    return target->isMoving() || target->IsNonMeleeSpellCast(false);
}

bool DKPresenceTrigger::IsActive()
{
    Unit* target = GetTarget();
    return !botAI->HasAura("blood presence", target) && !botAI->HasAura("unholy presence", target) &&
           !botAI->HasAura("frost presence", target);
}

bool PestilenceGlyphTrigger::IsActive()
{
    if (!SpellTrigger::IsActive())
    {
        return false;
    }
    if (!bot->HasAura(63334))
    {
        return false;
    }
    Aura* blood_plague = botAI->GetAura("blood plague", GetTarget(), true, true);
    Aura* frost_fever = botAI->GetAura("frost fever", GetTarget(), true, true);
    if ((blood_plague && blood_plague->GetDuration() <= 3000) || (frost_fever && frost_fever->GetDuration() <= 3000))
    {
        return true;
    }
    return false;
}

// Based on runeSlotTypes
bool HighBloodRuneTrigger::IsActive()
{
    return bot->GetRuneCooldown(0) <= 2000 && bot->GetRuneCooldown(1) <= 2000;
}

bool HighFrostRuneTrigger::IsActive()
{
    return bot->GetRuneCooldown(4) <= 2000 && bot->GetRuneCooldown(5) <= 2000;
}

bool HighUnholyRuneTrigger::IsActive()
{
    return bot->GetRuneCooldown(2) <= 2000 && bot->GetRuneCooldown(3) <= 2000;
}

bool NoRuneTrigger::IsActive()
{
    for (uint32 i = 0; i < MAX_RUNES; ++i)
    {
        if (!bot->GetRuneCooldown(i))
            return false;
    }
    return true;
}

bool DesolationTrigger::IsActive()
{
    return bot->HasAura(66817) && BuffTrigger::IsActive();
}

bool DeathAndDecayCooldownTrigger::IsActive()
{
    uint32 spellId = AI_VALUE2(uint32, "spell id", name);
    if (!spellId)
        return true;

    return bot->GetSpellCooldownDelay(spellId) >= 2000;
}

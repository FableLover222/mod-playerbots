/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HunterTriggers.h"
#include "GenericSpellActions.h"
#include "GenericTriggers.h"
#include "HunterActions.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Pet.h"
#include "PvpUtils.h"
#include "SharedDefines.h"
#include "TargetValue.h"

bool KillCommandTrigger::IsActive()
{
    return !botAI->HasAura("kill command", GetTarget());
}

bool BlackArrowTrigger::IsActive()
{
    if (botAI->HasStrategy("trap weave", BOT_STATE_COMBAT))
        return false;

    return DebuffTrigger::IsActive();
}

bool HunterAspectOfTheDragonhawkTrigger::IsActive()
{
    Unit* target = GetTarget();
    if (!target)
        return false;

    if (!SpellTrigger::IsActive())
        return false;

    if (botAI->HasAura("aspect of the hawk", target) ||
        botAI->HasAura("aspect of the dragonhawk", target))
        return false;

    if (botAI->HasAura("aspect of the viper", target))
        return AI_VALUE2(uint8, "mana", "self target") >= 60;

    return true;
}

bool HunterNoStingsActiveTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    return DebuffTrigger::IsActive() && target &&
           !botAI->HasAura("serpent sting", target, false, true) &&
           !botAI->HasAura("scorpid sting", target, false, true) &&
           !botAI->HasAura("viper sting", target, false, true);
}

bool HuntersPetDeadTrigger::IsActive()
{
    return AI_VALUE(bool, "pet dead") && !AI_VALUE2(bool, "mounted", "self target");
}

bool HuntersPetLowHealthTrigger::IsActive()
{
    Unit* pet = AI_VALUE(Unit*, "pet target");
    return pet && AI_VALUE2(uint8, "health", "pet target") < 40 &&
           !AI_VALUE2(bool, "dead", "pet target") &&
           !AI_VALUE2(bool, "mounted", "self target");
}

bool HuntersPetMediumHealthTrigger::IsActive()
{
    Unit* pet = AI_VALUE(Unit*, "pet target");
    return pet && AI_VALUE2(uint8, "health", "pet target") < sPlayerbotAIConfig.MediumHealth &&
           !AI_VALUE2(bool, "dead", "pet target") && !AI_VALUE2(bool, "mounted", "self target");
}

bool HunterPetNotHappy::IsActive()
{
    return !AI_VALUE(bool, "pet happy") && !AI_VALUE2(bool, "mounted", "self target");
}

bool HunterAspectOfTheViperTrigger::IsActive()
{
    if (botAI->HasStrategy("rnature", BotState::BOT_STATE_COMBAT) ||
        botAI->HasStrategy("rnature", BotState::BOT_STATE_NON_COMBAT) ||
        botAI->HasStrategy("bspeed", BotState::BOT_STATE_COMBAT) ||
        botAI->HasStrategy("bspeed", BotState::BOT_STATE_NON_COMBAT))
        return false;

    return BuffTrigger::IsActive() &&
           AI_VALUE2(uint8, "mana", "self target") < (sPlayerbotAIConfig.LowMana / 2);
}

bool HunterAspectOfThePackTrigger::IsActive()
{
    return BuffTrigger::IsActive() && !botAI->HasAura("aspect of the cheetah", GetTarget());
};

bool HunterLowAmmoTrigger::IsActive()
{
    uint32 ammoCount = AI_VALUE2(uint32, "item count", "ammo");
    return bot->GetGroup() && ammoCount > 0 && ammoCount < 100;
}

bool HunterHasAmmoTrigger::IsActive()
{
    return !AmmoCountTrigger::IsActive();
}

// Valid targets for "Improved Tracking".
// Optional/Utility targets (uncomment for SelfBot).
bool NoTrackTrigger::IsActive()
{
    std::vector<std::string> track_list = {
        "track beasts",
        "track demons",
        "track dragonkin",
        "track elementals",
        "track giants",
        "track humanoids",
        "track undead",
        // "track hidden",
        // "find herbs",
        // "find minerals",
        // "find fish",
        // "find treasure",
    };

    for (auto &track: track_list)
    {
        if (botAI->HasAura(track, bot))
            return false;
    }

    return true;
}

bool SerpentStingOnAttackerTrigger::IsActive()
{
    if (!DebuffOnAttackerTrigger::IsActive())
        return false;

    Unit* target = GetTarget();
    if (!target)
        return false;

    return !botAI->HasAura("scorpid sting", target, false, true) &&
           !botAI->HasAura("viper sting", target, false, true);
}

const std::set<uint32> VolleyChannelCheckTrigger::VOLLEY_SPELL_IDS =
{
    1510,   // Volley Rank 1
    14294,  // Volley Rank 2
    14295,  // Volley Rank 3
    27022,  // Volley Rank 4
    58431,  // Volley Rank 5
    58434   // Volley Rank 6
};

bool VolleyChannelCheckTrigger::IsActive()
{
    if (Spell* spell = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        spell && VOLLEY_SPELL_IDS.count(spell->m_spellInfo->Id))
    {
        return !HasEnoughAoeTargets(botAI, bot->GetPosition(), sPlayerbotAIConfig.SightDistance, minEnemies);
    }

    return false;
}

// ---- PvP -------------------------------------------------------------------------------------------------------

namespace
{
constexpr float HUNTER_PVP_MELEE_RANGE = 5.0f;
constexpr float HUNTER_KITE_RANGE = 20.0f;         // kite a slowed melee out to 20 yd (shoot from 20-35)
constexpr float HUNTER_CLOSING_RANGE = 25.0f;      // melee on the hunter this close: Concussive / Disengage
constexpr float MASTERS_CALL_THREAT_RANGE = 10.0f;
constexpr float FREEZING_ARROW_RANGE = 35.0f;
constexpr int32 SCATTER_MIN_REMAINING_MS = 1000;  // the arrow flies and the trap arms inside the disorient
constexpr float VIPER_STING_RANGE = 35.0f;
constexpr float VIPER_STING_MIN_TARGET_MANA = 30.0f;

bool KnowsReadySpell(PlayerbotAI* botAI, std::string const& name)
{
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    return spellId && !botAI->GetBot()->HasSpellCooldown(spellId);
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
}  // namespace

bool TargetRemoveMagicTrigger::IsActive()
{
    if (botAI->IsLegacyPvp())
        return TargetAuraDispelTrigger::IsActive();

    if (!ai::pvp::IsInPvpCombat(bot))
        return TargetAuraDispelTrigger::IsActive();

    Unit* target = GetTarget();
    return target && target->IsPlayer() && ai::pvp::FindHighValueMagicBuff(target, false);
}

Unit* FindScatteredForFreezingArrow(PlayerbotAI* botAI)
{
    if (!ai::pvp::IsInPvpCombat(botAI->GetBot()) || !KnowsReadySpell(botAI, "freezing arrow"))
        return nullptr;

    return FindEnemyPlayer(botAI, FREEZING_ARROW_RANGE, [botAI](Unit* unit)
                           {
                               Aura* scatter = botAI->GetAura("scatter shot", unit, true);
                               return scatter && scatter->GetDuration() >= SCATTER_MIN_REMAINING_MS &&
                                      ai::pvp::DrAllows(unit, DIMINISHING_DISORIENT);
                           });
}

Unit* FindPvpViperStingTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || !KnowsReadySpell(botAI, "viper sting"))
        return nullptr;

    // Not the current target: the hunter keeps Serpent Sting there (one sting per hunter on a target).
    Unit* current = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    return FindEnemyPlayer(botAI, VIPER_STING_RANGE, [botAI, current](Unit* unit)
                           {
                               Player* enemy = unit->ToPlayer();
                               return enemy && unit != current && enemy->getPowerType() == POWER_MANA &&
                                      enemy->GetPowerPct(POWER_MANA) >= VIPER_STING_MIN_TARGET_MANA &&
                                      PlayerbotAI::IsHeal(enemy) &&
                                      !botAI->HasAura("viper sting", unit, false, true);
                           });
}

bool ScatterFreezingArrowTrigger::IsActive() { return FindScatteredForFreezingArrow(botAI) != nullptr; }

bool HunterPvpMeleeTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, HUNTER_PVP_MELEE_RANGE);
    return melee && !ai::pvp::IsHardControlled(melee);
}

bool HunterKiteTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasRootAura() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    return ai::pvp::FindEnemyPlayerOnBot(bot, HUNTER_KITE_RANGE, true) != nullptr;
}

bool HunterMeleeClosingPvpTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, HUNTER_CLOSING_RANGE);
    Player* player = melee ? melee->ToPlayer() : nullptr;
    return player && PlayerbotAI::IsMelee(player, true) && !ai::pvp::IsHardControlled(melee);
}

bool MastersCallPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !KnowsReadySpell(botAI, "master's call"))
        return false;

    Pet* pet = bot->GetPet();
    if (!pet || !pet->IsAlive())
        return false;

    if (!bot->HasRootAura() && !bot->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED))
        return false;

    return ai::pvp::FindEnemyPlayerOnBot(bot, MASTERS_CALL_THREAT_RANGE) != nullptr;
}

bool ViperStingPvpTrigger::IsActive() { return FindPvpViperStingTarget(botAI) != nullptr; }

// ---- PvP round 2 ----------------------------------------------------------------------------------------------------

namespace
{
constexpr float AIMED_SHOT_MIN_RANGE = 5.0f;
constexpr float AIMED_SHOT_MAX_RANGE = 35.0f;
constexpr float SCARE_BEAST_RANGE = 30.0f;
constexpr int32 FEIGN_DEATH_LANDING_MS = 600;  // late enough that the caster cannot re-target before it lands
}  // namespace

bool AimedShotPvpTrigger::IsActive()
{
    // Keep a Mortal Strike effect on the player kill target when nobody else provides one.
    if (!ai::pvp::IsInPvpCombat(bot) || !KnowsReadySpell(botAI, "aimed shot"))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsPlayer() || !target->IsAlive() || ai::pvp::HasHealingReduction(target))
        return false;

    float const distance = bot->GetDistance(target);
    if (distance < AIMED_SHOT_MIN_RANGE || distance > AIMED_SHOT_MAX_RANGE)
        return false;

    uint32 spellId = AI_VALUE2(uint32, "spell id", "aimed shot");
    return ai::pvp::HasPowerForSpell(bot, sSpellMgr->GetSpellInfo(spellId));
}

Unit* FindPvpScareBeastTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || !KnowsReadySpell(botAI, "scare beast"))
        return nullptr;

    // A druid in Cat / Bear (beast) form beating on the hunter or a partner; never the kill target, which the hunter
    // keeps shooting (damage breaks the fear).
    Unit* current = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    return FindEnemyPlayer(botAI, SCARE_BEAST_RANGE, [bot, current](Unit* unit)
                           {
                               if (unit == current || unit->GetCreatureType() != CREATURE_TYPE_BEAST ||
                                   ai::pvp::IsHardControlled(unit) || !ai::pvp::DrAllows(unit, DIMINISHING_FEAR))
                                   return false;

                               Unit* victim = unit->GetVictim();
                               Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
                               return victimPlayer &&
                                      (victimPlayer == bot || victimPlayer->IsInSameGroupWith(bot));
                           });
}

bool ScareBeastPvpTrigger::IsActive() { return FindPvpScareBeastTarget(botAI) != nullptr; }

bool FeignDeathPvpTrigger::IsActive()
{
    // Feign Death makes every cast aimed at the hunter fail: drop a polymorph / fear / cyclone / hex as it lands.
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !KnowsReadySpell(botAI, "feign death"))
        return false;

    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");
    return ai::pvp::IsControlCastLanding(bot, bot, enemies, FEIGN_DEATH_LANDING_MS);
}

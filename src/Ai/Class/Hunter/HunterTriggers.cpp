/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HunterTriggers.h"
#include "GenericSpellActions.h"
#include "GenericTriggers.h"
#include "Map.h"
#include "HunterActions.h"
#include "HunterPvpMove.h"
#include "HunterPvpGuide.h"
#include "HunterPvpVideo.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Pet.h"
#include "PetsAction.h"
#include "PvpBurst.h"
#include "PvpOffensiveDispel.h"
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
    {
        // v49 (PvP, not legacy): Viper halves the damage - back to Dragonhawk at 30% mana, not 60% (the guides only
        // use Viper "when about to run out of mana"; Viper Sting / Chimera Shot refill the rest).
        // v55 (Jess guide: Viper while running between fights below 80%): out of combat in a battleground with no
        // enemy near, Viper stays to 95% ("pvp viper between fights" put it up).
        uint8 backAt = (!botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot)) ? 30 : 60;
        if (ai::pvp::hunter::ViperRegenWindow(botAI))
            backAt = uint8(ai::pvp::hunter::VIPER_BETWEEN_FIGHTS_BACK_MANA);
        return AI_VALUE2(uint8, "mana", "self target") >= backAt;
    }

    return true;
}

bool HunterNoStingsActiveTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    bool const pvp = !botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot);
    // v55 (PvP): our Scorpid Sting stays only while its Chimera Shot disarm is still to come (spell 53359 has a 1 min
    // internal cooldown); once the disarm went out, Serpent Sting goes back on.
    bool const scorpidKept = target && botAI->HasAura("scorpid sting", target, false, true) &&
                             !(pvp && bot->HasSpellCooldown(ai::pvp::hunter::SPELL_CHIMERA_SCORPID_DISARM));
    if (!DebuffTrigger::IsActive() || !target || botAI->HasAura("serpent sting", target, false, true) ||
        scorpidKept || botAI->HasAura("viper sting", target, false, true))
        return false;

    // v48 (PvP, not legacy): a sting gone within 8 s of the cast was dispelled (Cleanse / Cure Poison); recasting it
    // at once only feeds the dispeller global cooldowns for ours (v47 bench: 5.5 Serpent Stings a match).
    if (!botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot))
    {
        time_t const castAt = AI_VALUE2(time_t, "last spell cast time", "serpent sting");
        if (castAt && time(nullptr) - castAt <= 8)
            return false;
    }

    return true;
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

    // v49 (arena, not legacy): no Serpent Sting spread over off-targets - a damage-over-time on them breaks our own
    // Wyvern Sting / Freezing Arrow / Scatter and keeps the CC finders (no-DoT rule) from picking them.
    if (!botAI->IsLegacyPvp() && bot->InArena() && target->IsPlayer() &&
        target != AI_VALUE(Unit*, "current target"))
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
        // v49 (PvP, not legacy): stop the channel once Volley is no longer allowed (an enemy player on the hunter...).
        if (!VolleyPvpAllowed(botAI, spell->m_targets.GetUnitTarget()))
            return true;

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

    // v54: healing / peeling first, strict buff list, random-pick odds (PvpOffensiveDispel.h); the action backs off.
    Unit* target = GetTarget();
    return target && target->IsPlayer() && !ai::pvp::OffensiveDispelHeld(botAI) &&
           ai::pvp::FindOffensiveDispelBuff(botAI, target, "tranquilizing shot");
}

bool TargetRemoveEnrageTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
        return TargetAuraDispelTrigger::IsActive();

    // v54 (PvP): only Death Wish, Enraged Regeneration, Bestial Wrath / The Beast Within, Berserker Rage (our team has a
    // fear); Enrage / Wrecking Crew procs and Bloodrage return with the next swing.
    Unit* target = GetTarget();
    return target && !ai::pvp::OffensiveDispelHeld(botAI) && ai::pvp::FindHighValueEnrage(bot, target);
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

    // v52 (not legacy): constant movement against any melee that can reach the hunter (HunterPvpMove.h).
    if (ai::pvp::hunter::move::Active(botAI))
        return ai::pvp::hunter::move::FindMoveThreat(botAI) != nullptr;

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

static bool MastersCallRound4(PlayerbotAI* botAI, Pet* pet);  // PvP round 4, below

bool MastersCallPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !KnowsReadySpell(botAI, "master's call"))
        return false;

    Pet* pet = bot->GetPet();
    if (!pet || !pet->IsAlive())
        return false;

    if (!bot->HasRootAura() && !bot->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED))
        return false;

    // PvP round 4: the pet must reach the hunter (40 yd, line of sight) and be able to act; a root is broken as soon as
    // an enemy player is around, a snare only with a melee on the hunter.
    if (!botAI->IsLegacyPvp())
        return MastersCallRound4(botAI, pet);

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
    if (!target || !target->IsPlayer() || !target->IsAlive())
        return false;

    // v49 (not legacy): on cooldown - the guides use Aimed Shot on cooldown for its damage as well; the healing
    // reduction only gated it before (v47 bench: 2.9 Aimed Shots in an ~80 s match, 8 s cooldown with the glyph).
    if (botAI->IsLegacyPvp() && ai::pvp::HasHealingReduction(target))
        return false;

    if (!botAI->IsLegacyPvp() && ai::pvp::IsPoorPvpTarget(bot, target, false))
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

// FeignDeathPvpTrigger::IsActive: see PvP round 4 below.

// ---- PvP round 4: pet control, defensives, trap chain, Feign Death tricks -------------------------------------------

namespace
{
constexpr float PET_PEEL_RANGE = 10.0f;            // melee this close to the hunter: the pet roots / stuns it
constexpr float PET_HEALER_RANGE = 40.0f;          // enemy healer the pet pressures while the kill target is untouchable
constexpr float PET_HEALER_PEEL_RANGE = 40.0f;     // v48: melee on our healer the pet / Scatter Shot peels
constexpr float HEALER_PEEL_HEALTH = 85.0f;        // v48: ... once that healer is below this (v52: was 60)
constexpr float SCATTER_HEALER_PEEL_HEALTH = 70.0f;  // v52: was 45 (the priest died with the hunter at 87%)
constexpr float PET_HEALER_GUARD_HEALTH = 70.0f;     // v54: the pet stays on the melee beating our healer below this
constexpr float MASTERS_CALL_PET_RANGE = 40.0f;
constexpr float MASTERS_CALL_ROOT_THREAT_RANGE = 30.0f;
constexpr float INTIMIDATION_PEEL_RANGE = 10.0f;
constexpr float KILL_WINDOW_HEALTH = 40.0f;        // kill target this low: trap the healer / stun the target
constexpr float DETERRENCE_TWO_MELEE_HEALTH = 50.0f;
constexpr float DETERRENCE_ONE_MELEE_HEALTH = 30.0f;
constexpr float READINESS_MELEE_RANGE = 8.0f;
constexpr int32 FEIGN_NUKE_MIN_CAST_MS = 2000;     // Chaos Bolt, Pyroblast, Soul Fire class cast bars
constexpr float FEIGN_NUKE_HEALTH = 60.0f;
constexpr float FEIGN_FOCUS_HEALTH = 30.0f;
constexpr uint8 FEIGN_FOCUS_ENEMIES = 2;
constexpr int32 FEIGN_STAND_UP_MS = 300;           // one AI tick after the apply interrupted the casts

bool Round4Pvp(PlayerbotAI* botAI) { return !botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(botAI->GetBot()); }

uint32 HunterSpellId(PlayerbotAI* botAI, std::string const& name)
{
    return botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
}

// The spell is known and on cooldown (an unknown spell is not "on cooldown").
bool KnownOnCooldown(PlayerbotAI* botAI, std::string const& name)
{
    uint32 const spellId = HunterSpellId(botAI, name);
    return spellId && botAI->GetBot()->HasSpellCooldown(spellId);
}

// The hunter's own pet, alive, able to act and not set to passive.
Pet* ActiveHunterPet(Player* bot)
{
    Pet* pet = bot->GetPet();
    if (!pet || !pet->IsAlive() || !pet->IsInWorld() || pet->getPetType() != HUNTER_PET ||
        pet->HasUnitState(UNIT_STATE_CONTROLLED) || pet->HasReactState(REACT_PASSIVE) || !pet->GetCharmInfo())
        return nullptr;

    return pet;
}

// `spellInfo` cast by `caster` reaches `target` now (melee-range spells use the melee reach).
bool PetSpellReaches(Unit* caster, Unit* target, SpellInfo const* spellInfo)
{
    float const maxRange = spellInfo->GetMaxRange(false);
    float const minRange = spellInfo->GetMinRange(false);
    bool const inRange = maxRange <= NOMINAL_MELEE_RANGE ? caster->IsWithinMeleeRange(target)
                                                         : caster->IsWithinDistInMap(target, maxRange);
    // Charge-type spells (boar Charge, 8 yd minimum) cannot be cast from melee.
    return inRange && (minRange <= 0.0f || !caster->IsWithinDistInMap(target, minRange)) &&
           caster->IsWithinLOSInMap(target);
}
}  // namespace

bool IntimidationTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
        return BuffTrigger::IsActive();

    // PvP: the next pet melee hit stuns its victim, so hold it until that victim is worth a 3 s stun.
    if (!KnowsReadySpell(botAI, "intimidation") || !BuffTrigger::IsActive())
        return false;

    Pet* pet = ActiveHunterPet(bot);
    Unit* victim = pet ? pet->GetVictim() : nullptr;
    if (!victim || !victim->IsAlive() || !victim->IsPlayer() || !pet->IsWithinMeleeRange(victim) ||
        ai::pvp::IsHardControlled(victim) || !ai::pvp::DrAllows(victim, DIMINISHING_CONTROLLED_STUN) ||
        ai::pvp::HasTeamBreakableControl(bot, victim))
        return false;

    bool const peel = (victim->GetVictim() == bot && bot->GetDistance(victim) <= INTIMIDATION_PEEL_RANGE) ||
                      victim == FindMeleeOnPressuredHealer(botAI, PET_HEALER_PEEL_RANGE, HEALER_PEEL_HEALTH);  // v48
    bool const casting = victim->IsNonMeleeSpellCast(false);
    bool const killWindow =
        victim == AI_VALUE(Unit*, "current target") && victim->GetHealthPct() < KILL_WINDOW_HEALTH;
    return peel || casting || killWindow;
}

Unit* FindHunterPetPeelTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!Round4Pvp(botAI))
        return nullptr;

    Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, PET_PEEL_RANGE);
    Player* player = melee ? melee->ToPlayer() : nullptr;
    if (!player || !PlayerbotAI::IsMelee(player, true) || ai::pvp::IsHardControlled(melee) ||
        ai::pvp::HasTeamBreakableControl(bot, melee) || !bot->IsValidAttackTarget(melee))
        // v48: else the melee beating our healer (v47 bench: the Disc priest died first, the hunter at 78%).
        return FindMeleeOnPressuredHealer(botAI, PET_HEALER_PEEL_RANGE, HEALER_PEEL_HEALTH);

    return melee;
}

Unit* FindMeleeOnPressuredHealer(PlayerbotAI* botAI, float range, float healthPct)
{
    Player* bot = botAI->GetBot();
    if (!Round4Pvp(botAI))
        return nullptr;

    for (Player* member : ai::pvp::GroupMembersInRange(bot, range, false))
    {
        if (!PlayerbotAI::IsHeal(member) || member->GetHealthPct() >= healthPct)
            continue;

        Unit* melee = ai::pvp::FindEnemyPlayerMeleeing(bot, member, range);
        Player* player = melee ? melee->ToPlayer() : nullptr;
        if (player && PlayerbotAI::IsMelee(player, true) && !ai::pvp::HasTeamBreakableControl(bot, melee) &&
            bot->IsValidAttackTarget(melee) && bot->IsWithinLOSInMap(melee))
            return melee;
    }

    return nullptr;
}

uint32 FindReadyPetControlSpell(Unit* unit, Unit* target)
{
    Pet* pet = unit ? unit->ToPet() : nullptr;
    if (!pet || !target || !pet->GetCharmInfo())
        return 0;

    for (auto const& [spellId, petSpell] : pet->m_spells)
    {
        if (petSpell.state == PETSPELL_REMOVED)
            continue;

        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        if (!info || info->IsPassive() || info->IsPositive() ||
            !(info->HasAura(SPELL_AURA_MOD_ROOT) || info->HasAura(SPELL_AURA_MOD_STUN)))
            continue;

        // Only the highest rank the pet knows (a lower rank keeps its own cooldown entry).
        uint32 const nextRank = sSpellMgr->GetNextSpellInChain(spellId);
        if (nextRank && pet->HasSpell(nextRank))
            continue;

        if (pet->HasSpellCooldown(spellId) || pet->GetCharmInfo()->GetGlobalCooldownMgr().HasGlobalCooldown(info) ||
            !ai::pvp::DrAllowsSpell(target, info))
            continue;

        // v51 (video notes: "I waited for cloak so I can web him"): hold the root / stun while the target is immune to
        // it - Cloak of Shadows (magic-school spells), Hand of Freedom (Tranquilizing Shot strips it first), Divine
        // Shield / Ice Block, or any other immunity the core reports.
        if (target->IsImmunedToSpell(info) || target->HasAura(1044 /*Hand of Freedom*/) ||
            ai::pvp::IsDamageImmuneTurtle(target) ||
            ((info->GetSchoolMask() & SPELL_SCHOOL_MASK_MAGIC) && target->HasAura(ai::pvp::SPELL_CLOAK_OF_SHADOWS)))
            continue;

        int32 const cost = info->CalcPowerCost(pet, info->GetSchoolMask());
        if (cost > 0 && int32(pet->GetPower(Powers(info->PowerType))) < cost)
            continue;

        return spellId;
    }

    return 0;
}

Unit* FindHunterPetPvpTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!Round4Pvp(botAI))
        return nullptr;

    Pet* pet = ActiveHunterPet(bot);
    if (!pet)
        return nullptr;

    // Peel: the melee on the hunter while the pet holds a root / stun for it.
    Unit* melee = FindHunterPetPeelTarget(botAI);
    if (melee && FindReadyPetControlSpell(pet, melee))
        return melee;

    // v54: our healer below 70% with a melee on it - the pet stays on that melee, so its root / stun and Intimidation
    // land the moment they are ready. v52 bench vs Holy Paladin + Arms: the warrior trained the Disc priest all match
    // while 60-90% of the pet's attacks went into the paladin (the pet only left it while a control was ready).
    if (Unit* healerMelee = FindMeleeOnPressuredHealer(botAI, PET_HEALER_PEEL_RANGE, PET_HEALER_GUARD_HEALTH))
        if (!ai::pvp::IsDamageImmuneTurtle(healerMelee) && !ai::pvp::IsPoorPvpTarget(bot, healerMelee, false))
            return healerMelee;

    // Pressure the kill target (without this the pet stays on its first victim until that one dies).
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (target && target->IsAlive() && target->IsInWorld() && target->GetMapId() == bot->GetMapId() &&
        bot->IsValidAttackTarget(target) && !ai::pvp::IsPoorPvpTarget(bot, target, false))
        return target;

    // Kill target held in our breakable CC or immune: the enemy healer.
    if (Unit* healer = FindEnemyPlayer(botAI, PET_HEALER_RANGE, [bot, target](Unit* unit)
                                       {
                                           Player* enemy = unit->ToPlayer();
                                           return enemy && unit != target && PlayerbotAI::IsHeal(enemy) &&
                                                  bot->IsValidAttackTarget(unit) &&
                                                  !ai::pvp::IsPoorPvpTarget(bot, unit, false);
                                       }))
        return healer;

    // v52: no healer to go to (Ret + DK...): any other enemy player not in our breakable CC - the pet must not keep
    // breaking our own Psychic Scream / trap on the kill target.
    return FindEnemyPlayer(botAI, PET_HEALER_RANGE, [bot, target](Unit* unit)
                           {
                               return unit != target && bot->IsValidAttackTarget(unit) &&
                                      !ai::pvp::IsPoorPvpTarget(bot, unit, false);
                           });
}

bool FeignDeathOlderThan(Player* bot, int32 minMs)
{
    for (AuraEffect const* effect : bot->GetAuraEffectsByType(SPELL_AURA_FEIGN_DEATH))
    {
        Aura const* aura = effect->GetBase();
        if (aura && !aura->IsPermanent() && aura->GetMaxDuration() - aura->GetDuration() >= minMs)
            return true;
    }

    return false;
}

bool HunterPetTargetPvpTrigger::IsActive()
{
    Unit* desired = FindHunterPetPvpTarget(botAI);
    Pet* pet = desired ? bot->GetPet() : nullptr;
    return pet && pet->GetVictim() != desired;
}

bool PetControlOnMeleePvpTrigger::IsActive()
{
    Pet* pet = ActiveHunterPet(bot);
    Unit* melee = pet ? FindHunterPetPeelTarget(botAI) : nullptr;
    if (!melee || pet->HasUnitState(UNIT_STATE_CASTING))
        return false;

    uint32 const spellId = FindReadyPetControlSpell(pet, melee);
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && PetSpellReaches(pet, melee, info);
}

Unit* FindScatterShotPeelTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!Round4Pvp(botAI) || !KnowsReadySpell(botAI, "scatter shot"))
        return nullptr;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(HunterSpellId(botAI, "scatter shot"));
    if (!info)
        return nullptr;

    float const range = info->GetMaxRange(false);

    // Disengage first; Scatter Shot when that is on cooldown / unknown or the hunter is rooted.
    if (!KnowsReadySpell(botAI, "disengage") || bot->HasRootAura())
    {
        Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, range);
        Player* player = melee ? melee->ToPlayer() : nullptr;
        if (player && PlayerbotAI::IsMelee(player, true) && !ai::pvp::IsHardControlled(melee) &&
            !ai::pvp::HasTeamBreakableControl(bot, melee) && ai::pvp::DrAllowsSpell(melee, info) &&
            bot->IsWithinLOSInMap(melee))
            return melee;
    }

    // v48: the melee player beating our healer below 45% (the v47 Disc priest died first, the hunter at 78%).
    Unit* healerMelee = FindMeleeOnPressuredHealer(botAI, range, SCATTER_HEALER_PEEL_HEALTH);
    if (healerMelee && ai::pvp::DrAllowsSpell(healerMelee, info))
        return healerMelee;

    return nullptr;
}

bool ScatterShotOnMeleePvpTrigger::IsActive() { return FindScatterShotPeelTarget(botAI) != nullptr; }

Unit* FindFreezingArrowHealerTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!Round4Pvp(botAI) || !KnowsReadySpell(botAI, "freezing arrow"))
        return nullptr;

    Unit* kill = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!kill || !kill->IsPlayer() || !kill->IsAlive() || kill->GetHealthPct() >= KILL_WINDOW_HEALTH)
        return nullptr;

    // Any damage breaks the trap: no damage over time on the healer, nobody of ours already controlling it.
    return FindEnemyPlayer(botAI, FREEZING_ARROW_RANGE, [bot, kill](Unit* unit)
                           {
                               Player* enemy = unit->ToPlayer();
                               return enemy && unit != kill && PlayerbotAI::IsHeal(enemy) &&
                                      !ai::pvp::IsHardControlled(unit) &&
                                      !ai::pvp::HasTeamBreakableControl(bot, unit) &&
                                      ai::pvp::DrAllows(unit, DIMINISHING_DISORIENT) &&
                                      !unit->HasAuraType(SPELL_AURA_PERIODIC_DAMAGE) &&
                                      !unit->HasAuraType(SPELL_AURA_PERIODIC_LEECH) &&
                                      !unit->HasAuraType(SPELL_AURA_PERIODIC_DAMAGE_PERCENT);
                           });
}

bool FreezingArrowOnHealerPvpTrigger::IsActive() { return FindFreezingArrowHealerTarget(botAI) != nullptr; }

bool DeterrencePvpTrigger::IsActive()
{
    if (!Round4Pvp(botAI) || bot->HasAura(ai::pvp::SPELL_DETERRENCE) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !KnowsReadySpell(botAI, "deterrence"))
        return false;

    uint8 const melee = ai::pvp::CountPlayerMeleeOn(bot);
    float const health = bot->GetHealthPct();
    if (melee >= 2 && health < DETERRENCE_TWO_MELEE_HEALTH)
        return true;

    if (melee < 1 || health >= DETERRENCE_ONE_MELEE_HEALTH)
        return false;

    // Critical with one melee: Disengage first while it is ready ("pvp critical disengage", above this node);
    // Deterrence once the melee re-closes inside 8 yd or Disengage is down - one of the two when one suffices. Under
    // 20% (or rooted) it goes up at once.
    if (!ai::pvp::FindEnemyPlayerOnBot(bot, READINESS_MELEE_RANGE))
        return false;

    return health < DETERRENCE_ONE_MELEE_HEALTH - 10.0f || bot->HasRootAura() || !KnowsReadySpell(botAI, "disengage");
}

bool ReadinessPvpDefensiveDue(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!Round4Pvp(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || !KnowsReadySpell(botAI, "readiness"))
        return false;

    if (!KnownOnCooldown(botAI, "deterrence") || !KnownOnCooldown(botAI, "disengage"))
        return false;

    return ai::pvp::FindEnemyPlayerOnBot(bot, READINESS_MELEE_RANGE) != nullptr;
}

bool FeignDeathStandUpPvpTrigger::IsActive()
{
    // Feign Death drops the bot out of combat, so this cannot rely on IsInPvpCombat.
    return !botAI->IsLegacyPvp() && (bot->InBattleground() || bot->InArena()) &&
           FeignDeathOlderThan(bot, FEIGN_STAND_UP_MS);
}

static bool MastersCallRound4(PlayerbotAI* botAI, Pet* pet)
{
    Player* bot = botAI->GetBot();
    if (pet->HasUnitState(UNIT_STATE_CONTROLLED) || !pet->IsWithinDistInMap(bot, MASTERS_CALL_PET_RANGE) ||
        !pet->IsWithinLOSInMap(bot))
        return false;

    if (bot->HasRootAura() &&
        FindEnemyPlayer(botAI, MASTERS_CALL_ROOT_THREAT_RANGE, [](Unit*) { return true; }) != nullptr)
        return true;

    return ai::pvp::FindEnemyPlayerOnBot(bot, MASTERS_CALL_THREAT_RANGE) != nullptr;
}

bool FeignDeathPvpTrigger::IsActive()
{
    // Feign Death makes every cast aimed at the hunter fail (the apply interrupts them): drop a polymorph / fear /
    // cyclone / hex as it lands.
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        bot->HasAuraType(SPELL_AURA_FEIGN_DEATH) || !KnowsReadySpell(botAI, "feign death"))
        return false;

    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");
    if (ai::pvp::IsControlCastLanding(bot, bot, enemies, FEIGN_DEATH_LANDING_MS))
        return true;

    if (botAI->IsLegacyPvp())
        return false;

    float const health = bot->GetHealthPct();

    // Round 4: a long nuke (Chaos Bolt, Pyroblast...) about to land on a hunter under 60%.
    if (health < FEIGN_NUKE_HEALTH)
    {
        for (ObjectGuid const& guid : enemies)
        {
            Unit* enemy = ObjectAccessor::GetUnit(*bot, guid);
            if (!enemy || !enemy->IsAlive())
                continue;

            Spell* spell = enemy->GetCurrentSpell(CURRENT_GENERIC_SPELL);
            if (spell && spell->getState() == SPELL_STATE_PREPARING && !spell->m_spellInfo->IsPositive() &&
                spell->m_targets.GetUnitTarget() == bot && spell->GetCastTime() >= FEIGN_NUKE_MIN_CAST_MS &&
                spell->GetCastTimeRemaining() <= FEIGN_DEATH_LANDING_MS && !bot->IsImmunedToSpell(spell->m_spellInfo))
                return true;
        }
    }

    // v51 (video notes: "Feign the Vampiric"): a Vampiric Touch / Unstable Affliction / Haunt cast landing on a hunter
    // under 70% (UA cannot be dispelled safely, VT feeds the priest).
    if (ai::pvp::hunter::DotCastLanding(bot, enemies))
        return true;

    // Round 4: focused by two or more enemy players at low health: drop their targeting / casts.
    return health < FEIGN_FOCUS_HEALTH && ai::pvp::CountEnemiesTargeting(bot, bot, enemies) >= FEIGN_FOCUS_ENEMIES;
}

// ---- v48 (arena telemetry v47: MM hunter + Disc priest vs Holy Paladin + Unholy DK) --------------------------------

namespace
{
constexpr float CHIMERA_MIN_RANGE = 5.0f;
constexpr float CHIMERA_MAX_RANGE = 35.0f;
constexpr time_t STING_STRIPPED_S = 8;  // Serpent Sting runs 15 s: gone within 8 s of the cast = dispelled

bool CastWithinSeconds(PlayerbotAI* botAI, std::string const& spell, time_t seconds)
{
    time_t const castAt = botAI->GetAiObjectContext()->GetValue<time_t>("last spell cast time", spell)->Get();
    return castAt && time(nullptr) - castAt <= seconds;
}

bool HasOwnSting(PlayerbotAI* botAI, Unit* target)
{
    return botAI->HasAura("serpent sting", target, false, true) || botAI->HasAura("viper sting", target, false, true) ||
           botAI->HasAura("scorpid sting", target, false, true);
}
}  // namespace

bool ChimeraShotPvpTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !KnowsReadySpell(botAI, "chimera shot"))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive() || !target->IsInWorld() || !bot->IsValidAttackTarget(target) ||
        ai::pvp::HasTeamBreakableControl(bot, target))
        return false;

    float const distance = bot->GetDistance(target);
    if (distance < CHIMERA_MIN_RANGE || distance > CHIMERA_MAX_RANGE)
        return false;

    uint32 const spellId = AI_VALUE2(uint32, "spell id", "chimera shot");
    if (!ai::pvp::HasPowerForSpell(bot, sSpellMgr->GetSpellInfo(spellId)))
        return false;

    // Chimera Shot refreshes the sting and adds its burst (Serpent: 40% of the sting's damage, Viper: mana, Scorpid:
    // disarm-like), so the sting goes first - unless it was just dispelled (waiting for it again starves Chimera).
    return HasOwnSting(botAI, target) || CastWithinSeconds(botAI, "serpent sting", STING_STRIPPED_S) ||
           !AI_VALUE2(uint32, "spell id", "serpent sting");
}

bool HunterPetGrowlOffTrigger::IsActive()
{
    Pet* pet = bot->GetPet();
    if (!pet || pet->getPetType() != HUNTER_PET)
        return false;

    bool growlOn = false;
    for (auto const& [spellId, petSpell] : pet->m_spells)
    {
        if (petSpell.state == PETSPELL_REMOVED || petSpell.active != ACT_ENABLED)
            continue;

        if (IsHunterPetGrowl(sSpellMgr->GetSpellInfo(spellId)))
        {
            growlOn = true;
            break;
        }
    }

    return growlOn && ShouldHunterPetGrowlBeOff(botAI);
}

// ---- v49: WotLK hunter PvP guides audit (Warcraft Tavern / Icy Veins MM + Survival) --------------------------------

namespace
{
constexpr float READINESS_BURST_RANGE = 41.0f;     // the kill target within shooting range (Hawk Eye included)
constexpr float READINESS_BURST_HEALTH = 50.0f;
constexpr float FLARE_CLOSE_RANGE = 10.0f;         // the stealthed player this close to the hunter / a member
constexpr float FLARE_MEMBER_RANGE = 40.0f;
constexpr float VOLLEY_PVP_THREAT_RANGE = 20.0f;
constexpr float VOLLEY_PVP_CLUSTER_RADIUS = 8.0f;
constexpr uint8 VOLLEY_PVP_MIN_PLAYERS = 3;

// The spell is known and on cooldown, or not known at all (nothing to reset).
bool SpentOrUnknown(PlayerbotAI* botAI, std::string const& name)
{
    uint32 const spellId = HunterSpellId(botAI, name);
    return !spellId || botAI->GetBot()->HasSpellCooldown(spellId);
}
}  // namespace

bool ReadinessPvpBurstDue(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!Round4Pvp(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || !KnowsReadySpell(botAI, "readiness"))
        return false;

    // Rapid Fire spent (and no longer running) plus every big shot the hunter knows; at least one of them known.
    if (!KnownOnCooldown(botAI, "rapid fire") || botAI->HasAura("rapid fire", bot))
        return false;

    if (!HunterSpellId(botAI, "chimera shot") && !HunterSpellId(botAI, "aimed shot"))
        return false;

    if (!SpentOrUnknown(botAI, "chimera shot") || !SpentOrUnknown(botAI, "aimed shot"))
        return false;

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* target = context->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsPlayer() || !target->IsAlive() || !target->IsInMap(bot) ||
        !bot->IsValidAttackTarget(target) || bot->GetDistance(target) > READINESS_BURST_RANGE ||
        !bot->IsWithinLOSInMap(target) || ai::pvp::IsPoorPvpTarget(bot, target, false))
        return false;

    if (target->GetHealthPct() < READINESS_BURST_HEALTH)
        return true;

    GuidVector const enemies = context->GetValue<GuidVector>("nearest enemy players")->Get();
    return !ai::pvp::FindFreeEnemyHealerFor(bot, target, enemies);
}

Unit* FindPvpFlareTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!Round4Pvp(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || !KnowsReadySpell(botAI, "flare"))
        return nullptr;

    // Only arenas and battlegrounds: the map's player list is small there.
    Map* map = bot->GetMap();
    if (!map || !(bot->InArena() || bot->InBattleground()))
        return nullptr;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(HunterSpellId(botAI, "flare"));
    if (!info)
        return nullptr;

    float const range = info->GetMaxRange(false, bot);
    std::vector<Player*> const members = ai::pvp::GroupMembersInRange(bot, FLARE_MEMBER_RANGE, true);

    Unit* best = nullptr;
    float bestDistance = range;
    for (auto& ref : map->GetPlayers())
    {
        Player* enemy = ref.GetSource();
        if (!enemy || enemy == bot || !enemy->IsAlive() || !enemy->IsInWorld() || enemy->IsGameMaster() ||
            !enemy->IsHostileTo(bot) || !(ai::pvp::IsStealthed(enemy) || enemy->HasInvisibilityAura()) ||
            bot->CanSeeOrDetect(enemy))
            continue;

        float const distance = bot->GetDistance(enemy);
        if (distance > bestDistance || !bot->IsWithinLOSInMap(enemy))
            continue;

        // A rogue / druid sneaking up on us: Flare where it walks (a stealthed player far from everybody is left
        // alone; the 20 s cooldown would be gone when it opens).
        bool close = false;
        for (Player* member : members)
        {
            if (member->GetDistance(enemy) <= FLARE_CLOSE_RANGE)
            {
                close = true;
                break;
            }
        }

        if (!close)
            continue;

        best = enemy;
        bestDistance = distance;
    }

    return best;
}

bool VolleyPvpAllowed(PlayerbotAI* botAI, Unit* target)
{
    Player* bot = botAI->GetBot();
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
        return true;

    // A 6 s channel rooted to the spot: never in an arena (bench v47: up to 2.4 Volleys a match).
    if (bot->InArena())
        return false;

    if (ai::pvp::FindEnemyPlayerOnBot(bot, VOLLEY_PVP_THREAT_RANGE))
        return false;

    AiObjectContext* context = botAI->GetAiObjectContext();
    if (!target)
        target = context->GetValue<Unit*>("current target")->Get();
    if (!target)
        return false;

    GuidVector const enemies = context->GetValue<GuidVector>("nearest enemy players")->Get();
    return ai::pvp::CountEnemyPlayersAround(bot, target, enemies, VOLLEY_PVP_CLUSTER_RADIUS) >= VOLLEY_PVP_MIN_PLAYERS;
}

// ---- v55: Jess 3.3.5 MM guide / beginner guide (guides/video-hunter-notes.md) ---------------------------------------

namespace
{
constexpr float RAPID_FIRE_OPENER_RANGE = 41.0f;  // 35 yd + Hawk Eye
}  // namespace

bool RapidFireTrigger::IsActive()
{
    if (!BoostTrigger::IsActive())
        return false;

    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
        return true;

    // "Rapid Fire before the very first shot": on the player kill target once the shots can land, never while still
    // running in (the 15 s would be gone) or into an immune / CC'd target.
    Unit* target = AI_VALUE(Unit*, "current target");
    return target && target->IsPlayer() && target->IsAlive() && target->IsInMap(bot) &&
           bot->GetDistance(target) <= RAPID_FIRE_OPENER_RANGE && bot->IsWithinLOSInMap(target) &&
           !ai::pvp::IsPoorPvpTargetFor(bot, target, false);
}

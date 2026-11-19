/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DKTriggers.h"
#include "GenericTriggers.h"
#include "Pet.h"
#include "Playerbots.h"
#include "PveInterrupt.h"
#include "PvpUtils.h"
#include "SharedDefines.h"
#include "SpellAuraEffects.h"
#include <algorithm>
#include <mutex>
#include <string>
#include <unordered_map>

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

    // Harmful magic casts aimed at the DK; "heavy" = from a boss or an elite of the DK's level or above (PvE).
    bool magicCast = false;
    bool heavyCast = false;
    GuidVector const attackers = AI_VALUE(GuidVector, "attackers");
    for (ObjectGuid const& guid : attackers)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;

        Spell* spell = ai::pvp::GetHarmfulCastAt(unit, bot);
        if (!spell || !(spell->m_spellInfo->GetSchoolMask() & SPELL_SCHOOL_MASK_MAGIC))
            continue;

        magicCast = true;
        if (Creature* creature = unit->ToCreature())
            if (creature->IsDungeonBoss() || creature->isWorldBoss() ||
                (creature->isElite() && creature->GetLevel() >= bot->GetLevel()))
                heavyCast = true;
    }

    uint8 magicDots = 0;
    for (AuraEffect const* effect : bot->GetAuraEffectsByType(SPELL_AURA_PERIODIC_DAMAGE))
        if (effect->GetSpellInfo()->GetSchoolMask() & SPELL_SCHOOL_MASK_MAGIC)
            ++magicDots;

    if (ai::pvp::IsInPvpCombat(bot))
        return magicCast || magicDots >= ANTI_MAGIC_SHELL_MAGIC_DOTS;

    // PvE (was: only below medium health): a boss / elite nuke at the DK at any health; trash casts and two magic
    // DoTs once the DK is hurt; three magic DoTs always.
    bool const hurt = AI_VALUE2(uint8, "health", "self target") <= sPlayerbotAIConfig.MediumHealth;
    return heavyCast || magicDots >= ANTI_MAGIC_SHELL_MAGIC_DOTS || (hurt && (magicCast || magicDots >= 2));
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

// ---- PvP round 4: the ghoul sits on the enemy healer and holds Gnaw for the heal that matters ------------------------

namespace
{
constexpr float GNAW_HEAL_LOW_HEALTH = 50.0f;      // heal target / lowest enemy player under this: Gnaw the heal
constexpr uint32 GNAW_IDLE_FALLBACK_MS = 20000;    // Gnaw ready this long: any cast on the ghoul's victim will do
constexpr float GHOUL_HEALER_RANGE = 40.0f;        // enemy healer within this of the DK: the ghoul goes there

std::mutex g_gnawLock;
std::unordered_map<uint64, uint32> g_gnawReadySinceMs;  // raw ghoul guid -> getMSTime() Gnaw was first seen ready

bool Round4Pvp(PlayerbotAI* botAI) { return !botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(botAI->GetBot()); }

// How long the ghoul's Gnaw has been ready (0 on the first sighting); `ready` false forgets it.
uint32 GnawReadyForMs(Creature* ghoul, bool ready)
{
    std::lock_guard<std::mutex> lock(g_gnawLock);
    uint64 const key = ghoul->GetGUID().GetRawValue();
    if (!ready)
    {
        g_gnawReadySinceMs.erase(key);
        return 0;
    }

    uint32 const now = getMSTime();
    auto const [it, inserted] = g_gnawReadySinceMs.emplace(key, now);
    return inserted ? 0 : getMSTimeDiff(it->second, now);
}

// `caster` is casting or channelling a heal; `healed` gets its target (the caster for self heals).
bool IsCastingHeal(Unit* caster, Unit*& healed)
{
    if (Spell* spell = caster->GetCurrentSpell(CURRENT_GENERIC_SPELL))
    {
        SpellInfo const* info = spell->m_spellInfo;
        if (info->IsPositive() && (info->HasEffect(SPELL_EFFECT_HEAL) || info->HasEffect(SPELL_EFFECT_HEAL_PCT) ||
                                   info->HasAura(SPELL_AURA_PERIODIC_HEAL)))
        {
            healed = spell->m_targets.GetUnitTarget() ? spell->m_targets.GetUnitTarget() : caster;
            return true;
        }
    }

    // Channels of a healer (Penance, Tranquility, Divine Hymn): the healing comes from triggered spells.
    if (Spell* channel = caster->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
    {
        Player* player = caster->ToPlayer();
        if (channel->m_spellInfo->IsPositive() || (player && PlayerbotAI::IsHeal(player)))
        {
            healed = channel->m_targets.GetUnitTarget() ? channel->m_targets.GetUnitTarget() : caster;
            return true;
        }
    }

    return false;
}

float LowestEnemyPlayerHealth(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    float lowest = 100.0f;
    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get())
    {
        Unit* enemy = ObjectAccessor::GetUnit(*bot, guid);
        if (enemy && enemy->IsAlive() && enemy->IsPlayer())
            lowest = std::min(lowest, enemy->GetHealthPct());
    }

    return lowest;
}

// PvP: is Gnaw on `target` (in the ghoul's reach, not stunned) worth its 1 min cooldown now?
bool GnawWorthItPvp(PlayerbotAI* botAI, Unit* target, uint32 readyFor)
{
    Player* bot = botAI->GetBot();
    if (!target->IsPlayer() || !ai::pvp::DrAllows(target, DIMINISHING_CONTROLLED_STUN) ||
        ai::pvp::HasTeamBreakableControl(bot, target))
        return false;

    Unit* healed = nullptr;
    if (IsCastingHeal(target, healed) &&
        ((healed && healed->GetHealthPct() < GNAW_HEAL_LOW_HEALTH) ||
         LowestEnemyPlayerHealth(botAI) < GNAW_HEAL_LOW_HEALTH))
        return true;

    // Kill window on the DK's own target (the pre-round-4 PvP rule).
    if (target == botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() &&
        target->GetHealthPct() < GNAW_KILL_WINDOW_HEALTH)
        return true;

    // Fallback: Gnaw idle for 20 s+ -> interrupt whatever the victim casts.
    return readyFor >= GNAW_IDLE_FALLBACK_MS && target->IsNonMeleeSpellCast(false);
}
}  // namespace

Creature* FindPvpGhoul(Player* bot)
{
    // Permanent ghoul (Master of Ghouls) or the 1 min Raise Dead ghoul (a guardian): whichever minion knows Gnaw.
    Guardian* ghoul = bot->GetGuardianPet();
    if (!ghoul || !ghoul->IsAlive() || !ghoul->IsInWorld() || !ghoul->HasSpell(SPELL_GHOUL_GNAW))
        return nullptr;

    return ghoul;
}

Unit* FindGhoulPvpTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!Round4Pvp(botAI))
        return nullptr;

    Creature* ghoul = FindPvpGhoul(bot);
    if (!ghoul || !ghoul->AI() || ghoul->HasUnitState(UNIT_STATE_CONTROLLED) || ghoul->HasReactState(REACT_PASSIVE))
        return nullptr;

    // The enemy healer closest to the ghoul (within 40 yd of the DK) that it can hurt.
    Unit* healer = nullptr;
    float healerDistance = 0.0f;
    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get())
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsInWorld() || enemy->GetMapId() != bot->GetMapId() ||
            !PlayerbotAI::IsHeal(enemy) || bot->GetDistance(enemy) > GHOUL_HEALER_RANGE ||
            !bot->IsValidAttackTarget(enemy) || ai::pvp::IsPoorPvpTarget(bot, enemy, false))
            continue;

        float const distance = ghoul->GetDistance(enemy);
        if (!healer || distance < healerDistance)
        {
            healer = enemy;
            healerDistance = distance;
        }
    }

    if (healer)
        return healer;

    // No healer to sit on: the DK's kill target (the ghoul otherwise stays on its first victim until it dies).
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (target && target->IsAlive() && target->IsInWorld() && target->GetMapId() == bot->GetMapId() &&
        bot->IsValidAttackTarget(target) && !ai::pvp::IsPoorPvpTarget(bot, target, false))
        return target;

    return nullptr;
}

bool GhoulTargetPvpTrigger::IsActive()
{
    Unit* desired = FindGhoulPvpTarget(botAI);
    Creature* ghoul = desired ? FindPvpGhoul(bot) : nullptr;
    return ghoul && ghoul->GetVictim() != desired;
}

Unit* FindGnawTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    bool const round4 = Round4Pvp(botAI);
    Creature* pet = round4 ? FindPvpGhoul(bot) : bot->GetPet();
    if (!pet || !pet->IsAlive() || !pet->HasSpell(SPELL_GHOUL_GNAW))
        return nullptr;

    if (pet->HasSpellCooldown(SPELL_GHOUL_GNAW))
    {
        if (round4)
            GnawReadyForMs(pet, false);
        return nullptr;
    }

    // Round 4: how long Gnaw has been ready (for the 20 s idle fallback), tracked wherever the ghoul is.
    uint32 const readyFor = round4 ? GnawReadyForMs(pet, true) : 0;

    if (pet->HasUnitState(UNIT_STATE_CONTROLLED))
        return nullptr;

    Unit* target = pet->GetVictim();
    if (!target)
        target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();

    if (!target || !target->IsAlive() || !pet->IsWithinMeleeRange(target) || target->HasAuraType(SPELL_AURA_MOD_STUN))
        return nullptr;

    // PvP round 4: held for a heal while someone is low, the kill window, or any cast after 20 s idle.
    if (round4)
        return GnawWorthItPvp(botAI, target, readyFor) ? target : nullptr;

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

    if (bot->GetSpellCooldownDelay(spellId) >= 2000)
        return true;

    // PvP round 3: a Death and Decay held back (DeathAndDecayWorthIt) counts as on cooldown, or the Unholy rotation
    // gated on "death and decay cooldown" (Scourge Strike, disease refresh) would never run.
    return !botAI->IsLegacyPvp() && !DeathAndDecayWorthIt(botAI);
}

namespace
{
constexpr float CHAINS_OF_ICE_RANGE = 20.0f;
constexpr float HUNGERING_COLD_RADIUS = 10.0f;
constexpr uint8 HUNGERING_COLD_MIN_PLAYERS = 2;
constexpr float DEATHCHILL_KILL_WINDOW_HEALTH = 40.0f;
constexpr float ANTI_MAGIC_ZONE_RADIUS = 8.0f;  // the zone sits on the DK; keep the partner well inside it
constexpr float ANTI_MAGIC_ZONE_PARTNER_HEALTH = 50.0f;
constexpr uint8 ANTI_MAGIC_ZONE_MAGIC_DOTS = 2;

// The current target when it is a living enemy player.
Unit* GetPlayerKillTarget(PlayerbotAI* botAI)
{
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    return target && target->IsPlayer() && target->IsAlive() ? target : nullptr;
}
}  // namespace

bool KillingMachineProcTrigger::IsActive()
{
    return ai::pvp::IsInPvpCombat(bot) && botAI->HasAura("killing machine", bot, false, false, -1, true);
}

bool ChainsOfIceKillTargetTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* target = GetPlayerKillTarget(botAI);
    if (!target || bot->IsWithinMeleeRange(target) || bot->GetDistance(target) > CHAINS_OF_ICE_RANGE)
        return false;

    // Only a moving target: a standing caster is simply walked up to.
    return target->isMoving() && !botAI->IsMovementImpaired(target) && !target->HasAuraType(SPELL_AURA_MOD_STUN);
}

bool HungeringColdPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !bot->IsInCombat())
        return false;

    uint8 players = 0;
    for (Unit* attacker : bot->getAttackers())
    {
        if (attacker && attacker->IsPlayer() && attacker->IsAlive() &&
            bot->GetDistance(attacker) <= HUNGERING_COLD_RADIUS && !attacker->HasAuraType(SPELL_AURA_MOD_STUN))
            ++players;
    }

    return players >= HUNGERING_COLD_MIN_PLAYERS;
}

bool DeathchillKillWindowTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->HasAura("deathchill", bot) ||
        botAI->HasAura("killing machine", bot, false, false, -1, true))
        return false;

    Unit* target = GetPlayerKillTarget(botAI);
    return target && target->GetHealthPct() < DEATHCHILL_KILL_WINDOW_HEALTH && bot->IsWithinMeleeRange(target);
}

bool AntiMagicZoneOnPartyTrigger::IsActive()
{
    Group* group = bot->GetGroup();
    if (!group || !ai::pvp::IsInPvpCombat(bot) || !bot->IsInCombat())
        return false;

    GuidVector const enemies = AI_VALUE(GuidVector, "possible targets");
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !member->IsInMap(bot) ||
            member->GetHealthPct() >= ANTI_MAGIC_ZONE_PARTNER_HEALTH ||
            bot->GetExactDist2d(member) > ANTI_MAGIC_ZONE_RADIUS || botAI->HasAura("anti-magic zone", member))
            continue;

        if (ai::pvp::CountMagicPeriodicDamage(member) >= ANTI_MAGIC_ZONE_MAGIC_DOTS)
            return true;

        for (ObjectGuid const& guid : enemies)
        {
            Unit* enemy = botAI->GetUnit(guid);
            if (!enemy || !enemy->IsAlive())
                continue;

            if (Spell* spell = ai::pvp::GetHarmfulCastAt(enemy, member))
                if (spell->m_spellInfo->GetSchoolMask() & SPELL_SCHOOL_MASK_MAGIC)
                    return true;
        }
    }

    return false;
}

// ---- PvP round 2 ----------------------------------------------------------------------------------------------------

namespace
{
constexpr float DK_PULL_RANGE = 30.0f;  // Death Grip and Strangulate
constexpr float DEATH_COIL_RANGE = 30.0f;
constexpr uint32 DEATH_COIL_KITED_RUNIC_POWER = 400;  // stored x10

// Known, off cooldown and affordable (runic power; runes are left to the core's cast check).
bool IsDkSpellReady(PlayerbotAI* botAI, std::string const& name)
{
    Player* bot = botAI->GetBot();
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    if (!spellId || !bot->HasSpell(spellId) || bot->HasSpellCooldown(spellId))
        return false;

    return ai::pvp::HasPowerForSpell(bot, sSpellMgr->GetSpellInfo(spellId));
}

// The player kill target is casting something an interrupt stops.
bool IsCastingInterruptible(Unit* target)
{
    for (CurrentSpellTypes type : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
    {
        Spell* spell = target->GetCurrentSpell(type);
        if (spell && (spell->m_spellInfo->InterruptFlags & SPELL_INTERRUPT_FLAG_INTERRUPT) &&
            spell->m_spellInfo->PreventionType == SPELL_PREVENTION_TYPE_SILENCE)
            return true;
    }

    return false;
}
}  // namespace

bool MindFreezePvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    Unit* target = GetPlayerKillTarget(botAI);
    return target && bot->IsWithinMeleeRange(target) && botAI->IsInterruptableSpellCasting(target, "mind freeze") &&
           IsDkSpellReady(botAI, "mind freeze");
}

bool DeathGripInterruptPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    Unit* target = GetPlayerKillTarget(botAI);
    if (!target || !IsCastingInterruptible(target) || bot->GetDistance(target) > DK_PULL_RANGE ||
        !bot->IsWithinLOSInMap(target))
        return false;

    // Mind Freeze first when it can reach and is up.
    if (bot->IsWithinMeleeRange(target) && IsDkSpellReady(botAI, "mind freeze"))
        return false;

    return IsDkSpellReady(botAI, "death grip") || IsDkSpellReady(botAI, "strangulate");
}

bool DeathCoilKitedPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->GetPower(POWER_RUNIC_POWER) < DEATH_COIL_KITED_RUNIC_POWER ||
        botAI->HasAura("lichborne", bot))
        return false;

    // Runic power is pooled for the Gargoyle while it is ready.
    uint32 gargoyleId = AI_VALUE2(uint32, "spell id", "summon gargoyle");
    if (gargoyleId && bot->HasSpell(gargoyleId) && !bot->HasSpellCooldown(gargoyleId))
        return false;

    Unit* target = GetPlayerKillTarget(botAI);
    return target && !bot->IsWithinMeleeRange(target) && bot->GetDistance(target) <= DEATH_COIL_RANGE &&
           bot->IsWithinLOSInMap(target) && IsDkSpellReady(botAI, "death coil");
}

// ---- PvP round 3 -------------------------------------------------------------------------------------------------

namespace
{
constexpr float DEATH_AND_DECAY_PVP_RADIUS = 10.0f;
constexpr uint8 DEATH_AND_DECAY_PVP_MIN_PLAYERS = 2;
}  // namespace

bool DeathAndDecayWorthIt(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot))
        return true;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsAlive())
        return false;

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    return ai::pvp::CountEnemyPlayersAround(bot, target, enemies, DEATH_AND_DECAY_PVP_RADIUS) >=
           DEATH_AND_DECAY_PVP_MIN_PLAYERS;
}

bool PvpScourgeStrikeTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsPlayer() || !target->IsAlive() || !bot->IsWithinMeleeRange(target))
        return false;

    uint32 const spellId = AI_VALUE2(uint32, "spell id", "scourge strike");
    if (!spellId || !bot->HasSpell(spellId) || bot->HasSpellCooldown(spellId))
        return false;

    // Diseases first: "dd cd and icy touch / plague strike 3s" (ACTION_HIGH + 1 / + 2) keep them up.
    if (!botAI->HasAura("frost fever", target, false, true) || !botAI->HasAura("blood plague", target, false, true))
        return false;

    return ai::pvp::HasRunesFor(bot, sSpellMgr->GetSpellInfo(spellId));
}

// ---- Interrupts for PvE and PvP -------------------------------------------------------------------------------------
// The stock "mind freeze" trigger looks at the current target only and "strangulate" was in no strategy: a DK never
// silenced a caster it was not hitting (PvE adds, a healing mob) and used Strangulate only on the PvP kill-target path.

Unit* FindDkInterruptTarget(PlayerbotAI* botAI, std::string const& spell)
{
    Player* bot = botAI->GetBot();
    if ((!bot->IsInCombat() && !ai::pvp::IsInPvpCombat(bot)) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !IsDkSpellReady(botAI, spell))
        return nullptr;

    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!info)
        return nullptr;

    float const range = info->GetMaxRange(false, bot);
    bool const melee = range <= NOMINAL_MELEE_RANGE + 0.5f;  // Mind Freeze: combat range (5 yd)

    auto stops = [&](Unit* unit) -> bool
    {
        if (!unit || !unit->IsAlive() || !unit->IsInWorld() || !unit->IsInMap(bot) || !bot->IsValidAttackTarget(unit))
            return false;

        if (melee ? !bot->IsWithinMeleeRange(unit)
                  : (bot->GetDistance(unit) > range || !bot->IsWithinLOSInMap(unit)))
            return false;

        return IsCastingInterruptible(unit) && !unit->IsImmunedToSpell(info) &&
               botAI->IsInterruptableSpellCasting(unit, spell);
    };

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    // PvE: a listed dangerous cast is answered by one bot only (shared claim, see PveInterrupt.h).
    if (stops(target) && ai::pve::ClaimCurrentTarget(botAI, target, spell))
        return target;

    GuidVector const attackers = botAI->GetAiObjectContext()->GetValue<GuidVector>("attackers")->Get();
    for (ObjectGuid const& guid : attackers)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (unit != target && stops(unit) && ai::pve::ClaimCurrentTarget(botAI, unit, spell))
            return unit;
    }

    return nullptr;
}

bool DkInterruptTrigger::IsActive()
{
    Unit* target = FindDkInterruptTarget(botAI, interruptSpell);
    if (!target)
        return false;

    // Strangulate (2 min) only when Mind Freeze (10 s) cannot answer the same cast.
    return interruptSpell != "strangulate" || !bot->IsWithinMeleeRange(target) || !IsDkSpellReady(botAI, "mind freeze");
}

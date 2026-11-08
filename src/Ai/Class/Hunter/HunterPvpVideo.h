/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HUNTERPVPVIDEO_H
#define PLAYERBOTS_HUNTERPVPVIDEO_H

#include <algorithm>
#include <mutex>
#include <unordered_map>

#include "HunterPvpCc.h"
#include "Map.h"
#include "Pet.h"
#include "PvpBurst.h"
#include "PvpOffensiveDispel.h"
#include "PvpTrinketHold.h"

// ---- Hunter PvP v51: techniques from the PvP videos (guides/video-hunter-notes.md) ----------------------------------
// Every trigger here needs PvP combat and is never active for legacy bots (ai::pvp::hunter::Active).
//  - Silencing Shot on the key cast of any enemy player / pet in range (control at us, a heal on a low enemy, a 2 s+
//    nuke at us), not only the current target; Readiness for a second Silencing Shot when the first is spent and
//    another critical cast starts.
//  - Pre-emptive Deterrence (facing the threat): an enemy melee with a burst cooldown up on the hunter, a rogue in
//    Shadowstep range of a low hunter, a stealthed rogue / cat about to open, a 2 s+ nuke landing that Feign Death
//    cannot take, or the Horror / Death Coil due as our silence on a warlock runs out.
//  - Anti-melee: Readiness re-arms Scatter Shot and Freezing Arrow once the melee on the hunter has spent its PvP
//    trinket; Snake Trap at the feet with a melee on the hunter while our kill target is in Kill Shot range.
//  - Pet: Tranquilizing Shot strips Hand of Freedom off the melee the pet must root; Roar of Sacrifice on the member a
//    melee is beating; a low pet under enemy player attacks is pulled back (passive + follow) until Mend Pet restores it.
namespace ai::pvp::hunter
{
constexpr uint32 SPELL_SILENCING_SHOT = 34490;  // also the 3 s silence aura it applies
constexpr uint32 SPELL_DEATH_COIL_R1 = 6789;
constexpr uint32 SPELL_SHADOWSTEP = 36554;
constexpr uint32 SPELL_HAND_OF_FREEDOM = 1044;
constexpr uint32 SPELL_ROAR_OF_SACRIFICE = 53480;
constexpr int32 KEY_CAST_LONG_MS = 2000;            // Pyroblast / Chaos Bolt / Soul Fire class cast bars
constexpr int32 KEY_CAST_URGENT_MS = 800;           // a critical cast this close to landing skips the anti-fake wait
constexpr int32 SILENCE_RESET_MIN_LEFT_MS = 500;    // Readiness + Silencing Shot still beat the cast bar
constexpr float KEY_HEAL_CRITICAL_PCT = 35.0f;
constexpr float KEY_HEAL_LOW_PCT = 70.0f;
constexpr float KEY_NUKE_CRITICAL_PCT = 50.0f;
constexpr float DETER_BURST_RANGE = 10.0f;
constexpr float DETER_BURST_HEALTH = 80.0f;
constexpr float DETER_SHADOWSTEP_RANGE = 25.0f;
constexpr float DETER_SHADOWSTEP_HEALTH = 45.0f;
constexpr float DETER_STEALTH_RANGE = 6.0f;
constexpr int32 DETER_NUKE_LANDING_MS = 700;
constexpr float DETER_NUKE_HEALTH = 70.0f;
constexpr float DETER_COIL_RANGE = 30.0f;
constexpr int32 DETER_SILENCE_ENDING_MS = 700;
constexpr float RETRAP_MELEE_RANGE = 10.0f;
constexpr float EXECUTE_HEALTH = 20.0f;             // Kill Shot range
constexpr float EXECUTE_RANGE = 41.0f;
constexpr float FREEDOM_HEALER_PEEL_HEALTH = 70.0f;
constexpr float ROAR_RANGE = 40.0f;
constexpr float ROAR_HEALTH = 65.0f;
constexpr float PET_RECALL_HEALTH = 35.0f;      // v55: was 25 (Jess guide: heal the pet and pull it back when it is hit)
constexpr float PET_RELEASE_HEALTH = 60.0f;
constexpr int32 FEIGN_DOT_LANDING_MS = 600;
constexpr float FEIGN_DOT_HEALTH = 70.0f;

inline bool InPvp(PlayerbotAI* botAI) { return !botAI->IsLegacyPvp() && IsInPvpCombat(botAI->GetBot()); }

// `unit` is the bot, a member of its group / raid, or a pet / totem of one of them.
inline bool IsOurSide(Player* bot, Unit* unit)
{
    Player* owner = unit ? unit->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
    return owner && (owner == bot || bot->IsInSameRaidWith(owner));
}

inline bool IsHealSpell(SpellInfo const* info)
{
    return info && info->IsPositive() &&
           (info->HasEffect(SPELL_EFFECT_HEAL) || info->HasEffect(SPELL_EFFECT_HEAL_PCT) ||
            info->HasAura(SPELL_AURA_PERIODIC_HEAL));
}

// Enemy melee burst cooldowns worth a pre-emptive Deterrence: Shadow Dance, Shadowstep (damage buff), Killing Spree,
// Adrenaline Rush, Bladestorm, Recklessness, Death Wish, Berserk, Avenging Wrath, Hysteria.
inline bool HasMeleeBurst(Unit* unit)
{
    for (uint32 spellId : {51713u, 36563u, 51690u, 13750u, 46924u, 1719u, 12292u, 50334u, 31884u, 49016u})
        if (unit->HasAura(spellId))
            return true;

    return false;
}

// Vampiric Touch, Unstable Affliction, Haunt (any rank).
inline bool IsKeyDotCast(SpellInfo const* info)
{
    uint32 const first = info ? sSpellMgr->GetFirstSpellInChain(info->Id) : 0;
    return first == 34914 || first == 30108 || first == 48181;
}

struct KeyCast
{
    Unit* caster = nullptr;
    uint8 score = 0;  // 3 critical, 2 important, 1 worth it
    int32 remainingMs = 0;
};

// The most important interruptible cast of an enemy player (or its pet: Seduction) Silencing Shot can stop now:
//  3 - control at us; a heal on an enemy under 35% (or our kill target under 50%); a 2 s+ nuke at a member under 50%;
//  2 - a heal on an enemy under 70%; a 2 s+ nuke at us;
//  1 - any other heal.
// `needReady`: Silencing Shot must be off cooldown (false: the Readiness reset asks). Fake casts are waited out
// (ai::pvp::InterruptTimingAllows) unless a critical cast is about to land.
inline KeyCast FindKeyCast(PlayerbotAI* botAI, bool needReady, uint8 minScore)
{
    KeyCast best;
    if (!Active(botAI) || (needReady ? !Ready(botAI, "silencing shot") : !Knows(botAI, "silencing shot")))
        return best;

    Player* bot = botAI->GetBot();
    AiObjectContext* context = botAI->GetAiObjectContext();
    SpellInfo const* silence = sSpellMgr->GetSpellInfo(context->GetValue<uint32>("spell id", "silencing shot")->Get());
    if (!silence)
        return best;

    float const range = silence->GetMaxRange(false, bot);
    Unit* kill = context->GetValue<Unit*>("current target")->Get();

    auto consider = [&](Unit* caster)
    {
        if (!caster || !caster->IsAlive() || !caster->IsInWorld() || !caster->IsInMap(bot) ||
            bot->GetDistance(caster) > range || !bot->IsValidAttackTarget(caster) || IsCastLockedOut(caster) ||
            caster->IsImmunedToSpell(silence) || IsImmuneToBotDamage(caster, false) || !bot->IsWithinLOSInMap(caster))
            return;

        Spell* spell = caster->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!spell || spell->getState() != SPELL_STATE_PREPARING)
            spell = caster->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        if (!spell)
            return;

        SpellInfo const* info = spell->m_spellInfo;
        if (!info || (info->PreventionType != SPELL_PREVENTION_TYPE_SILENCE &&
                      !(info->InterruptFlags & SPELL_INTERRUPT_FLAG_INTERRUPT)))
            return;

        Unit* target = spell->m_targets.GetUnitTarget();
        if (!target)
            target = caster;

        uint8 score = 0;
        if (!info->IsPositive() && IsLossOfControlSpell(info) && IsOurSide(bot, target))
            score = 3;
        else if (IsHealSpell(info) && !IsOurSide(bot, target))
        {
            float const pct = target->GetHealthPct();
            if (pct < KEY_HEAL_CRITICAL_PCT || (target == kill && pct < KEY_NUKE_CRITICAL_PCT))
                score = 3;
            else
                score = pct < KEY_HEAL_LOW_PCT ? 2 : 1;
        }
        else if (!info->IsPositive() && IsOurSide(bot, target) && spell->GetCastTime() >= KEY_CAST_LONG_MS)
            score = target->GetHealthPct() < KEY_NUKE_CRITICAL_PCT && target != bot ? 3 : 2;
        // v55 (Jess guide: "no VT on target, no SP damage"): Vampiric Touch / Unstable Affliction / Haunt at us.
        else if (!info->IsPositive() && IsOurSide(bot, target) && IsKeyDotCast(info))
            score = 2;

        if (score < minScore || score < best.score)
            return;

        int32 const remaining = std::max<int32>(0, spell->GetCastTimeRemaining());
        if (!InterruptTimingAllows(caster) && !(score >= 3 && remaining <= KEY_CAST_URGENT_MS))
            return;

        if (score > best.score || remaining < best.remainingMs)
        {
            best.caster = caster;
            best.score = score;
            best.remainingMs = remaining;
        }
    };

    for (ObjectGuid const& guid : context->GetValue<GuidVector>("nearest enemy players")->Get())
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (!enemy || !enemy->IsHostileTo(bot))
            continue;

        consider(enemy);
        consider(enemy->GetPet());
    }

    return best;
}

// Readiness for a second Silencing Shot: the first is spent and a critical cast (score 3) runs long enough.
inline bool ReadinessSilenceDue(PlayerbotAI* botAI)
{
    if (!Active(botAI) || !Ready(botAI, "readiness") || !Knows(botAI, "silencing shot") ||
        Ready(botAI, "silencing shot"))
        return false;

    KeyCast const cast = FindKeyCast(botAI, false, 3);
    return cast.caster && cast.remainingMs >= SILENCE_RESET_MIN_LEFT_MS;
}

// Readiness re-arms Scatter Shot + Freezing Arrow (trap) on the melee player on the hunter once it spent its PvP
// trinket (it broke / trinketed our last trap) and both diminishing returns still allow them.
inline bool ReadinessRetrapDue(PlayerbotAI* botAI)
{
    if (!Active(botAI) || !Ready(botAI, "readiness") || !Knows(botAI, "scatter shot") || Ready(botAI, "scatter shot"))
        return false;

    char const* freeze = Knows(botAI, "freezing arrow") ? "freezing arrow" : "freezing trap";
    if (!Knows(botAI, freeze) || Ready(botAI, freeze))
        return false;

    Player* bot = botAI->GetBot();
    Unit* unit = MeleeOnHunter(bot, RETRAP_MELEE_RANGE);
    Player* melee = unit ? unit->ToPlayer() : nullptr;
    return melee && !IsHardControlled(melee) && !PvpTrinketReady(melee) && DrAllows(melee, DIMINISHING_SCATTER_SHOT) &&
           DrAllows(melee, DIMINISHING_DISORIENT);
}

// The threat a pre-emptive Deterrence answers (the action faces it: Deterrence deflects / parries what is in front),
// or nullptr. Never while Deterrence is up, feigning or controlled.
inline Unit* FindDeterrencePreemptThreat(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!Active(botAI) || !Ready(botAI, "deterrence") || bot->HasAura(SPELL_DETERRENCE) ||
        bot->HasAuraType(SPELL_AURA_FEIGN_DEATH))
        return nullptr;

    float const health = bot->GetHealthPct();
    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    for (ObjectGuid const& guid : enemies)
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsInMap(bot) || !enemy->IsHostileTo(bot))
            continue;

        float const distance = bot->GetDistance(enemy);

        // A melee with a burst cooldown up beating on the hunter.
        if (PlayerbotAI::IsMelee(enemy, true) && distance <= DETER_BURST_RANGE && IsTargeting(enemy, bot) &&
            health < DETER_BURST_HEALTH && HasMeleeBurst(enemy) && !IsHardControlled(enemy))
            return enemy;

        // A rogue holding Shadowstep on a low hunter (the execute set-up of the notes).
        if (enemy->getClass() == CLASS_ROGUE && distance <= DETER_SHADOWSTEP_RANGE && IsTargeting(enemy, bot) &&
            health < DETER_SHADOWSTEP_HEALTH && PlayerSpellReady(enemy, SPELL_SHADOWSTEP) && !IsHardControlled(enemy))
            return enemy;

        // A 2 s+ nuke (Pyroblast, Chaos Bolt...) landing that Feign Death will not take (on cooldown, or the hunter is
        // above its 60% threshold).
        Spell* spell = enemy->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (spell && spell->getState() == SPELL_STATE_PREPARING && !spell->m_spellInfo->IsPositive() &&
            spell->m_targets.GetUnitTarget() == bot && spell->GetCastTime() >= KEY_CAST_LONG_MS &&
            spell->GetCastTimeRemaining() <= DETER_NUKE_LANDING_MS && health < DETER_NUKE_HEALTH &&
            !bot->IsImmunedToSpell(spell->m_spellInfo) && (!Ready(botAI, "feign death") || health >= 60.0f))
            return enemy;

        // Our silence on a warlock runs out with its Death Coil ready: the Horror comes next.
        if (enemy->getClass() == CLASS_WARLOCK && distance <= DETER_COIL_RANGE &&
            PlayerSpellReady(enemy, SPELL_DEATH_COIL_R1))
        {
            Aura const* silenced = enemy->GetAura(SPELL_SILENCING_SHOT, bot->GetGUID());
            if (silenced && silenced->GetDuration() <= DETER_SILENCE_ENDING_MS)
                return enemy;
        }
    }

    // A stealthed rogue / cat about to open on the hunter (arena / battleground: small player lists).
    Map* map = bot->GetMap();
    if (map && (bot->InArena() || bot->InBattleground()))
    {
        for (auto& ref : map->GetPlayers())
        {
            Player* enemy = ref.GetSource();
            if (enemy && enemy != bot && enemy->IsAlive() && enemy->IsInWorld() && !enemy->IsGameMaster() &&
                enemy->IsHostileTo(bot) && IsStealthed(enemy) &&
                (enemy->getClass() == CLASS_ROGUE || enemy->getClass() == CLASS_DRUID) &&
                bot->GetDistance(enemy) <= DETER_STEALTH_RANGE)
                return enemy;
        }
    }

    return nullptr;
}

// Snake Trap at the feet with a melee player on the hunter while the player kill target is in Kill Shot range (the
// snakes' slows keep the melee off for the execute). Snake Trap has its own cooldown category; skipped while a
// Freezing Arrow follow-up is pending (the snakes would break it).
inline bool WantsExecuteSnakeTrap(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    // v55: also inside Deterrence (traps are not pacified).
    if (!Active(botAI) || !Ready(botAI, "snake trap"))
        return false;

    Unit* kill = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!kill || !kill->IsPlayer() || !kill->IsAlive() || !kill->IsInMap(bot) ||
        kill->GetHealthPct() >= EXECUTE_HEALTH || bot->GetDistance(kill) > EXECUTE_RANGE)
        return false;

    return MeleeOnHunter(bot, TRAP_MELEE_RANGE) && !FindScatteredForFreezingArrow(botAI) &&
           !StingFollowUpPending(botAI);
}

// The melee the pet should root (on the hunter / our healer) carrying Hand of Freedom: strip it first.
inline Unit* FindFreedomTranqTarget(PlayerbotAI* botAI)
{
    if (!Active(botAI) || !Ready(botAI, "tranquilizing shot"))
        return nullptr;

    Player* bot = botAI->GetBot();
    SpellInfo const* tranq = sSpellMgr->GetSpellInfo(
        botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "tranquilizing shot")->Get());
    if (!tranq)
        return nullptr;

    float const range = tranq->GetMaxRange(false, bot);
    for (Unit* unit : {FindHunterPetPeelTarget(botAI), MeleeOnHunter(bot, range),
                       FindMeleeOnPressuredHealer(botAI, range, FREEDOM_HEALER_PEEL_HEALTH)})
    {
        if (unit && unit->HasAura(SPELL_HAND_OF_FREEDOM) && bot->GetDistance(unit) <= range &&
            bot->IsWithinLOSInMap(unit) && !unit->IsImmunedToSpell(tranq))
            return unit;
    }

    return nullptr;
}

// The hunter's pet, alive and free to act (not controlled), as a hunter pet.
inline Pet* FreeHunterPet(Player* bot)
{
    Pet* pet = bot->GetPet();
    if (!pet || !pet->IsAlive() || !pet->IsInWorld() || pet->getPetType() != HUNTER_PET ||
        pet->HasUnitState(UNIT_STATE_CONTROLLED) || !pet->GetCharmInfo())
        return nullptr;

    return pet;
}

// v55 (Jess guide: "every pet macro also casts Dash"): the pet sprints (Dash / Dive, +80% speed, 30 focus) when it must
// cover more than PET_DASH_MIN_RANGE yards to `dest` - a stun / root on a far melee, or back to the hunter. Returns
// true when it dashed. The caller checks PvP.
constexpr float PET_DASH_MIN_RANGE = 15.0f;

inline bool PetDashTo(Pet* pet, Unit* dest)
{
    if (!pet || !dest || !pet->IsAlive() || pet->HasUnitState(UNIT_STATE_CONTROLLED) || !pet->GetCharmInfo() ||
        pet->HasAuraType(SPELL_AURA_MOD_INCREASE_SPEED) || pet->GetDistance(dest) <= PET_DASH_MIN_RANGE)
        return false;

    for (uint32 spellId : {61684u /*Dash*/, 23145u /*Dive*/})
    {
        if (!pet->HasSpell(spellId) || pet->HasSpellCooldown(spellId))
            continue;

        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        if (!info || pet->GetCharmInfo()->GetGlobalCooldownMgr().HasGlobalCooldown(info))
            continue;

        int32 const cost = info->CalcPowerCost(pet, info->GetSchoolMask());
        if (cost > 0 && int32(pet->GetPower(Powers(info->PowerType))) < cost)
            continue;

        if (pet->CastSpell(pet, spellId, false) != SPELL_CAST_OK)
            continue;

        // A direct creature cast starts no cooldown (see PetControlOnMeleeAction): start it like the pet-cast opcode.
        pet->AddSpellCooldown(spellId, 0, 0);
        return true;
    }

    return false;
}

// The member (the hunter included) Roar of Sacrifice should cover: an enemy melee player on it and it is below 65% or
// that melee has a burst cooldown up; the lowest such member within the pet's reach.
inline Unit* FindRoarOfSacrificeTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!Active(botAI))
        return nullptr;

    Pet* pet = FreeHunterPet(bot);
    if (!pet || !pet->HasSpell(SPELL_ROAR_OF_SACRIFICE) || pet->HasSpellCooldown(SPELL_ROAR_OF_SACRIFICE) ||
        pet->HasUnitState(UNIT_STATE_CASTING))
        return nullptr;

    SpellInfo const* roar = sSpellMgr->GetSpellInfo(SPELL_ROAR_OF_SACRIFICE);
    if (!roar || pet->GetCharmInfo()->GetGlobalCooldownMgr().HasGlobalCooldown(roar))
        return nullptr;

    Unit* best = nullptr;
    for (Player* member : GroupMembersInRange(bot, ROAR_RANGE * 2, true))
    {
        if (!member->IsAlive() || member->HasAura(SPELL_ROAR_OF_SACRIFICE) ||
            !pet->IsWithinDistInMap(member, ROAR_RANGE) || !pet->IsWithinLOSInMap(member))
            continue;

        bool burst = false;
        bool melee = false;
        for (Unit* attacker : member->getAttackers())
        {
            Player* enemy = attacker ? attacker->ToPlayer() : nullptr;
            if (!enemy || !enemy->IsAlive() || enemy->GetVictim() != member || !PlayerbotAI::IsMelee(enemy, true))
                continue;

            melee = true;
            burst = burst || HasMeleeBurst(enemy);
        }

        if (!melee || (member->GetHealthPct() >= ROAR_HEALTH && !burst))
            continue;

        if (!best || member->GetHealthPct() < best->GetHealthPct())
            best = member;
    }

    return best;
}

// Pets the hunter pulled back (passive + follow) and the stance to give back, keyed by the pet's raw guid.
struct RecalledPets
{
    std::mutex lock;
    std::unordered_map<uint64, ReactStates> stance;
};

inline RecalledPets& Recalled()
{
    static RecalledPets recalled;
    return recalled;
}

inline bool IsRecalled(Pet* pet)
{
    RecalledPets& recalled = Recalled();
    std::lock_guard<std::mutex> guard(recalled.lock);
    return pet && recalled.stance.count(pet->GetGUID().GetRawValue());
}

// The pet is low and enemy players are hitting it: pull it back to the hunter until Mend Pet restores it.
inline bool PetRecallDue(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!InPvp(botAI) || !Knows(botAI, "mend pet"))
        return false;

    Pet* pet = FreeHunterPet(bot);
    if (!pet || pet->HasReactState(REACT_PASSIVE) || pet->GetHealthPct() >= PET_RECALL_HEALTH || IsRecalled(pet))
        return false;

    for (Unit* attacker : pet->getAttackers())
    {
        Player* owner = attacker ? attacker->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        if (owner && owner->IsHostileTo(bot))
            return true;
    }

    return false;
}

// A pet we pulled back is healed (or the fight is over, or it died): give its stance back.
inline bool PetReleaseDue(PlayerbotAI* botAI)
{
    Pet* pet = botAI->GetBot()->GetPet();
    if (!pet || !IsRecalled(pet))
        return false;

    return !pet->IsAlive() || pet->GetHealthPct() >= PET_RELEASE_HEALTH || !InPvp(botAI);
}

// The incoming Vampiric Touch / Unstable Affliction / Haunt cast at the hunter lands within FEIGN_DOT_LANDING_MS while
// it is below 70%: Feign Death drops it (the notes: "Feign the Vampiric").
inline bool DotCastLanding(Player* bot, GuidVector const& enemies)
{
    if (bot->GetHealthPct() >= FEIGN_DOT_HEALTH)
        return false;

    for (ObjectGuid const& guid : enemies)
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        Spell* spell = enemy && enemy->IsAlive() ? enemy->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
        if (!spell || spell->getState() != SPELL_STATE_PREPARING || spell->m_targets.GetUnitTarget() != bot ||
            spell->GetCastTimeRemaining() > FEIGN_DOT_LANDING_MS)
            continue;

        uint32 const first = sSpellMgr->GetFirstSpellInChain(spell->m_spellInfo->Id);
        if (first == 34914 || first == 30108 || first == 48181)  // Vampiric Touch, Unstable Affliction, Haunt
            return true;
    }

    return false;
}
}  // namespace ai::pvp::hunter

// ---- triggers ------------------------------------------------------------------------------------------------------

class PvpSilencingShotKeyCastTrigger : public Trigger
{
public:
    PvpSilencingShotKeyCastTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp silencing shot key cast") {}

    bool IsActive() override { return ai::pvp::hunter::FindKeyCast(botAI, true, 1).caster != nullptr; }
};

class PvpReadinessSilenceTrigger : public Trigger
{
public:
    PvpReadinessSilenceTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp readiness silence") {}

    bool IsActive() override { return ai::pvp::hunter::ReadinessSilenceDue(botAI); }
};

class PvpReadinessRetrapTrigger : public Trigger
{
public:
    PvpReadinessRetrapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp readiness retrap") {}

    bool IsActive() override { return ai::pvp::hunter::ReadinessRetrapDue(botAI); }
};

class PvpDeterrencePreemptTrigger : public Trigger
{
public:
    PvpDeterrencePreemptTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp deterrence preempt") {}

    bool IsActive() override { return ai::pvp::hunter::FindDeterrencePreemptThreat(botAI) != nullptr; }
};

class PvpSnakeTrapExecuteTrigger : public Trigger
{
public:
    PvpSnakeTrapExecuteTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp snake trap execute") {}

    bool IsActive() override { return ai::pvp::hunter::WantsExecuteSnakeTrap(botAI); }
};

class PvpTranquilizingShotFreedomTrigger : public Trigger
{
public:
    PvpTranquilizingShotFreedomTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp tranquilizing shot freedom") {}

    bool IsActive() override { return ai::pvp::hunter::FindFreedomTranqTarget(botAI) != nullptr; }
};

class PvpRoarOfSacrificeTrigger : public Trigger
{
public:
    PvpRoarOfSacrificeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp roar of sacrifice") {}

    bool IsActive() override { return ai::pvp::hunter::FindRoarOfSacrificeTarget(botAI) != nullptr; }
};

class PvpHunterPetRecallTrigger : public Trigger
{
public:
    PvpHunterPetRecallTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp hunter pet recall") {}

    bool IsActive() override { return ai::pvp::hunter::PetRecallDue(botAI); }
};

class PvpHunterPetReleaseTrigger : public Trigger
{
public:
    PvpHunterPetReleaseTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp hunter pet release") {}

    bool IsActive() override { return ai::pvp::hunter::PetReleaseDue(botAI); }
};

// ---- actions -------------------------------------------------------------------------------------------------------

class CastSilencingShotOnKeyCastAction : public CastSpellAction
{
public:
    CastSilencingShotOnKeyCastAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "silencing shot") {}

    std::string const getName() override { return "silencing shot on key cast"; }
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
    Unit* GetTarget() override { return ai::pvp::hunter::FindKeyCast(botAI, true, 1).caster; }
    bool isUseful() override { return GetTarget() && CastSpellAction::isUseful(); }
};

// Deterrence facing the threat FindDeterrencePreemptThreat names.
class CastDeterrencePreemptAction : public CastSpellAction
{
public:
    CastDeterrencePreemptAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "deterrence") {}

    std::string const getName() override { return "deterrence preempt"; }
    std::string const GetTargetName() override { return "self target"; }
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
    bool isUseful() override
    {
        return ai::pvp::hunter::FindDeterrencePreemptThreat(botAI) && CastSpellAction::isUseful();
    }
    bool Execute(Event event) override
    {
        Unit* threat = ai::pvp::hunter::FindDeterrencePreemptThreat(botAI);
        if (!threat)
            return false;

        bot->SetFacingTo(bot->GetAngle(threat));
        return CastSpellAction::Execute(event);
    }
};

class CastSnakeTrapExecuteAction : public CastSpellAction
{
public:
    CastSnakeTrapExecuteAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "snake trap") {}

    std::string const getName() override { return "snake trap execute"; }
    std::string const GetTargetName() override { return "self target"; }
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
    bool isUseful() override { return ai::pvp::hunter::WantsExecuteSnakeTrap(botAI); }
};

class CastTranquilizingShotOnFreedomAction : public CastSpellAction
{
public:
    CastTranquilizingShotOnFreedomAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "tranquilizing shot") {}

    std::string const getName() override { return "tranquilizing shot on freedom"; }
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
    Unit* GetTarget() override { return ai::pvp::hunter::FindFreedomTranqTarget(botAI); }
    // v54: a missed strip (random pick) or a recast Hand of Freedom backs off 5 / 12 / 25 s on that target.
    bool isUseful() override
    {
        Unit* target = GetTarget();
        return target && memory.Allows(target, ai::pvp::hunter::SPELL_HAND_OF_FREEDOM) && CastSpellAction::isUseful();
    }
    bool Execute(Event event) override
    {
        Unit* target = GetTarget();
        if (!CastSpellAction::Execute(event))
            return false;
        memory.Note(target, ai::pvp::hunter::SPELL_HAND_OF_FREEDOM);
        return true;
    }

private:
    ai::pvp::OffensiveDispelMemory memory;
};

// The pet casts Roar of Sacrifice itself (a pet spell through PlayerbotAI::CastSpell only toggles its autocast).
class RoarOfSacrificeAction : public Action
{
public:
    RoarOfSacrificeAction(PlayerbotAI* botAI) : Action(botAI, "roar of sacrifice on member") {}

    bool isUseful() override
    {
        return getMSTime() >= nextTryMs && ai::pvp::hunter::FindRoarOfSacrificeTarget(botAI) != nullptr;
    }

    bool Execute(Event /*event*/) override
    {
        using namespace ai::pvp::hunter;
        Unit* target = FindRoarOfSacrificeTarget(botAI);
        Pet* pet = target ? bot->GetPet() : nullptr;
        if (!pet)
            return false;

        if (pet->CastSpell(target, SPELL_ROAR_OF_SACRIFICE, false) != SPELL_CAST_OK)
        {
            nextTryMs = getMSTime() + 1000;
            return false;
        }

        // A direct creature cast starts no cooldown (see PetControlOnMeleeAction): start it like the pet-cast opcode.
        pet->AddSpellCooldown(SPELL_ROAR_OF_SACRIFICE, 0, 0);
        return true;
    }

private:
    uint32 nextTryMs = 0;
};

class HunterPetRecallAction : public Action
{
public:
    HunterPetRecallAction(PlayerbotAI* botAI) : Action(botAI, "hunter pet recall") {}

    bool isUseful() override { return ai::pvp::hunter::PetRecallDue(botAI); }

    bool Execute(Event /*event*/) override
    {
        Pet* pet = bot->GetPet();
        if (!pet || !ai::pvp::hunter::PetRecallDue(botAI))
            return false;

        {
            ai::pvp::hunter::RecalledPets& recalled = ai::pvp::hunter::Recalled();
            std::lock_guard<std::mutex> guard(recalled.lock);
            recalled.stance[pet->GetGUID().GetRawValue()] = pet->GetReactState();
        }

        pet->SetReactState(REACT_PASSIVE);
        botAI->PetFollow();
        ai::pvp::hunter::PetDashTo(pet, bot);  // v55: sprint back
        return true;
    }
};

class HunterPetReleaseAction : public Action
{
public:
    HunterPetReleaseAction(PlayerbotAI* botAI) : Action(botAI, "hunter pet release") {}

    bool isUseful() override { return ai::pvp::hunter::PetReleaseDue(botAI); }

    bool Execute(Event /*event*/) override
    {
        Pet* pet = bot->GetPet();
        if (!pet)
            return false;

        ReactStates stance = REACT_DEFENSIVE;
        {
            ai::pvp::hunter::RecalledPets& recalled = ai::pvp::hunter::Recalled();
            std::lock_guard<std::mutex> guard(recalled.lock);
            auto it = recalled.stance.find(pet->GetGUID().GetRawValue());
            if (it == recalled.stance.end())
                return false;

            stance = it->second;
            recalled.stance.erase(it);
        }

        if (pet->IsAlive() && pet->HasReactState(REACT_PASSIVE))
            pet->SetReactState(stance);
        return true;
    }
};

#endif

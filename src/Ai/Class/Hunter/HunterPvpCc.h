/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HUNTERPVPCC_H
#define PLAYERBOTS_HUNTERPVPCC_H

#include <cstring>
#include <ctime>

#include "HunterActions.h"
#include "HunterTriggers.h"
#include "PvpCcTarget.h"

// ---- Hunter PvP round 5 (never for legacy bots; every trigger needs PvP combat) --------------------------------------
//  - Survival Wyvern Sting from the shared PvP CC finder (enemy healer, else the melee on our healer / the hunter),
//    then Freezing Arrow on the stung player as the sting's damage-over-time runs out (the trap would break on a tick).
//  - Frost Trap (Snake Trap when Frost Trap is down) at the hunter's feet as an enemy melee player closes inside 8 yd,
//    then Disengage over it: the melee runs through the trap (slowed, rooted with Entrapment). Skipped while a Freezing
//    Trap / Arrow is planned (the frost traps share the trap cooldown category).
//  - Critical (under 30%, melee on the hunter): Disengage first while it is ready; Deterrence ("pvp deterrence") waits
//    for the melee to re-close or Disengage to be down.
namespace ai::pvp::hunter
{
constexpr float TRAP_MELEE_RANGE = 8.0f;
constexpr time_t TRAP_DISENGAGE_WINDOW_S = 3;   // Disengage within this after dropping the trap
constexpr float CRITICAL_HEALTH = 30.0f;
constexpr float FREEZING_ARROW_RANGE = 35.0f;
constexpr int32 STING_DOT_END_MS = 700;         // the arrow flies and the trap arms after the last sting tick
constexpr uint32 FREEZING_ARROW_EFFECT = 60210;  // the freeze the arrow's trap applies (DR group source)
constexpr float FREEZE_PLANNED_KILL_HEALTH = 55.0f;
constexpr float FREEZE_PLANNED_HEALER_RANGE = 40.0f;

inline bool Active(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return !botAI->IsLegacyPvp() && IsInPvpCombat(bot) && !bot->HasUnitState(UNIT_STATE_LOST_CONTROL);
}

inline bool Knows(PlayerbotAI* botAI, char const* spell)
{
    return botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get() != 0;
}

inline bool Ready(PlayerbotAI* botAI, char const* spell)
{
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    return spellId && !botAI->GetBot()->HasSpellCooldown(spellId);
}

inline bool CastWithin(PlayerbotAI* botAI, char const* spell, time_t seconds)
{
    time_t const castAt = botAI->GetAiObjectContext()->GetValue<time_t>("last spell cast time", spell)->Get();
    return castAt && time(nullptr) - castAt <= seconds;
}

// Closest enemy melee player (by spec) auto-attacking the hunter within `range` yards.
inline Unit* MeleeOnHunter(Player* bot, float range)
{
    Unit* best = nullptr;
    float bestDistance = range;
    for (Unit* attacker : bot->getAttackers())
    {
        Player* enemy = attacker ? attacker->ToPlayer() : nullptr;
        if (!enemy || !enemy->IsAlive() || enemy->GetVictim() != bot || !PlayerbotAI::IsMelee(enemy, true))
            continue;

        float const distance = bot->GetDistance(enemy);
        if (distance <= bestDistance)
        {
            best = enemy;
            bestDistance = distance;
        }
    }

    return best;
}

// Our Wyvern Sting damage-over-time on `unit` (the sleep has ended), or nullptr.
inline AuraEffect const* OwnStingDot(Player* bot, Unit* unit)
{
    for (AuraEffect const* effect : unit->GetAuraEffectsByType(SPELL_AURA_PERIODIC_DAMAGE))
    {
        SpellInfo const* info = effect->GetSpellInfo();
        if (effect->GetCasterGUID() == bot->GetGUID() && info && info->SpellName[0] &&
            !std::strcmp(info->SpellName[0], "Wyvern Sting"))
            return effect;
    }

    return nullptr;
}

// Our Wyvern Sting (sleep or its damage-over-time) is on an enemy player in range: the Freezing Arrow follow-up is due.
inline bool StingFollowUpPending(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get())
    {
        Unit* enemy = ObjectAccessor::GetUnit(*bot, guid);
        if (enemy && enemy->IsAlive() && botAI->HasAura("wyvern sting", enemy, false, true))
            return true;
    }

    return false;
}

// The player stung by us whose sting damage-over-time ends within STING_DOT_END_MS: Freezing Arrow lands right after
// the last tick. No other damage-over-time on it, nobody controlling it, DR allows the freeze.
inline Unit* FindStungForFreezingArrow(PlayerbotAI* botAI)
{
    if (!Active(botAI) || !Ready(botAI, "freezing arrow"))
        return nullptr;

    Player* bot = botAI->GetBot();
    SpellInfo const* freeze = sSpellMgr->GetSpellInfo(FREEZING_ARROW_EFFECT);
    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get())
    {
        Unit* enemy = ObjectAccessor::GetUnit(*bot, guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsInMap(bot) || bot->GetDistance(enemy) > FREEZING_ARROW_RANGE ||
            !bot->IsWithinLOSInMap(enemy))
            continue;

        AuraEffect const* dot = OwnStingDot(bot, enemy);
        if (!dot || dot->GetBase()->GetDuration() > STING_DOT_END_MS)
            continue;

        uint32 dots = 0;
        for (AuraType type :
             {SPELL_AURA_PERIODIC_DAMAGE, SPELL_AURA_PERIODIC_LEECH, SPELL_AURA_PERIODIC_DAMAGE_PERCENT})
            dots += uint32(enemy->GetAuraEffectsByType(type).size());

        if (dots > 1 || IsUnderAnyControl(enemy) || IsTeamBurstTarget(bot, enemy) ||
            (freeze && !DrAllowsSpell(enemy, freeze)))
            continue;

        return enemy;
    }

    return nullptr;
}

// A Freezing Trap / Arrow is planned within ~5 s: Scatter -> Arrow or the healer Arrow is due now, our Wyvern Sting
// follow-up is pending, or the kill target is getting low with an enemy healer around to freeze.
inline bool FreezePlanned(PlayerbotAI* botAI)
{
    if (!Knows(botAI, "freezing arrow") && !Knows(botAI, "freezing trap"))
        return false;

    if (FindScatteredForFreezingArrow(botAI) || FindFreezingArrowHealerTarget(botAI) || StingFollowUpPending(botAI))
        return true;

    Player* bot = botAI->GetBot();
    Unit* kill = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!kill || !kill->IsPlayer() || !kill->IsAlive() || kill->GetHealthPct() >= FREEZE_PLANNED_KILL_HEALTH)
        return false;

    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get())
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (enemy && enemy != kill && enemy->IsAlive() && ArenaKillTargetValue::IsHealerSpec(enemy) &&
            bot->GetDistance(enemy) <= FREEZE_PLANNED_HEALER_RANGE)
            return true;
    }

    return false;
}

// The enemy melee player closing on / hitting the hunter within TRAP_MELEE_RANGE, or nullptr.
inline Unit* TrapMelee(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (Unit* melee = MeleeOnHunter(bot, TRAP_MELEE_RANGE))
        return melee;

    return FindClosingEnemyMelee(bot, botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get(),
                                 TRAP_MELEE_RANGE);
}

// Frost Trap (or, `snake`, Snake Trap while Frost Trap is down / unknown) at the hunter's feet now.
inline bool WantsTrapAtFeet(PlayerbotAI* botAI, bool snake)
{
    // v55: also inside Deterrence (traps are not pacified; Jess guide "lay any trap from inside Deterrence").
    if (!Active(botAI) || !Ready(botAI, snake ? "snake trap" : "frost trap"))
        return false;

    if (snake && (Ready(botAI, "frost trap") || CastWithin(botAI, "frost trap", 5)))
        return false;

    return TrapMelee(botAI) && !FreezePlanned(botAI);
}
}  // namespace ai::pvp::hunter

class PvpTrapAtFeetTrigger : public Trigger
{
public:
    PvpTrapAtFeetTrigger(PlayerbotAI* botAI, std::string const name, bool snake) : Trigger(botAI, name), snake(snake) {}

    bool IsActive() override { return ai::pvp::hunter::WantsTrapAtFeet(botAI, snake); }

private:
    bool const snake;
};

class CastTrapAtFeetAction : public CastSpellAction
{
public:
    CastTrapAtFeetAction(PlayerbotAI* botAI, std::string const name, std::string const trap, bool snake)
        : CastSpellAction(botAI, trap), actionName(name), snake(snake)
    {
    }

    std::string const getName() override { return actionName; }
    std::string const GetTargetName() override { return "self target"; }
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
    bool isUseful() override { return ai::pvp::hunter::WantsTrapAtFeet(botAI, snake); }

private:
    std::string const actionName;
    bool const snake;
};

// Disengage over the trap just dropped, or (critical) away from the melee on a hunter under 30% while it is ready.
class PvpHunterDisengageTrigger : public Trigger
{
public:
    PvpHunterDisengageTrigger(PlayerbotAI* botAI, std::string const name, bool critical)
        : Trigger(botAI, name), critical(critical)
    {
    }

    bool IsActive() override
    {
        using namespace ai::pvp::hunter;
        if (!Active(botAI) || bot->HasRootAura() || !Ready(botAI, "disengage") ||
            !MeleeOnHunter(bot, TRAP_MELEE_RANGE))
            return false;

        if (critical)
            return bot->GetHealthPct() < CRITICAL_HEALTH;

        return CastWithin(botAI, "frost trap", TRAP_DISENGAGE_WINDOW_S) ||
               CastWithin(botAI, "snake trap", TRAP_DISENGAGE_WINDOW_S);
    }

private:
    bool const critical;
};

// Disengage from the closest melee on the hunter (faces it first, see CastDisengageFromMeleeAction::Execute); unlike
// "disengage from melee" the melee need not be slowed.
class CastPvpHunterDisengageAction : public CastDisengageFromMeleeAction
{
public:
    CastPvpHunterDisengageAction(PlayerbotAI* botAI, std::string const name)
        : CastDisengageFromMeleeAction(botAI), actionName(name)
    {
    }

    std::string const getName() override { return actionName; }
    Unit* GetTarget() override
    {
        if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
            return nullptr;

        return ai::pvp::hunter::MeleeOnHunter(bot, ai::pvp::hunter::TRAP_MELEE_RANGE);
    }
    bool isUseful() override { return GetTarget() != nullptr; }

private:
    std::string const actionName;
};

class PvpFreezingArrowOnStungTrigger : public Trigger
{
public:
    PvpFreezingArrowOnStungTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp freezing arrow on stung") {}

    bool IsActive() override { return ai::pvp::hunter::FindStungForFreezingArrow(botAI) != nullptr; }
};

class CastFreezingArrowOnStungAction : public CastSpellAction
{
public:
    CastFreezingArrowOnStungAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "freezing arrow") {}

    std::string const getName() override { return "freezing arrow on stung"; }
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
    Unit* GetTarget() override { return ai::pvp::hunter::FindStungForFreezingArrow(botAI); }
    bool isUseful() override { return GetTarget() && CastSpellAction::isUseful(); }
};

// Survival Wyvern Sting options: the enemy healer, else the melee on our healer / the hunter.
inline ai::pvp::PvpCcOptions HunterPvpWyvernStingOptions() { return ai::pvp::PvpCcOptions(); }

#endif

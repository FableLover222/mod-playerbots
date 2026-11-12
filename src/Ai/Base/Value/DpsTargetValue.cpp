/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DpsTargetValue.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Strategy.h"
#include "ArenaCoordValues.h"
#include "Config.h"
#include "PvpTrinketHold.h"
#include "PvpUtils.h"

class FindMaxThreatGapTargetStrategy : public FindTargetStrategy
{
public:
    FindMaxThreatGapTargetStrategy(PlayerbotAI* botAI) : FindTargetStrategy(botAI), minThreat(0) {}

    void CheckAttacker(Unit* attacker, ThreatManager* threatMgr) override
    {
        if (!attacker->IsAlive())
            return;

        if (foundHighPriority)
            return;

        if (IsHighPriority(attacker))
        {
            result = attacker;
            foundHighPriority = true;
            return;
        }
        if (!result || CalcThreatGap(attacker, threatMgr) > CalcThreatGap(result, &result->GetThreatMgr()))
            result = attacker;
    }
    float CalcThreatGap(Unit* attacker, ThreatManager* threatMgr)
    {
        Unit* victim = attacker->GetVictim();
        return threatMgr->GetThreat(victim) - threatMgr->GetThreat(attacker);
    }

protected:
    float minThreat;
};

// caster
class CasterFindTargetSmartStrategy : public FindTargetStrategy
{
public:
    CasterFindTargetSmartStrategy(PlayerbotAI* botAI, float dps)
        : FindTargetStrategy(botAI), dps_(dps), targetExpectedLifeTime(1000000)
    {
        result = nullptr;
    }

    void CheckAttacker(Unit* attacker, ThreatManager* /*threatMgr*/) override
    {
        if (Group* group = botAI->GetBot()->GetGroup())
        {
            ObjectGuid guid = group->GetTargetIcon(4);
            if (guid && attacker->GetGUID() == guid)
                return;
        }
        if (!attacker->IsAlive())
            return;

        if (foundHighPriority)
            return;

        if (IsHighPriority(attacker))
        {
            result = attacker;
            foundHighPriority = true;
            return;
        }
        float expectedLifeTime = attacker->GetHealth() / dps_;
        // Unit* victim = attacker->GetVictim();
        if (!result || IsBetter(attacker, result))
        {
            targetExpectedLifeTime = expectedLifeTime;
            result = attacker;
        }
    }
    bool IsBetter(Unit* new_unit, Unit* old_unit)
    {
        float new_time = new_unit->GetHealth() / dps_;
        float old_time = old_unit->GetHealth() / dps_;
        // [5-30] > (5-0] > (20-inf)
        int new_level = GetIntervalLevel(new_unit);
        int old_level = GetIntervalLevel(old_unit);
        if (new_level != old_level)
            return new_level > old_level;

        int32_t level = new_level;
        if (level % 10 == 2 || level % 10 == 0)
            return new_time < old_time;
        // dont switch targets when all of them with low health
        Unit* currentTarget = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
        if (currentTarget == new_unit)
            return true;

        if (currentTarget == old_unit)
            return false;

        return new_time > old_time;
    }
    int32_t GetIntervalLevel(Unit* unit)
    {
        float time = unit->GetHealth() / dps_;
        float dis = unit->GetDistance(botAI->GetBot());
        float attackRange = PlayerbotAI::IsRanged(botAI->GetBot()) ? sPlayerbotAIConfig.SpellDistance
                                                                   : sPlayerbotAIConfig.MeleeDistance;
        attackRange += 5.0f;
        int level = dis < attackRange ? 10 : 0;
        if (time >= 5 && time <= 30)
            return level + 2;

        if (time > 30)
            return level;

        return level + 1;
    }

protected:
    float dps_;
    float targetExpectedLifeTime;
};

// General
class GeneralFindTargetSmartStrategy : public FindTargetStrategy
{
public:
    GeneralFindTargetSmartStrategy(PlayerbotAI* botAI, float dps)
        : FindTargetStrategy(botAI), dps_(dps), targetExpectedLifeTime(1000000)
    {
    }

    void CheckAttacker(Unit* attacker, ThreatManager*) override
    {
        if (Group* group = botAI->GetBot()->GetGroup())
        {
            ObjectGuid guid = group->GetTargetIcon(4);
            if (guid && attacker->GetGUID() == guid)
                return;
        }
        if (!attacker->IsAlive())
            return;

        if (foundHighPriority)
            return;

        if (IsHighPriority(attacker))
        {
            result = attacker;
            foundHighPriority = true;
            return;
        }
        float expectedLifeTime = attacker->GetHealth() / dps_;
        // Unit* victim = attacker->GetVictim();
        if (!result || IsBetter(attacker, result))
        {
            targetExpectedLifeTime = expectedLifeTime;
            result = attacker;
        }
    }
    bool IsBetter(Unit* new_unit, Unit* old_unit)
    {
        float new_time = new_unit->GetHealth() / dps_;
        float old_time = old_unit->GetHealth() / dps_;
        int new_level = GetIntervalLevel(new_unit);
        int old_level = GetIntervalLevel(old_unit);
        if (new_level != old_level)
        {
            return new_level > old_level;
        }
        // attack enemy in range and with lowest health
        int level = new_level;
        if (level == 10)
            return new_time < old_time;

        // all targets are far away, choose the closest one
        return botAI->GetBot()->GetDistance(new_unit) < botAI->GetBot()->GetDistance(old_unit);
    }
    int32_t GetIntervalLevel(Unit* unit)
    {
        float dis = unit->GetDistance(botAI->GetBot());
        float attackRange = PlayerbotAI::IsRanged(botAI->GetBot()) ? sPlayerbotAIConfig.SpellDistance
                                                                   : sPlayerbotAIConfig.MeleeDistance;
        attackRange += 5.0f;
        int level = dis < attackRange ? 10 : 0;
        return level;
    }

protected:
    float dps_;
    float targetExpectedLifeTime;
};

// combo
class ComboFindTargetSmartStrategy : public FindTargetStrategy
{
public:
    ComboFindTargetSmartStrategy(PlayerbotAI* botAI, float dps)
        : FindTargetStrategy(botAI), dps_(dps), targetExpectedLifeTime(1000000)
    {
    }

    void CheckAttacker(Unit* attacker, ThreatManager*) override
    {
        if (Group* group = botAI->GetBot()->GetGroup())
        {
            ObjectGuid guid = group->GetTargetIcon(4);
            if (guid && attacker->GetGUID() == guid)
                return;
        }
        if (!attacker->IsAlive())
            return;

        if (foundHighPriority)
            return;

        if (IsHighPriority(attacker))
        {
            result = attacker;
            foundHighPriority = true;
            return;
        }
        float expectedLifeTime = attacker->GetHealth() / dps_;
        // Unit* victim = attacker->GetVictim();
        if (!result || IsBetter(attacker, result))
        {
            targetExpectedLifeTime = expectedLifeTime;
            result = attacker;
        }
    }
    bool IsBetter(Unit* new_unit, Unit* old_unit)
    {
        float new_time = new_unit->GetHealth() / dps_;
        float old_time = old_unit->GetHealth() / dps_;
        // [5-20] > (5-0] > (20-inf)
        int new_level = GetIntervalLevel(new_unit);
        int old_level = GetIntervalLevel(old_unit);
        if (new_level != old_level)
            return new_level > old_level;

        // attack enemy in range and with lowest health
        int level = new_level;
        Player* bot = botAI->GetBot();
        if (level == 10)
        {
            Unit* combo_unit = bot->GetComboTarget();
            if (new_unit == combo_unit)
                return true;

            return new_time < old_time;
        }
        // all targets are far away, choose the closest one
        return bot->GetDistance(new_unit) < bot->GetDistance(old_unit);
    }
    int32_t GetIntervalLevel(Unit* unit)
    {
        float dis = unit->GetDistance(botAI->GetBot());
        float attackRange = PlayerbotAI::IsRanged(botAI->GetBot()) ? sPlayerbotAIConfig.SpellDistance
                                                                   : sPlayerbotAIConfig.MeleeDistance;
        attackRange += 5.0f;
        int level = dis < attackRange ? 10 : 0;
        return level;
    }

protected:
    float dps_;
    float targetExpectedLifeTime;
};

namespace
{
constexpr float STICKY_RANGE = 40.0f;              // a kept target further away than this is dropped
constexpr float STICKY_LOW_HEALTH = 35.0f;         // a candidate this low ...
constexpr float STICKY_LOW_HEALTH_MARGIN = 20.0f;  // ... and this much lower than the kept target wins
constexpr float STICKY_TRINKET_MARGIN = 10.0f;     // trinket down on the candidate, up on the kept target
constexpr float STICKY_HEALER_KEPT_HEALTH = 70.0f; // kept non-healer above this for HEALER_SWAP_MS ...
constexpr uint32 STICKY_HEALER_SWAP_MS = 15000;    // ... -> a free (not controlled) enemy healer may take over
}  // namespace

// Old-AI group PvP (arena / battleground / world fights): the strategies above re-rank every tick by absolute health and
// "in reach", so a melee bot ping-ponged between two enemies (bench2, Fury+Disc vs mage+Holy paladin 2v2: ~30 target
// switches a match, 238 of them by "dps assist"; matches averaged 171-180 s). Now the kept target stays unless it is no
// longer worth hitting (dead, out of reach, immune / in our own breakable control) or the candidate is clearly better:
// low health with a clear margin, its PvP trinket spent while the kept one has it, or a free enemy healer after the kept
// target was held a while without progress. The margins are the hysteresis that stops the ping-pong.
// Playerbots.PvpTargetStick = 0 turns it off (bench A/B only; default on).
Unit* DpsTargetValue::KeepPvpTarget(Unit* found)
{
    static bool const stick = sConfigMgr->GetOption<bool>("Playerbots.PvpTargetStick", true, false);
    if (!stick || botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
    {
        keptGuid = ObjectGuid::Empty;
        return found;
    }

    uint32 const now = getMSTime();
    auto adopt = [&](Unit* unit) -> Unit*
    {
        ObjectGuid const guid = unit ? unit->GetGUID() : ObjectGuid::Empty;
        if (guid != keptGuid)
        {
            keptGuid = guid;
            keptSinceMs = now;
        }
        return unit;
    };

    bool const spellDamage = PlayerbotAI::IsCaster(bot);

    // Arena: the team's kill target ("arena kill target", which ArenaTactics attacks) is the candidate, so ArenaTactics
    // and "dps assist" no longer pull the bot two ways (bench 2v2 Arms+Disc vs Arcane+Holy: the warrior split its time
    // 42/58 between the two enemies); a clearly lower enemy the pickers found still is.
    if (bot->InArena())
    {
        Unit* kill = AI_VALUE(Unit*, "arena kill target");
        if (kill && kill->IsAlive() && bot->IsValidAttackTarget(kill) &&
            !ai::pvp::IsPoorPvpTargetFor(bot, kill, spellDamage) &&
            !(found && found != kill && found->IsPlayer() && found->GetHealthPct() <= STICKY_LOW_HEALTH &&
              kill->GetHealthPct() - found->GetHealthPct() >= STICKY_LOW_HEALTH_MARGIN))
            found = kill;
    }

    Unit* kept = keptGuid ? botAI->GetUnit(keptGuid) : nullptr;
    if (!kept || kept == found)
        return adopt(found);

    if (!kept->IsAlive() || !kept->IsInWorld() || !kept->IsInMap(bot) || !bot->IsValidAttackTarget(kept) ||
        bot->GetDistance(kept) > STICKY_RANGE || !bot->CanSeeOrDetect(kept) ||
        ai::pvp::IsPoorPvpTargetFor(bot, kept, spellDamage))
        return adopt(found);

    if (!found || !found->IsPlayer() || ai::pvp::IsPoorPvpTargetFor(bot, found, spellDamage))
        return kept;

    // a kept pet / totem never holds against an enemy player the pickers prefer
    if (!kept->IsPlayer())
        return adopt(found);

    float const keptHealth = kept->GetHealthPct();
    float const foundHealth = found->GetHealthPct();
    if (foundHealth <= STICKY_LOW_HEALTH && keptHealth - foundHealth >= STICKY_LOW_HEALTH_MARGIN)
        return adopt(found);

    Player* keptPlayer = kept->ToPlayer();
    Player* foundPlayer = found->ToPlayer();
    if (keptPlayer && ai::pvp::PvpTrinketReady(keptPlayer) && !ai::pvp::PvpTrinketReady(foundPlayer) &&
        foundHealth + STICKY_TRINKET_MARGIN < keptHealth)
        return adopt(found);

    if (ArenaKillTargetValue::IsHealerSpec(foundPlayer) && !ai::pvp::IsHardControlled(found) &&
        !(keptPlayer && ArenaKillTargetValue::IsHealerSpec(keptPlayer)) && keptHealth > STICKY_HEALER_KEPT_HEALTH &&
        getMSTimeDiff(keptSinceMs, now) >= STICKY_HEALER_SWAP_MS)
        return adopt(found);

    return kept;
}

Unit* DpsTargetValue::Calculate()
{
    GuidSet const exclusions = GatherStrategyTargetExclusions(botAI, TargetValueExclusionType::DpsTarget);
    Unit* rti = RtiTargetValue::Calculate();
    if (rti && exclusions.find(rti->GetGUID()) == exclusions.end())
        return rti;

    float dps = AI_VALUE(float, "estimated group dps");

    if (botAI->GetNearGroupMemberCount() > 3)
    {
        if (PlayerbotAI::IsCaster(bot))
        {
            // Caster find target strategy avoids casting spells on enemies
            // with too low health to ensure the effectiveness of casting
            CasterFindTargetSmartStrategy strategy(botAI, dps);
            return KeepPvpTarget(TargetValue::FindTarget(&strategy, exclusions));
        }
        else if (PlayerbotAI::IsCombo(bot))
        {
            ComboFindTargetSmartStrategy strategy(botAI, dps);
            return KeepPvpTarget(TargetValue::FindTarget(&strategy, exclusions));
        }
    }
    GeneralFindTargetSmartStrategy strategy(botAI, dps);
    return KeepPvpTarget(TargetValue::FindTarget(&strategy, exclusions));
}

class FindMaxHpTargetStrategy : public FindTargetStrategy
{
public:
    FindMaxHpTargetStrategy(PlayerbotAI* botAI) : FindTargetStrategy(botAI), maxHealth(0) {}

    void CheckAttacker(Unit* attacker, ThreatManager*) override
    {
        if (Group* group = botAI->GetBot()->GetGroup())
        {
            ObjectGuid guid = group->GetTargetIcon(4);
            if (guid && attacker->GetGUID() == guid)
                return;
        }

        if (!result || result->GetHealth() < attacker->GetHealth())
            result = attacker;
    }

protected:
    float maxHealth;
};

Unit* DpsAoeTargetValue::Calculate()
{
    GuidSet const exclusions = GatherStrategyTargetExclusions(botAI, TargetValueExclusionType::DpsTarget);
    Unit* rti = RtiTargetValue::Calculate();
    if (rti && exclusions.find(rti->GetGUID()) == exclusions.end())
        return rti;

    FindMaxHpTargetStrategy strategy(botAI);
    return TargetValue::FindTarget(&strategy, exclusions);
}

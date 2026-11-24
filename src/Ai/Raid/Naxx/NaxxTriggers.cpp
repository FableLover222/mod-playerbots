/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxTriggers.h"
#include "NaxxSpellIds.h"
#include "Playerbots.h"
#include "Timer.h"
#include "Trigger.h"

bool MutatingInjectionMeleeTrigger::IsActive()
{
    if (NaxxRaidEased())
        return false;  // Mutating Explosion and the clouds are cut to a fraction: no walk out
    Unit* boss = AI_VALUE2(Unit*, "find target", "grobbulus");
    if (!boss)
        return false;

    return MutatingInjectionTrigger::IsActive() && !PlayerbotAI::IsRanged(bot);
}

bool MutatingInjectionRangedTrigger::IsActive()
{
    if (NaxxRaidEased())
        return false;  // Mutating Explosion and the clouds are cut to a fraction: no walk out
    Unit* boss = AI_VALUE2(Unit*, "find target", "grobbulus");
    if (!boss)
        return false;

    return MutatingInjectionTrigger::IsActive() && PlayerbotAI::IsRanged(bot);
}

bool AuraRemovedTrigger::IsActive()
{
    bool check = botAI->HasAura(name, bot, false, false, -1, true);
    bool ret = false;
    if (prev_check && !check)
        ret = true;

    prev_check = check;
    return ret;
}

bool MutatingInjectionRemovedTrigger::IsActive()
{
    if (NaxxRaidEased())
        return false;  // Mutating Explosion and the clouds are cut to a fraction: no walk out
    Unit* boss = AI_VALUE2(Unit*, "find target", "grobbulus");
    if (!boss)
        return false;

    return HasNoAuraTrigger::IsActive() && botAI->GetState() == BOT_STATE_COMBAT && PlayerbotAI::IsRanged(bot);
}

bool GrobbulusCloudTrigger::IsActive()
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "grobbulus");
    if (!boss)
        return false;

    if (!PlayerbotAI::IsMainTank(bot))
        return false;

    // bot->Yell("has aggro on " + boss->GetName() + " : " + to_string(AI_VALUE2(bool, "has aggro", "boss target")),
    // LANG_UNIVERSAL);
    if (!AI_VALUE2(bool, "has aggro", "boss target"))
        return false;

    uint32 now = getMSTime();
    bool poison_cloud_casting = false;
    if (boss->HasUnitState(UNIT_STATE_CASTING))
    {
        Spell* spell = boss->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!spell)
            spell = boss->GetCurrentSpell(CURRENT_CHANNELED_SPELL);

        if (spell)
            poison_cloud_casting = NaxxSpellIds::MatchesAnySpellId(spell->GetSpellInfo(), {NaxxSpellIds::PoisonCloud});

    }
    if (!poison_cloud_casting && last_cloud_ms != 0 && now - last_cloud_ms < CloudRotationDelayMs)
    {
        // The boss stands in a cloud (an injection cloud, or the last rotation failed): move on now, not 15 s later.
        // Main tank only, at most once per second, not while the last move is still running (the boss trails the
        // tank out of its fresh cloud).
        if (getMSTimeDiff(last_cloud_ms, now) < CloudRetryMs || bot->isMoving() ||
            getMSTimeDiff(last_cloud_check_ms, now) < CloudCheckMs)
            return false;
        last_cloud_check_ms = now;
        if (!NaxxGrobbulus::InCloud(NaxxGrobbulus::FindClouds(boss, 30.0f), boss->GetPositionX(),
                                    boss->GetPositionY(), 1.0f))
            return false;
    }

    last_cloud_ms = now;
    return true;
}

bool HeiganMeleeTrigger::IsActive()
{
    return !NaxxRaidEased() && PlayerbotAI::IsMelee(bot) && helper.UpdateBossAI();  // eruptions cut: no dance
}

bool HeiganRangedTrigger::IsActive()
{
    return !NaxxRaidEased() && PlayerbotAI::IsRanged(bot) && helper.UpdateBossAI();
}

bool RazuviousTankTrigger::IsActive()
{
    Difficulty diff = bot->GetRaidDifficulty();
    if (diff == RAID_DIFFICULTY_10MAN_NORMAL)
        return helper.UpdateBossAI() && PlayerbotAI::IsTank(bot);

    return helper.UpdateBossAI() && bot->getClass() == CLASS_PRIEST;
}

bool RazuviousNontankTrigger::IsActive()
{
    Difficulty diff = bot->GetRaidDifficulty();
    if (diff == RAID_DIFFICULTY_10MAN_NORMAL)
        return helper.UpdateBossAI() && !(PlayerbotAI::IsTank(bot));

    return helper.UpdateBossAI() && !(bot->getClass() == CLASS_PRIEST);
}

bool FourHorsemenAttractorsTrigger::IsActive()
{
    if (!helper.UpdateBossAI())
        return false;

    return helper.IsAttracter(bot);
}

bool FourHorsemenExceptAttractorsTrigger::IsActive()
{
    if (!helper.UpdateBossAI())
        return false;

    return !helper.IsAttracter(bot);
}

bool SapphironGroundTrigger::IsActive()
{
    if (!helper.UpdateBossAI())
        return false;

    return helper.IsPhaseGround();
}

bool SapphironFlightTrigger::IsActive()
{
    if (!helper.UpdateBossAI())
        return false;

    return helper.IsPhaseFlight();
}

bool GluthTrigger::IsActive() { return helper.UpdateBossAI(); }

// Tank swap on Mortal Wound, both ways: the main tank and the first off-tank take Gluth from each other. The one who
// is not holding him taunts when the holder has too many stacks and is clean enough itself (no ping-pong).
bool GluthMainTankMortalWoundTrigger::IsActive()
{
    if (!helper.UpdateBossAI() || !NaxxGluth::IsSwapTank(bot))
        return false;

    Unit* boss = helper.Boss();
    Player* holder = boss && boss->GetVictim() ? boss->GetVictim()->ToPlayer() : nullptr;
    if (!holder || holder == bot || !holder->IsAlive() || !NaxxGluth::IsSwapTank(holder))
        return false;

    return NaxxGluth::MortalWoundStacks(botAI, holder) >= NaxxGluth::TankSwapStacks &&
           NaxxGluth::MortalWoundStacks(botAI, bot) < NaxxGluth::TankFreshStacks;
}

bool KelthuzadTrigger::IsActive() { return helper.UpdateBossAI(); }

bool AnubrekhanTrigger::IsActive() {
    Unit* boss = AI_VALUE2(Unit*, "find target", "anub'rekhan");
    if (!boss)
        return false;

    return true;
}

bool FaerlinaTrigger::IsActive()
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "grand widow faerlina");
    if (!boss)
        return false;

    return true;
}

bool MaexxnaTrigger::IsActive()
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "maexxna");
    if (!boss)
        return false;

    return !PlayerbotAI::IsTank(bot);
}

bool PatchwerkSoakerTrigger::IsActive()
{
    if (!NaxxPatchwerk::Conf().enabled)
        return false;
    Unit* boss = AI_VALUE2(Unit*, "find target", "patchwerk");
    return boss && boss->IsInCombat() && NaxxPatchwerk::IsSoaker(bot, boss);
}

bool PatchwerkMeleeTrigger::IsActive()
{
    if (!NaxxPatchwerk::Conf().enabled || PlayerbotAI::IsTank(bot) || PlayerbotAI::IsHeal(bot) ||
        !PlayerbotAI::IsMelee(bot))
        return false;
    Unit* boss = AI_VALUE2(Unit*, "find target", "patchwerk");
    return boss && boss->IsInCombat() && !NaxxPatchwerk::IsSoaker(bot, boss);
}

bool LoathebTrigger::IsActive() { return helper.UpdateBossAI(); }

bool ThaddiusPhasePetTrigger::IsActive()
{
    if (!helper.UpdateBossAI())
        return false;

    return helper.IsPhasePet();
}

bool ThaddiusPhaseTransitionTrigger::IsActive()
{
    if (!helper.UpdateBossAI())
        return false;

    return helper.IsPhaseTransition();
}

bool ThaddiusPhaseThaddiusTrigger::IsActive()
{
    if (NaxxRaidEased())
        return false;  // charge damage blocked: no polarity move
    if (!helper.UpdateBossAI())
        return false;

    return helper.IsPhaseThaddius();
}

bool GrobbulusFalloutSlimeTrigger::IsActive()
{
    // Ranged dps and off-tanks only; the main tank keeps Grobbulus, healers keep healing.
    if (PlayerbotAI::IsMainTank(bot) || PlayerbotAI::IsHeal(bot) ||
        !(PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsTank(bot)))
        return false;

    // The grid search runs at most once per second per bot, and only while Grobbulus is around.
    uint32 const now = getMSTime();
    if (lastCheckMs && getMSTimeDiff(lastCheckMs, now) < 1000)
        return lastResult;
    lastCheckMs = now;

    lastResult = AI_VALUE2(Unit*, "find target", "grobbulus") && NaxxGrobbulus::NearestFalloutSlime(bot, 40.0f);
    return lastResult;
}

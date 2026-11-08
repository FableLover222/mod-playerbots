/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HUNTERPVPGUIDE_H
#define PLAYERBOTS_HUNTERPVPGUIDE_H

#include "HunterPvpVideo.h"
#include "Item.h"
#include "ItemTemplate.h"

// ---- Hunter PvP v55: the beginner guide (Nibbai) and the Jess 3.3.5 MM guide (guides/video-hunter-notes.md) ---------
// Every trigger here needs PvP combat and is never active for legacy bots, except "pvp viper between fights" (out of
// combat in a battleground / arena, still never for legacy bots).
//  - Chimera Shot + Scorpid Sting = 10 s main-hand disarm ("Chimera Shot - Scorpid", 53359; spell_hun_chimera_shot:
//    our Scorpid Sting on the target, 1 min internal cooldown kept as the player's cooldown on 53359, Readiness resets
//    it) against Bladestorm / Shadow Dance / Killing Spree, or a two-hander bursting on us / our team.
//  - Deterrence is cancelled for a critical Silencing Shot (a heal on a dying enemy, control at us) when no melee is
//    on the hunter (beginner guide: "/cast Deterrence + /cancelaura Deterrence").
//  - Vs a Death Knight kill target: Silencing Shot first while its Anti-Magic Shell is ready, then the magic shots.
//  - The pet's Roar of Recovery (30% mana over 9 s) at 70% mana ("press it early, it is back sooner").
//  - Aspect of the Viper between fights below 80% mana (battleground / arena, no enemy near).
namespace ai::pvp::hunter
{
constexpr uint32 SPELL_CHIMERA_SCORPID_DISARM = 53359;
constexpr uint32 SPELL_ROAR_OF_RECOVERY = 53517;
constexpr uint32 SPELL_BLADESTORM = 46924;
constexpr uint32 SPELL_SHADOW_DANCE = 51713;
constexpr uint32 SPELL_KILLING_SPREE = 51690;
constexpr float DISARM_MIN_RANGE = 5.0f;
constexpr float DISARM_RANGE = 35.0f;
constexpr float DISARM_MEMBER_RANGE = 8.0f;          // a Bladestorm / Killing Spree this close to one of us
constexpr float DETER_CANCEL_MIN_HEALTH = 40.0f;
constexpr float DETER_CANCEL_MELEE_RANGE = 8.0f;
constexpr int32 DETER_CANCEL_MIN_CAST_LEFT_MS = 400;  // the cancel + Silencing Shot still beat the cast bar
constexpr float DK_SILENCE_MIN_HEALTH = 35.0f;        // lower: the healer lockout wants the Silencing Shot
constexpr float ROAR_OF_RECOVERY_MANA = 70.0f;
constexpr float ROAR_OF_RECOVERY_RANGE = 40.0f;
constexpr float VIPER_BETWEEN_FIGHTS_MANA = 80.0f;
constexpr float VIPER_BETWEEN_FIGHTS_BACK_MANA = 95.0f;
constexpr float VIPER_BETWEEN_FIGHTS_ENEMY_RANGE = 30.0f;

// The melee burst a disarm answers outright (Bladestorm, Shadow Dance, Killing Spree).
inline bool HasDisarmBurst(Unit* unit)
{
    return unit->HasAura(SPELL_BLADESTORM) || unit->HasAura(SPELL_SHADOW_DANCE) || unit->HasAura(SPELL_KILLING_SPREE);
}

inline bool WieldsTwoHander(Player* player)
{
    Item* weapon = player->GetWeaponForAttack(BASE_ATTACK, true);
    return weapon && weapon->GetTemplate() && weapon->GetTemplate()->InventoryType == INVTYPE_2HWEAPON;
}

inline bool HasOwnScorpidSting(PlayerbotAI* botAI, Unit* unit)
{
    return unit && botAI->HasAura("scorpid sting", unit, false, true);
}

// The enemy melee player the Chimera Shot + Scorpid Sting disarm should take (closest first), or nullptr: armed (not
// disarmed already, not a druid in form or a hunter), 5-35 yd in line of sight, not controlled / immune / in our
// breakable CC, and either in Bladestorm / Shadow Dance / Killing Spree, or bursting (HasMeleeBurst) with a two-hander,
// on us / our team. Chimera Shot ready, the 1 min disarm cooldown (53359) ready.
inline Unit* FindDisarmTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!Active(botAI) || !Ready(botAI, "chimera shot") || !Knows(botAI, "scorpid sting") ||
        bot->HasSpellCooldown(SPELL_CHIMERA_SCORPID_DISARM) || bot->HasUnitFlag(UNIT_FLAG_PACIFIED))
        return nullptr;

    SpellInfo const* disarm = sSpellMgr->GetSpellInfo(SPELL_CHIMERA_SCORPID_DISARM);
    SpellInfo const* sting = sSpellMgr->GetSpellInfo(
        botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "scorpid sting")->Get());
    std::vector<Player*> const members = GroupMembersInRange(bot, DISARM_RANGE * 2.0f, true);

    Unit* best = nullptr;
    float bestDistance = DISARM_RANGE;
    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get())
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsInMap(bot) || !enemy->IsHostileTo(bot) ||
            !PlayerbotAI::IsMelee(enemy, true) || enemy->getClass() == CLASS_DRUID || enemy->getClass() == CLASS_HUNTER)
            continue;

        float const distance = bot->GetDistance(enemy);
        if (distance < DISARM_MIN_RANGE || distance > DISARM_RANGE)
            continue;

        if (!enemy->GetWeaponForAttack(BASE_ATTACK, true) || enemy->HasAuraType(SPELL_AURA_MOD_DISARM) ||
            IsHardControlled(enemy) || HasTeamBreakableControl(bot, enemy) || IsDamageImmuneTurtle(enemy) ||
            enemy->HasAura(SPELL_DETERRENCE) || enemy->HasAura(SPELL_CLOAK_OF_SHADOWS) ||
            (disarm && enemy->IsImmunedToSpell(disarm)) || (sting && enemy->IsImmunedToSpell(sting)) ||
            !bot->IsWithinLOSInMap(enemy))
            continue;

        bool const outright = HasDisarmBurst(enemy);
        if (!outright && !(HasMeleeBurst(enemy) && WieldsTwoHander(enemy)))
            continue;

        bool onUs = IsOurSide(bot, enemy->GetVictim());
        if (!onUs && outright)
            for (Player* member : members)
                if (member->IsAlive() && member->GetDistance(enemy) <= DISARM_MEMBER_RANGE)
                {
                    onUs = true;
                    break;
                }

        if (!onUs)
            continue;

        // The one already carrying our Scorpid Sting first (the Chimera Shot follows on the same player).
        if (HasOwnScorpidSting(botAI, enemy))
            return enemy;

        if (distance <= bestDistance)
        {
            best = enemy;
            bestDistance = distance;
        }
    }

    return best;
}

// Deterrence up and a critical cast (score 3) Silencing Shot could stop: cancel it, when no melee is on the hunter and
// it is not low.
inline bool DeterrenceCancelForSilenceDue(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot->HasAura(SPELL_DETERRENCE) || !Ready(botAI, "silencing shot") ||
        bot->GetHealthPct() < DETER_CANCEL_MIN_HEALTH || MeleeOnHunter(bot, DETER_CANCEL_MELEE_RANGE) ||
        FindEnemyPlayerOnBot(bot, DETER_CANCEL_MELEE_RANGE))
        return false;

    KeyCast const cast = FindKeyCast(botAI, true, 3);
    return cast.caster && cast.remainingMs >= DETER_CANCEL_MIN_CAST_LEFT_MS;
}

// Vs a Death Knight kill target (Jess guide): Silencing Shot first while its Anti-Magic Shell is ready (silenced, it
// cannot cast it), then Chimera / Arcane go out during the silence.
inline bool SilenceDkDue(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!Active(botAI) || !Ready(botAI, "silencing shot") || (!Ready(botAI, "chimera shot") && !Ready(botAI, "arcane shot")))
        return false;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    Player* dk = target ? target->ToPlayer() : nullptr;
    if (!dk || dk->getClass() != CLASS_DEATH_KNIGHT || !dk->IsAlive() || !dk->IsInMap(bot) ||
        dk->GetHealthPct() < DK_SILENCE_MIN_HEALTH || dk->HasAura(SPELL_ANTI_MAGIC_SHELL) ||
        !PlayerSpellReady(dk, SPELL_ANTI_MAGIC_SHELL) || IsCastLockedOut(dk) ||
        IsPoorPvpTargetFor(bot, dk, false))
        return false;

    SpellInfo const* silence =
        sSpellMgr->GetSpellInfo(botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "silencing shot")->Get());
    float const distance = bot->GetDistance(dk);
    return silence && distance >= DISARM_MIN_RANGE && distance <= silence->GetMaxRange(false, bot) &&
           !dk->IsImmunedToSpell(silence) && bot->IsWithinLOSInMap(dk);
}

// The pet's Roar of Recovery on the hunter below 70% mana.
inline bool RoarOfRecoveryDue(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!InPvp(botAI) || bot->getPowerType() != POWER_MANA ||
        bot->GetPowerPct(POWER_MANA) >= ROAR_OF_RECOVERY_MANA || bot->HasAura(SPELL_ROAR_OF_RECOVERY))
        return false;

    Pet* pet = FreeHunterPet(bot);
    if (!pet || !pet->HasSpell(SPELL_ROAR_OF_RECOVERY) || pet->HasSpellCooldown(SPELL_ROAR_OF_RECOVERY) ||
        pet->HasUnitState(UNIT_STATE_CASTING) || !pet->IsWithinDistInMap(bot, ROAR_OF_RECOVERY_RANGE) ||
        !pet->IsWithinLOSInMap(bot))
        return false;

    SpellInfo const* roar = sSpellMgr->GetSpellInfo(SPELL_ROAR_OF_RECOVERY);
    return roar && !pet->GetCharmInfo()->GetGlobalCooldownMgr().HasGlobalCooldown(roar);
}

// An enemy player within `range` of the bot (out-of-combat checks).
inline bool EnemyPlayerNear(PlayerbotAI* botAI, float range)
{
    Player* bot = botAI->GetBot();
    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get())
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (enemy && enemy->IsAlive() && enemy->IsInMap(bot) && enemy->IsHostileTo(bot) &&
            bot->GetDistance(enemy) <= range)
            return true;
    }

    return false;
}

// Between fights in a battleground / arena (out of combat, no enemy near): the Viper regen window.
inline bool ViperRegenWindow(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return !botAI->IsLegacyPvp() && bot->InBattleground() && bot->IsAlive() && !bot->IsInCombat() &&
           bot->getPowerType() == POWER_MANA && !EnemyPlayerNear(botAI, VIPER_BETWEEN_FIGHTS_ENEMY_RANGE);
}

inline bool ViperBetweenFightsDue(PlayerbotAI* botAI)
{
    return ViperRegenWindow(botAI) && Knows(botAI, "aspect of the viper") &&
           botAI->GetBot()->GetPowerPct(POWER_MANA) < VIPER_BETWEEN_FIGHTS_MANA &&
           !botAI->HasAura("aspect of the viper", botAI->GetBot());
}
}  // namespace ai::pvp::hunter

// ---- triggers ------------------------------------------------------------------------------------------------------

class PvpScorpidDisarmTrigger : public Trigger
{
public:
    PvpScorpidDisarmTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp scorpid disarm") {}

    bool IsActive() override
    {
        Unit* target = ai::pvp::hunter::FindDisarmTarget(botAI);
        return target && !ai::pvp::hunter::HasOwnScorpidSting(botAI, target);
    }
};

class PvpChimeraDisarmTrigger : public Trigger
{
public:
    PvpChimeraDisarmTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp chimera disarm") {}

    bool IsActive() override
    {
        return ai::pvp::hunter::HasOwnScorpidSting(botAI, ai::pvp::hunter::FindDisarmTarget(botAI));
    }
};

class PvpDeterrenceCancelSilenceTrigger : public Trigger
{
public:
    PvpDeterrenceCancelSilenceTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp deterrence cancel silence") {}

    bool IsActive() override { return ai::pvp::hunter::DeterrenceCancelForSilenceDue(botAI); }
};

class PvpSilencingShotDkTrigger : public Trigger
{
public:
    PvpSilencingShotDkTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp silencing shot dk") {}

    bool IsActive() override { return ai::pvp::hunter::SilenceDkDue(botAI); }
};

class PvpRoarOfRecoveryTrigger : public Trigger
{
public:
    PvpRoarOfRecoveryTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp roar of recovery") {}

    bool IsActive() override { return ai::pvp::hunter::RoarOfRecoveryDue(botAI); }
};

class PvpViperBetweenFightsTrigger : public Trigger
{
public:
    PvpViperBetweenFightsTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp viper between fights") {}

    bool IsActive() override { return ai::pvp::hunter::ViperBetweenFightsDue(botAI); }
};

// ---- actions -------------------------------------------------------------------------------------------------------

class CastScorpidStingOnDisarmAction : public CastSpellAction
{
public:
    CastScorpidStingOnDisarmAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "scorpid sting") {}

    std::string const getName() override { return "scorpid sting on disarm"; }
    Unit* GetTarget() override { return ai::pvp::hunter::FindDisarmTarget(botAI); }
    bool isUseful() override
    {
        Unit* target = GetTarget();
        return target && !ai::pvp::hunter::HasOwnScorpidSting(botAI, target) && CastSpellAction::isUseful();
    }
};

class CastChimeraShotOnDisarmAction : public CastSpellAction
{
public:
    CastChimeraShotOnDisarmAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "chimera shot") {}

    std::string const getName() override { return "chimera shot on disarm"; }
    Unit* GetTarget() override { return ai::pvp::hunter::FindDisarmTarget(botAI); }
    bool isUseful() override
    {
        Unit* target = GetTarget();
        return ai::pvp::hunter::HasOwnScorpidSting(botAI, target) && CastSpellAction::isUseful();
    }
};

class CancelDeterrenceAction : public Action
{
public:
    CancelDeterrenceAction(PlayerbotAI* botAI) : Action(botAI, "cancel deterrence") {}

    bool isUseful() override { return ai::pvp::hunter::DeterrenceCancelForSilenceDue(botAI); }
    bool Execute(Event /*event*/) override
    {
        bot->RemoveAurasDueToSpell(ai::pvp::SPELL_DETERRENCE);
        return true;
    }
};

// The pet casts Roar of Recovery on the hunter itself (a pet spell through PlayerbotAI::CastSpell only toggles its
// autocast).
class RoarOfRecoveryAction : public Action
{
public:
    RoarOfRecoveryAction(PlayerbotAI* botAI) : Action(botAI, "roar of recovery") {}

    bool isUseful() override { return getMSTime() >= nextTryMs && ai::pvp::hunter::RoarOfRecoveryDue(botAI); }
    bool Execute(Event /*event*/) override
    {
        Pet* pet = ai::pvp::hunter::RoarOfRecoveryDue(botAI) ? bot->GetPet() : nullptr;
        if (!pet)
            return false;

        if (pet->CastSpell(bot, ai::pvp::hunter::SPELL_ROAR_OF_RECOVERY, false) != SPELL_CAST_OK)
        {
            nextTryMs = getMSTime() + 1000;
            return false;
        }

        // A direct creature cast starts no cooldown (see PetControlOnMeleeAction): start it like the pet-cast opcode.
        pet->AddSpellCooldown(ai::pvp::hunter::SPELL_ROAR_OF_RECOVERY, 0, 0);
        return true;
    }

private:
    uint32 nextTryMs = 0;
};

#endif

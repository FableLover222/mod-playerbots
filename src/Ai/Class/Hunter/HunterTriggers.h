/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HUNTERTRIGGERS_H
#define PLAYERBOTS_HUNTERTRIGGERS_H

#include "CureTriggers.h"
#include "GenericTriggers.h"
#include "PlayerbotAI.h"
#include "Trigger.h"
#include <set>

class PlayerbotAI;

// Buff and Out of Combat Triggers

class HunterAspectOfTheDragonhawkTrigger : public BuffTrigger
{
public:
    HunterAspectOfTheDragonhawkTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "aspect of the dragonhawk") {}
    bool IsActive() override;
};

class HunterAspectOfTheWildTrigger : public BuffTrigger
{
public:
    HunterAspectOfTheWildTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "aspect of the wild") {}
};

class HunterAspectOfTheViperTrigger : public BuffTrigger
{
public:
    HunterAspectOfTheViperTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "aspect of the viper") {}
    bool IsActive() override;
};

class HunterAspectOfThePackTrigger : public BuffTrigger
{
public:
    HunterAspectOfThePackTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "aspect of the pack") {}
    bool IsActive() override;
};

class TrueshotAuraTrigger : public BuffTrigger
{
public:
    TrueshotAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "trueshot aura") {}
};

class NoTrackTrigger : public BuffTrigger
{
public:
    NoTrackTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "no track") {}
    bool IsActive() override;
};

class HunterLowAmmoTrigger : public AmmoCountTrigger
{
public:
    HunterLowAmmoTrigger(PlayerbotAI* botAI) : AmmoCountTrigger(botAI, "ammo", 1, 30) {}

    bool IsActive() override;
};

class HunterNoAmmoTrigger : public AmmoCountTrigger
{
public:
    HunterNoAmmoTrigger(PlayerbotAI* botAI) : AmmoCountTrigger(botAI, "ammo", 1, 10) {}
};

class HunterHasAmmoTrigger : public AmmoCountTrigger
{
public:
    HunterHasAmmoTrigger(PlayerbotAI* botAI) : AmmoCountTrigger(botAI, "ammo", 1, 10) {}

    bool IsActive() override;
};

// Cooldown Triggers

class RapidFireTrigger : public BoostTrigger
{
public:
    RapidFireTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "rapid fire") {}
};

class BestialWrathTrigger : public BuffTrigger
{
public:
    BestialWrathTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "bestial wrath") {}
};

class IntimidationTrigger : public BuffTrigger
{
public:
    IntimidationTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "intimidation") {}
};

class KillCommandTrigger : public BuffTrigger
{
public:
    KillCommandTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "kill command") {}
    bool IsActive() override;
};

class LockAndLoadTrigger : public BuffTrigger
{
public:
    LockAndLoadTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "lock and load") {}

    bool IsActive() override
    {
        // checkDuration=true skips the permanent passive talent aura, which is also named "Lock and Load";
        // without it the trigger was always active for a talented Survival hunter.
        return botAI->HasAura("lock and load", botAI->GetBot(), false, false, -1, true);
    }
};

// CC Triggers

class FreezingTrapTrigger : public HasCcTargetTrigger
{
public:
    FreezingTrapTrigger(PlayerbotAI* botAI) : HasCcTargetTrigger(botAI, "freezing trap") {}
};

class ConcussiveShotOnSnareTargetTrigger : public SnareTargetTrigger
{
public:
    ConcussiveShotOnSnareTargetTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "concussive shot") {}
};

class ScareBeastTrigger : public HasCcTargetTrigger
{
public:
    ScareBeastTrigger(PlayerbotAI* botAI) : HasCcTargetTrigger(botAI, "scare beast") {}
};

class SilencingShotTrigger : public InterruptSpellTrigger
{
public:
    SilencingShotTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "silencing shot") {}
};

class SilencingShotOnEnemyHealerTrigger : public InterruptEnemyHealerTrigger
{
public:
    SilencingShotOnEnemyHealerTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "silencing shot") {}
};

// DoT/Debuff Triggers

class HuntersMarkTrigger : public DebuffTrigger
{
public:
    HuntersMarkTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "hunter's mark", 1, true, 0.5f) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class ExplosiveShotTrigger : public DebuffTrigger
{
public:
    ExplosiveShotTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "explosive shot", 1, true) {}
    bool IsActive() override { return BuffTrigger::IsActive(); }
};

class BlackArrowTrigger : public DebuffTrigger
{
public:
    BlackArrowTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "black arrow", 1, true) {}
    bool IsActive() override;
};

class HunterNoStingsActiveTrigger : public DebuffTrigger
{
public:
    HunterNoStingsActiveTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "no stings") {}
    bool IsActive() override;
};

class SerpentStingOnAttackerTrigger : public DebuffOnAttackerTrigger
{
public:
    SerpentStingOnAttackerTrigger(PlayerbotAI* botAI) : DebuffOnAttackerTrigger(botAI, "serpent sting", true) {}
    bool IsActive() override;
};

// Damage/Combat Triggers

class AutoShotTrigger : public Trigger
{
public:
    AutoShotTrigger(PlayerbotAI* botAI) : Trigger(botAI, "auto shot") {}
};

class MisdirectionOnMainTankTrigger : public BuffOnMainTankTrigger
{
public:
    MisdirectionOnMainTankTrigger(PlayerbotAI* botAI) : BuffOnMainTankTrigger(botAI, "misdirection", true) {}
};

class TargetRemoveEnrageTrigger : public TargetAuraDispelTrigger
{
public:
    TargetRemoveEnrageTrigger(PlayerbotAI* botAI) : TargetAuraDispelTrigger(botAI, "tranquilizing shot", DISPEL_ENRAGE) {}
};

// PvE: any magic buff on the target. PvP: only a high-value one (ai::pvp::IsHighValueBuff), not every raid buff.
class TargetRemoveMagicTrigger : public TargetAuraDispelTrigger
{
public:
    TargetRemoveMagicTrigger(PlayerbotAI* botAI) : TargetAuraDispelTrigger(botAI, "tranquilizing shot", DISPEL_MAGIC) {}

    bool IsActive() override;
};

// ---- PvP (every trigger here checks ai::pvp::IsInPvpCombat) ----

// PvP targets shared by the triggers and actions below (nullptr = nothing to do).
Unit* FindScatteredForFreezingArrow(PlayerbotAI* botAI);  // enemy player disoriented by our Scatter Shot
Unit* FindPvpViperStingTarget(PlayerbotAI* botAI);         // enemy healer / caster with mana, no Viper Sting

// Our Scatter Shot on an enemy player -> follow up with Freezing Arrow on its spot (Scatter has its own DR).
class ScatterFreezingArrowTrigger : public Trigger
{
public:
    ScatterFreezingArrowTrigger(PlayerbotAI* botAI) : Trigger(botAI, "scatter freezing arrow") {}

    bool IsActive() override;
};

// An enemy player in melee on the hunter, not controlled -> Wing Clip / Disengage.
class HunterPvpMeleeTrigger : public Trigger
{
public:
    HunterPvpMeleeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "hunter pvp melee") {}

    bool IsActive() override;
};

// An enemy player near the hunter is rooted / snared / controlled -> run out of its reach.
class HunterKiteTrigger : public Trigger
{
public:
    HunterKiteTrigger(PlayerbotAI* botAI) : Trigger(botAI, "hunter kite melee") {}

    bool IsActive() override;
};

// An enemy player is on the hunter (within 25 yd, auto-attacking it) and not hard-controlled: Concussive Shot while
// it closes (5 yd minimum range), Disengage once it is slowed inside 8 yd.
class HunterMeleeClosingPvpTrigger : public Trigger
{
public:
    HunterMeleeClosingPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp hunter melee closing") {}

    bool IsActive() override;
};

// Rooted or snared with an enemy player on the hunter and the pet up -> Master's Call.
class MastersCallPvpTrigger : public Trigger
{
public:
    MastersCallPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp master's call") {}

    bool IsActive() override;
};

class ViperStingPvpTrigger : public Trigger
{
public:
    ViperStingPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp viper sting") {}

    bool IsActive() override;
};

class ImmolationTrapNoCdTrigger : public SpellNoCooldownTrigger
{
public:
    ImmolationTrapNoCdTrigger(PlayerbotAI* botAI) : SpellNoCooldownTrigger(botAI, "immolation trap") {}
};

BEGIN_TRIGGER(HuntersPetDeadTrigger, Trigger)
END_TRIGGER()

BEGIN_TRIGGER(HuntersPetLowHealthTrigger, Trigger)
END_TRIGGER()

BEGIN_TRIGGER(HuntersPetMediumHealthTrigger, Trigger)
END_TRIGGER()

BEGIN_TRIGGER(HunterPetNotHappy, Trigger)
END_TRIGGER()

class VolleyChannelCheckTrigger : public Trigger
{
public:
    VolleyChannelCheckTrigger(PlayerbotAI* botAI, uint32 minEnemies = 2)
        : Trigger(botAI, "volley channel check"), minEnemies(minEnemies)
    {
    }

    bool IsActive() override;

protected:
    uint32 minEnemies;
    static const std::set<uint32> VOLLEY_SPELL_IDS;
};

// ---- PvP round 2 (every trigger here checks ai::pvp::IsInPvpCombat) ----

// Player kill target in shooting range without any healing reduction: Aimed Shot (its 50% healing debuff).
class AimedShotPvpTrigger : public Trigger
{
public:
    AimedShotPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp aimed shot") {}

    bool IsActive() override;
};

// Druid in a beast form (Cat / Bear) on the hunter or a partner, not the kill target: Scare Beast it.
Unit* FindPvpScareBeastTarget(PlayerbotAI* botAI);

class ScareBeastPvpTrigger : public Trigger
{
public:
    ScareBeastPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp scare beast") {}

    bool IsActive() override;
};

// A polymorph / fear / cyclone / hex cast at the hunter about to land: Feign Death drops it.
class FeignDeathPvpTrigger : public Trigger
{
public:
    FeignDeathPvpTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp feign death") {}

    bool IsActive() override;
};

#endif

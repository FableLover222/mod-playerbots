/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HunterAiObjectContext.h"
#include "BeastMasteryHunterStrategy.h"
#include "GenericHunterNonCombatStrategy.h"
#include "GenericHunterStrategy.h"
#include "HunterActions.h"
#include "HunterBuffStrategies.h"
#include "HunterPvpCc.h"
#include "HunterPvpMove.h"
#include "HunterPvpGuide.h"
#include "HunterPvpVideo.h"
#include "HunterTriggers.h"
#include "MarksmanshipHunterStrategy.h"
#include "PvpBurst.h"
#include "NamedObjectContext.h"
#include "Playerbots.h"
#include "SurvivalHunterStrategy.h"

class HunterStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    HunterStrategyFactoryInternal()
    {
        creators["nc"] = &HunterStrategyFactoryInternal::nc;
        creators["pet"] = &HunterStrategyFactoryInternal::pet;
        creators["cc"] = &HunterStrategyFactoryInternal::cc;
        creators["trap weave"] = &HunterStrategyFactoryInternal::trap_weave;
        creators["bm"] = &HunterStrategyFactoryInternal::beast_mastery;
        creators["mm"] = &HunterStrategyFactoryInternal::marksmanship;
        creators["surv"] = &HunterStrategyFactoryInternal::survival;
        creators["aoe"] = &HunterStrategyFactoryInternal::aoe;
    }

private:
    static Strategy* nc(PlayerbotAI* botAI) { return new GenericHunterNonCombatStrategy(botAI); }
    static Strategy* pet(PlayerbotAI* botAI) { return new HunterPetStrategy(botAI); }
    static Strategy* cc(PlayerbotAI* botAI) { return new HunterCcStrategy(botAI); }
    static Strategy* trap_weave(PlayerbotAI* botAI) { return new HunterTrapWeaveStrategy(botAI); }
    static Strategy* beast_mastery(PlayerbotAI* botAI) { return new BeastMasteryHunterStrategy(botAI); }
    static Strategy* marksmanship(PlayerbotAI* botAI) { return new MarksmanshipHunterStrategy(botAI); }
    static Strategy* survival(PlayerbotAI* botAI) { return new SurvivalHunterStrategy(botAI); }
    static Strategy* aoe(PlayerbotAI* botAI) { return new AoEHunterStrategy(botAI); }
};

class HunterBuffStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    HunterBuffStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        creators["bspeed"] = &HunterBuffStrategyFactoryInternal::bspeed;
        creators["bdps"] = &HunterBuffStrategyFactoryInternal::bdps;
        creators["rnature"] = &HunterBuffStrategyFactoryInternal::rnature;
    }

private:
    static Strategy* bspeed(PlayerbotAI* botAI) { return new HunterBuffSpeedStrategy(botAI); }
    static Strategy* bdps(PlayerbotAI* botAI) { return new HunterBuffDpsStrategy(botAI); }
    static Strategy* rnature(PlayerbotAI* botAI) { return new HunterNatureResistanceStrategy(botAI); }
};

class HunterTriggerFactoryInternal : public NamedObjectContext<Trigger>
{
public:
    HunterTriggerFactoryInternal()
    {
        creators["black arrow"] = &HunterTriggerFactoryInternal::black_arrow;
        creators["no stings"] = &HunterTriggerFactoryInternal::NoStings;
        creators["hunters pet dead"] = &HunterTriggerFactoryInternal::hunters_pet_dead;
        creators["hunters pet low health"] = &HunterTriggerFactoryInternal::hunters_pet_low_health;
        creators["hunters pet medium health"] = &HunterTriggerFactoryInternal::hunters_pet_medium_health;
        creators["hunter's mark"] = &HunterTriggerFactoryInternal::hunters_mark;
        creators["freezing trap"] = &HunterTriggerFactoryInternal::freezing_trap;
        creators["rapid fire"] = &HunterTriggerFactoryInternal::rapid_fire;
        creators["aspect of the pack"] = &HunterTriggerFactoryInternal::aspect_of_the_pack;
        creators["aspect of the dragonhawk"] = &HunterTriggerFactoryInternal::aspect_of_the_dragonhawk;
        creators["aspect of the wild"] = &HunterTriggerFactoryInternal::aspect_of_the_wild;
        creators["aspect of the viper"] = &HunterTriggerFactoryInternal::aspect_of_the_viper;
        creators["trueshot aura"] = &HunterTriggerFactoryInternal::trueshot_aura;
        creators["no track"] = &HunterTriggerFactoryInternal::no_track;
        creators["serpent sting on attacker"] = &HunterTriggerFactoryInternal::serpent_sting_on_attacker;
        creators["pet not happy"] = &HunterTriggerFactoryInternal::pet_not_happy;
        creators["concussive shot on snare target"] = &HunterTriggerFactoryInternal::concussive_shot_on_snare_target;
        creators["scare beast"] = &HunterTriggerFactoryInternal::scare_beast;
        creators["low ammo"] = &HunterTriggerFactoryInternal::low_ammo;
        creators["no ammo"] = &HunterTriggerFactoryInternal::no_ammo;
        creators["has ammo"] = &HunterTriggerFactoryInternal::has_ammo;
        creators["misdirection on main tank"] = &HunterTriggerFactoryInternal::misdirection_on_main_tank;
        creators["tranquilizing shot enrage"] = &HunterTriggerFactoryInternal::remove_enrage;
        creators["tranquilizing shot magic"] = &HunterTriggerFactoryInternal::remove_magic;
        creators["immolation trap no cd"] = &HunterTriggerFactoryInternal::immolation_trap_no_cd;
        creators["kill command"] = &HunterTriggerFactoryInternal::kill_command;
        creators["explosive shot"] = &HunterTriggerFactoryInternal::explosive_shot;
        creators["lock and load"] = &HunterTriggerFactoryInternal::lock_and_load;
        creators["silencing shot"] = &HunterTriggerFactoryInternal::silencing_shot;
        creators["silencing shot on enemy healer"] = &HunterTriggerFactoryInternal::silencing_shot_on_enemy_healer;
        creators["pvp healer lockout silencing shot"] =
            &HunterTriggerFactoryInternal::pvp_healer_lockout_silencing_shot;
        creators["intimidation"] = &HunterTriggerFactoryInternal::intimidation;
        creators["volley channel check"] = &HunterTriggerFactoryInternal::volley_channel_check;
        creators["scatter freezing arrow"] = &HunterTriggerFactoryInternal::scatter_freezing_arrow;
        creators["hunter pvp melee"] = &HunterTriggerFactoryInternal::hunter_pvp_melee;
        creators["hunter kite melee"] = &HunterTriggerFactoryInternal::hunter_kite_melee;
        creators["pvp hunter melee closing"] = &HunterTriggerFactoryInternal::pvp_hunter_melee_closing;
        creators["pvp master's call"] = &HunterTriggerFactoryInternal::pvp_masters_call;
        creators["pvp viper sting"] = &HunterTriggerFactoryInternal::pvp_viper_sting;
        creators["pvp aimed shot"] = &HunterTriggerFactoryInternal::pvp_aimed_shot;
        creators["pvp scare beast"] = &HunterTriggerFactoryInternal::pvp_scare_beast;
        creators["pvp feign death"] = &HunterTriggerFactoryInternal::pvp_feign_death;
        creators["pvp hunter pet target"] = &HunterTriggerFactoryInternal::pvp_hunter_pet_target;
        creators["pvp pet control on melee"] = &HunterTriggerFactoryInternal::pvp_pet_control_on_melee;
        creators["pvp scatter shot on melee"] = &HunterTriggerFactoryInternal::pvp_scatter_shot_on_melee;
        creators["pvp freezing arrow on healer"] = &HunterTriggerFactoryInternal::pvp_freezing_arrow_on_healer;
        creators["pvp deterrence"] = &HunterTriggerFactoryInternal::pvp_deterrence;
        creators["pvp readiness"] = &HunterTriggerFactoryInternal::pvp_readiness;
        creators["pvp feign death stand up"] = &HunterTriggerFactoryInternal::pvp_feign_death_stand_up;
        creators["pvp wyvern sting"] = &HunterTriggerFactoryInternal::pvp_wyvern_sting;
        creators["pvp freezing arrow on stung"] = &HunterTriggerFactoryInternal::pvp_freezing_arrow_on_stung;
        creators["pvp frost trap melee"] = &HunterTriggerFactoryInternal::pvp_frost_trap_melee;
        creators["pvp snake trap melee"] = &HunterTriggerFactoryInternal::pvp_snake_trap_melee;
        creators["pvp disengage over trap"] = &HunterTriggerFactoryInternal::pvp_disengage_over_trap;
        creators["pvp critical disengage"] = &HunterTriggerFactoryInternal::pvp_critical_disengage;
        creators["pvp chimera shot"] = &HunterTriggerFactoryInternal::pvp_chimera_shot;
        creators["hunter pet growl off"] = &HunterTriggerFactoryInternal::hunter_pet_growl_off;
        creators["pvp readiness burst"] = &HunterTriggerFactoryInternal::pvp_readiness_burst;
        creators["pvp flare"] = &HunterTriggerFactoryInternal::pvp_flare;
        // v51 video tactics (HunterPvpVideo.h)
        creators["pvp silencing shot key cast"] = &HunterTriggerFactoryInternal::pvp_silencing_shot_key_cast;
        creators["pvp readiness silence"] = &HunterTriggerFactoryInternal::pvp_readiness_silence;
        creators["pvp readiness retrap"] = &HunterTriggerFactoryInternal::pvp_readiness_retrap;
        creators["pvp deterrence preempt"] = &HunterTriggerFactoryInternal::pvp_deterrence_preempt;
        creators["pvp snake trap execute"] = &HunterTriggerFactoryInternal::pvp_snake_trap_execute;
        creators["pvp tranquilizing shot freedom"] = &HunterTriggerFactoryInternal::pvp_tranquilizing_shot_freedom;
        creators["pvp roar of sacrifice"] = &HunterTriggerFactoryInternal::pvp_roar_of_sacrifice;
        creators["pvp hunter pet recall"] = &HunterTriggerFactoryInternal::pvp_hunter_pet_recall;
        // v52 (HunterPvpMove.h)
        creators["pvp hunter peel healer"] = &HunterTriggerFactoryInternal::pvp_hunter_peel_healer;
        creators["pvp freezing arrow on healer melee"] = &HunterTriggerFactoryInternal::pvp_freezing_arrow_on_healer_melee;
        creators["pvp hunter hold fire"] = &HunterTriggerFactoryInternal::pvp_hunter_hold_fire;
        // v61 (HunterPvpMove.h): fight a free full-speed melee in contact
        creators["pvp hunter melee contact"] = &HunterTriggerFactoryInternal::pvp_hunter_melee_contact;
        creators["pvp hunter pet release"] = &HunterTriggerFactoryInternal::pvp_hunter_pet_release;
        // v55 (HunterPvpGuide.h)
        creators["pvp scorpid disarm"] = &HunterTriggerFactoryInternal::pvp_scorpid_disarm;
        creators["pvp chimera disarm"] = &HunterTriggerFactoryInternal::pvp_chimera_disarm;
        creators["pvp deterrence cancel silence"] = &HunterTriggerFactoryInternal::pvp_deterrence_cancel_silence;
        creators["pvp silencing shot dk"] = &HunterTriggerFactoryInternal::pvp_silencing_shot_dk;
        creators["pvp roar of recovery"] = &HunterTriggerFactoryInternal::pvp_roar_of_recovery;
        creators["pvp viper between fights"] = &HunterTriggerFactoryInternal::pvp_viper_between_fights;
    }

private:
    static Trigger* auto_shot(PlayerbotAI* botAI) { return new AutoShotTrigger(botAI); }
    static Trigger* scare_beast(PlayerbotAI* botAI) { return new ScareBeastTrigger(botAI); }
    static Trigger* concussive_shot_on_snare_target(PlayerbotAI* botAI) {
        return new ConcussiveShotOnSnareTargetTrigger(botAI); }
    static Trigger* pet_not_happy(PlayerbotAI* botAI) { return new HunterPetNotHappy(botAI); }
    static Trigger* serpent_sting_on_attacker(PlayerbotAI* botAI) { return new SerpentStingOnAttackerTrigger(botAI); }
    static Trigger* trueshot_aura(PlayerbotAI* botAI) { return new TrueshotAuraTrigger(botAI); }
    static Trigger* no_track(PlayerbotAI* botAI) { return new NoTrackTrigger(botAI); }
    static Trigger* aspect_of_the_viper(PlayerbotAI* botAI) { return new HunterAspectOfTheViperTrigger(botAI); }
    static Trigger* black_arrow(PlayerbotAI* botAI) { return new BlackArrowTrigger(botAI); }
    static Trigger* NoStings(PlayerbotAI* botAI) { return new HunterNoStingsActiveTrigger(botAI); }
    static Trigger* hunters_pet_dead(PlayerbotAI* botAI) { return new HuntersPetDeadTrigger(botAI); }
    static Trigger* hunters_pet_low_health(PlayerbotAI* botAI) { return new HuntersPetLowHealthTrigger(botAI); }
    static Trigger* hunters_pet_medium_health(PlayerbotAI* botAI) { return new HuntersPetMediumHealthTrigger(botAI); }
    static Trigger* hunters_mark(PlayerbotAI* botAI) { return new HuntersMarkTrigger(botAI); }
    static Trigger* freezing_trap(PlayerbotAI* botAI) { return new FreezingTrapTrigger(botAI); }
    static Trigger* aspect_of_the_pack(PlayerbotAI* botAI) { return new HunterAspectOfThePackTrigger(botAI); }
    static Trigger* rapid_fire(PlayerbotAI* botAI) { return new RapidFireTrigger(botAI); }
    static Trigger* aspect_of_the_dragonhawk(PlayerbotAI* botAI) { return new HunterAspectOfTheDragonhawkTrigger(botAI); }
    static Trigger* aspect_of_the_wild(PlayerbotAI* botAI) { return new HunterAspectOfTheWildTrigger(botAI); }
    static Trigger* low_ammo(PlayerbotAI* botAI) { return new HunterLowAmmoTrigger(botAI); }
    static Trigger* no_ammo(PlayerbotAI* botAI) { return new HunterNoAmmoTrigger(botAI); }
    static Trigger* has_ammo(PlayerbotAI* botAI) { return new HunterHasAmmoTrigger(botAI); }
    static Trigger* misdirection_on_main_tank(PlayerbotAI* botAI) { return new MisdirectionOnMainTankTrigger(botAI); }
    static Trigger* remove_enrage(PlayerbotAI* botAI) { return new TargetRemoveEnrageTrigger(botAI); }
    static Trigger* remove_magic(PlayerbotAI* botAI) { return new TargetRemoveMagicTrigger(botAI); }
    static Trigger* immolation_trap_no_cd(PlayerbotAI* botAI) { return new ImmolationTrapNoCdTrigger(botAI); }
    static Trigger* kill_command(PlayerbotAI* botAI) { return new KillCommandTrigger(botAI); }
    static Trigger* explosive_shot(PlayerbotAI* botAI) { return new ExplosiveShotTrigger(botAI); }
    static Trigger* lock_and_load(PlayerbotAI* botAI) { return new LockAndLoadTrigger(botAI); }
    static Trigger* silencing_shot(PlayerbotAI* botAI) { return new SilencingShotTrigger(botAI); }
    static Trigger* silencing_shot_on_enemy_healer(PlayerbotAI* botAI)
    {
        return new SilencingShotOnEnemyHealerTrigger(botAI);
    }
    static Trigger* pvp_healer_lockout_silencing_shot(PlayerbotAI* botAI)
    {
        return new PvpHealerLockoutTrigger(botAI, "pvp healer lockout silencing shot", "silencing shot");
    }
    static Trigger* intimidation(PlayerbotAI* botAI) { return new IntimidationTrigger(botAI); }
    static Trigger* volley_channel_check(PlayerbotAI* botAI) { return new VolleyChannelCheckTrigger(botAI); }
    static Trigger* scatter_freezing_arrow(PlayerbotAI* botAI) { return new ScatterFreezingArrowTrigger(botAI); }
    static Trigger* hunter_pvp_melee(PlayerbotAI* botAI) { return new HunterPvpMeleeTrigger(botAI); }
    static Trigger* hunter_kite_melee(PlayerbotAI* botAI) { return new HunterKiteTrigger(botAI); }
    static Trigger* pvp_hunter_melee_closing(PlayerbotAI* botAI) { return new HunterMeleeClosingPvpTrigger(botAI); }
    static Trigger* pvp_masters_call(PlayerbotAI* botAI) { return new MastersCallPvpTrigger(botAI); }
    static Trigger* pvp_viper_sting(PlayerbotAI* botAI) { return new ViperStingPvpTrigger(botAI); }
    static Trigger* pvp_aimed_shot(PlayerbotAI* botAI) { return new AimedShotPvpTrigger(botAI); }
    static Trigger* pvp_chimera_shot(PlayerbotAI* botAI) { return new ChimeraShotPvpTrigger(botAI); }
    static Trigger* hunter_pet_growl_off(PlayerbotAI* botAI) { return new HunterPetGrowlOffTrigger(botAI); }
    static Trigger* pvp_readiness_burst(PlayerbotAI* botAI) { return new ReadinessBurstPvpTrigger(botAI); }
    static Trigger* pvp_flare(PlayerbotAI* botAI) { return new FlarePvpTrigger(botAI); }
    static Trigger* pvp_silencing_shot_key_cast(PlayerbotAI* botAI) { return new PvpSilencingShotKeyCastTrigger(botAI); }
    static Trigger* pvp_readiness_silence(PlayerbotAI* botAI) { return new PvpReadinessSilenceTrigger(botAI); }
    static Trigger* pvp_readiness_retrap(PlayerbotAI* botAI) { return new PvpReadinessRetrapTrigger(botAI); }
    static Trigger* pvp_deterrence_preempt(PlayerbotAI* botAI) { return new PvpDeterrencePreemptTrigger(botAI); }
    static Trigger* pvp_snake_trap_execute(PlayerbotAI* botAI) { return new PvpSnakeTrapExecuteTrigger(botAI); }
    static Trigger* pvp_tranquilizing_shot_freedom(PlayerbotAI* botAI)
    {
        return new PvpTranquilizingShotFreedomTrigger(botAI);
    }
    static Trigger* pvp_roar_of_sacrifice(PlayerbotAI* botAI) { return new PvpRoarOfSacrificeTrigger(botAI); }
    static Trigger* pvp_hunter_pet_recall(PlayerbotAI* botAI) { return new PvpHunterPetRecallTrigger(botAI); }
    static Trigger* pvp_hunter_peel_healer(PlayerbotAI* botAI) { return new PvpHunterPeelHealerTrigger(botAI); }
    static Trigger* pvp_freezing_arrow_on_healer_melee(PlayerbotAI* botAI)
    {
        return new PvpFreezingArrowHealerMeleeTrigger(botAI);
    }
    static Trigger* pvp_hunter_hold_fire(PlayerbotAI* botAI) { return new PvpHunterHoldFireTrigger(botAI); }
    static Trigger* pvp_hunter_melee_contact(PlayerbotAI* botAI) { return new PvpHunterMeleeContactTrigger(botAI); }
    static Trigger* pvp_hunter_pet_release(PlayerbotAI* botAI) { return new PvpHunterPetReleaseTrigger(botAI); }
    static Trigger* pvp_scorpid_disarm(PlayerbotAI* botAI) { return new PvpScorpidDisarmTrigger(botAI); }
    static Trigger* pvp_chimera_disarm(PlayerbotAI* botAI) { return new PvpChimeraDisarmTrigger(botAI); }
    static Trigger* pvp_deterrence_cancel_silence(PlayerbotAI* botAI)
    {
        return new PvpDeterrenceCancelSilenceTrigger(botAI);
    }
    static Trigger* pvp_silencing_shot_dk(PlayerbotAI* botAI) { return new PvpSilencingShotDkTrigger(botAI); }
    static Trigger* pvp_roar_of_recovery(PlayerbotAI* botAI) { return new PvpRoarOfRecoveryTrigger(botAI); }
    static Trigger* pvp_viper_between_fights(PlayerbotAI* botAI) { return new PvpViperBetweenFightsTrigger(botAI); }
    static Trigger* pvp_scare_beast(PlayerbotAI* botAI) { return new ScareBeastPvpTrigger(botAI); }
    static Trigger* pvp_feign_death(PlayerbotAI* botAI) { return new FeignDeathPvpTrigger(botAI); }
    static Trigger* pvp_hunter_pet_target(PlayerbotAI* botAI) { return new HunterPetTargetPvpTrigger(botAI); }
    static Trigger* pvp_pet_control_on_melee(PlayerbotAI* botAI) { return new PetControlOnMeleePvpTrigger(botAI); }
    static Trigger* pvp_scatter_shot_on_melee(PlayerbotAI* botAI) { return new ScatterShotOnMeleePvpTrigger(botAI); }
    static Trigger* pvp_freezing_arrow_on_healer(PlayerbotAI* botAI) { return new FreezingArrowOnHealerPvpTrigger(botAI); }
    static Trigger* pvp_deterrence(PlayerbotAI* botAI) { return new DeterrencePvpTrigger(botAI); }
    static Trigger* pvp_readiness(PlayerbotAI* botAI) { return new ReadinessPvpTrigger(botAI); }
    static Trigger* pvp_feign_death_stand_up(PlayerbotAI* botAI) { return new FeignDeathStandUpPvpTrigger(botAI); }
    static Trigger* pvp_wyvern_sting(PlayerbotAI* botAI)
    {
        return new PvpCcTrigger(botAI, "pvp wyvern sting", "wyvern sting", HunterPvpWyvernStingOptions());
    }
    static Trigger* pvp_freezing_arrow_on_stung(PlayerbotAI* botAI) { return new PvpFreezingArrowOnStungTrigger(botAI); }
    static Trigger* pvp_frost_trap_melee(PlayerbotAI* botAI)
    {
        return new PvpTrapAtFeetTrigger(botAI, "pvp frost trap melee", false);
    }
    static Trigger* pvp_snake_trap_melee(PlayerbotAI* botAI)
    {
        return new PvpTrapAtFeetTrigger(botAI, "pvp snake trap melee", true);
    }
    static Trigger* pvp_disengage_over_trap(PlayerbotAI* botAI)
    {
        return new PvpHunterDisengageTrigger(botAI, "pvp disengage over trap", false);
    }
    static Trigger* pvp_critical_disengage(PlayerbotAI* botAI)
    {
        return new PvpHunterDisengageTrigger(botAI, "pvp critical disengage", true);
    }
};

class HunterAiObjectContextInternal : public NamedObjectContext<Action>
{
public:
    HunterAiObjectContextInternal()
    {
        creators["auto shot"] = &HunterAiObjectContextInternal::auto_shot;
        creators["aimed shot"] = &HunterAiObjectContextInternal::aimed_shot;
        creators["chimera shot"] = &HunterAiObjectContextInternal::chimera_shot;
        creators["arcane shot"] = &HunterAiObjectContextInternal::arcane_shot;
        creators["concussive shot"] = &HunterAiObjectContextInternal::concussive_shot;
        creators["distracting shot"] = &HunterAiObjectContextInternal::distracting_shot;
        creators["multi-shot"] = &HunterAiObjectContextInternal::multi_shot;
        creators["volley"] = &HunterAiObjectContextInternal::volley;
        creators["serpent sting"] = &HunterAiObjectContextInternal::serpent_sting;
        creators["serpent sting on attacker"] = &HunterAiObjectContextInternal::serpent_sting_on_attacker;
        creators["wyvern sting"] = &HunterAiObjectContextInternal::wyvern_sting;
        creators["viper sting"] = &HunterAiObjectContextInternal::viper_sting;
        creators["scorpid sting"] = &HunterAiObjectContextInternal::scorpid_sting;
        creators["hunter's mark"] = &HunterAiObjectContextInternal::hunters_mark;
        creators["mend pet"] = &HunterAiObjectContextInternal::mend_pet;
        creators["kill command"] = &HunterAiObjectContextInternal::kill_command;
        creators["revive pet"] = &HunterAiObjectContextInternal::revive_pet;
        creators["call pet"] = &HunterAiObjectContextInternal::call_pet;
        creators["black arrow"] = &HunterAiObjectContextInternal::black_arrow;
        creators["freezing trap"] = &HunterAiObjectContextInternal::freezing_trap;
        // HunterCcStrategy queues "freezing trap on cc"; without this key it was a silent no-op.
        creators["freezing trap on cc"] = &HunterAiObjectContextInternal::freezing_trap;
        creators["rapid fire"] = &HunterAiObjectContextInternal::rapid_fire;
        creators["boost"] = &HunterAiObjectContextInternal::rapid_fire;
        creators["deterrence"] = &HunterAiObjectContextInternal::deterrence;
        creators["readiness"] = &HunterAiObjectContextInternal::readiness;
        creators["aspect of the hawk"] = &HunterAiObjectContextInternal::aspect_of_the_hawk;
        creators["aspect of the dragonhawk"] = &HunterAiObjectContextInternal::aspect_of_the_dragonhawk;
        creators["aspect of the monkey"] = &HunterAiObjectContextInternal::aspect_of_the_monkey;
        creators["aspect of the wild"] = &HunterAiObjectContextInternal::aspect_of_the_wild;
        creators["aspect of the viper"] = &HunterAiObjectContextInternal::aspect_of_the_viper;
        creators["aspect of the pack"] = &HunterAiObjectContextInternal::aspect_of_the_pack;
        creators["aspect of the cheetah"] = &HunterAiObjectContextInternal::aspect_of_the_cheetah;
        creators["trueshot aura"] = &HunterAiObjectContextInternal::trueshot_aura;
        creators["track humanoids"] = &HunterAiObjectContextInternal::track_humanoids;
        creators["feign death"] = &HunterAiObjectContextInternal::feign_death;
        creators["wing clip"] = &HunterAiObjectContextInternal::wing_clip;
        creators["raptor strike"] = &HunterAiObjectContextInternal::raptor_strike;
        creators["mongoose bite"] = &HunterAiObjectContextInternal::mongoose_bite;
        creators["feed pet"] = &HunterAiObjectContextInternal::feed_pet;
        creators["bestial wrath"] = &HunterAiObjectContextInternal::bestial_wrath;
        creators["scare beast"] = &HunterAiObjectContextInternal::scare_beast;
        creators["scare beast on cc"] = &HunterAiObjectContextInternal::scare_beast_on_cc;
        creators["tranquilizing shot"] = &HunterAiObjectContextInternal::tranquilizing_shot;
        creators["steady shot"] = &HunterAiObjectContextInternal::steady_shot;
        creators["kill shot"] = &HunterAiObjectContextInternal::kill_shot;
        creators["misdirection on main tank"] = &HunterAiObjectContextInternal::misdirection_on_main_tank;
        creators["silencing shot"] = &HunterAiObjectContextInternal::silencing_shot;
        creators["silencing shot on enemy healer"] = &HunterAiObjectContextInternal::silencing_shot_on_enemy_healer;
        creators["silencing shot on pvp lockout healer"] =
            &HunterAiObjectContextInternal::silencing_shot_on_pvp_lockout_healer;
        creators["disengage"] = &HunterAiObjectContextInternal::disengage;
        creators["immolation trap"] = &HunterAiObjectContextInternal::immolation_trap;
        creators["explosive trap"] = &HunterAiObjectContextInternal::explosive_trap;
        creators["explosive shot"] = &HunterAiObjectContextInternal::explosive_shot_base;  // local: Survival used "explosive shot" but only rank-named actions existed
        creators["explosive shot base"] = &HunterAiObjectContextInternal::explosive_shot_base;
        creators["explosive shot rank 4"] = &HunterAiObjectContextInternal::explosive_shot_rank_4;
        creators["explosive shot rank 3"] = &HunterAiObjectContextInternal::explosive_shot_rank_3;
        creators["explosive shot rank 2"] = &HunterAiObjectContextInternal::explosive_shot_rank_2;
        creators["explosive shot rank 1"] = &HunterAiObjectContextInternal::explosive_shot_rank_1;
        creators["intimidation"] = &HunterAiObjectContextInternal::intimidation;
        creators["freezing arrow on scattered"] = &HunterAiObjectContextInternal::freezing_arrow_on_scattered;
        creators["scatter shot on melee"] = &HunterAiObjectContextInternal::scatter_shot_on_melee;
        creators["freezing arrow on healer"] = &HunterAiObjectContextInternal::freezing_arrow_on_healer;
        creators["hunter pet attack pvp"] = &HunterAiObjectContextInternal::hunter_pet_attack_pvp;
        creators["hunter pet growl off"] = &HunterAiObjectContextInternal::hunter_pet_growl_off;
        creators["flare on stealth"] = &HunterAiObjectContextInternal::flare_on_stealth;
        // v51 video tactics (HunterPvpVideo.h)
        creators["silencing shot on key cast"] = &HunterAiObjectContextInternal::silencing_shot_on_key_cast;
        creators["deterrence preempt"] = &HunterAiObjectContextInternal::deterrence_preempt;
        creators["snake trap execute"] = &HunterAiObjectContextInternal::snake_trap_execute;
        creators["tranquilizing shot on freedom"] = &HunterAiObjectContextInternal::tranquilizing_shot_on_freedom;
        creators["roar of sacrifice on member"] = &HunterAiObjectContextInternal::roar_of_sacrifice_on_member;
        creators["hunter pet recall"] = &HunterAiObjectContextInternal::hunter_pet_recall;
        // v52 (HunterPvpMove.h)
        creators["freezing arrow on healer melee"] = &HunterAiObjectContextInternal::freezing_arrow_on_healer_melee;
        creators["pvp hunter hold fire"] = &HunterAiObjectContextInternal::pvp_hunter_hold_fire;
        // v61 (HunterPvpMove.h)
        creators["hunter melee contact"] = &HunterAiObjectContextInternal::hunter_melee_contact;
        creators["mongoose bite on melee"] = &HunterAiObjectContextInternal::mongoose_bite_on_melee;
        creators["raptor strike on melee"] = &HunterAiObjectContextInternal::raptor_strike_on_melee;
        creators["hunter pet release"] = &HunterAiObjectContextInternal::hunter_pet_release;
        // v55 (HunterPvpGuide.h)
        creators["scorpid sting on disarm"] = &HunterAiObjectContextInternal::scorpid_sting_on_disarm;
        creators["chimera shot on disarm"] = &HunterAiObjectContextInternal::chimera_shot_on_disarm;
        creators["cancel deterrence"] = &HunterAiObjectContextInternal::cancel_deterrence;
        creators["roar of recovery"] = &HunterAiObjectContextInternal::roar_of_recovery;
        creators["pet control on melee"] = &HunterAiObjectContextInternal::pet_control_on_melee;
        creators["feign death stand up"] = &HunterAiObjectContextInternal::feign_death_stand_up;
        creators["wyvern sting on pvp cc"] = &HunterAiObjectContextInternal::wyvern_sting_on_pvp_cc;
        creators["freezing arrow on stung"] = &HunterAiObjectContextInternal::freezing_arrow_on_stung;
        creators["frost trap at feet"] = &HunterAiObjectContextInternal::frost_trap_at_feet;
        creators["snake trap at feet"] = &HunterAiObjectContextInternal::snake_trap_at_feet;
        creators["disengage over trap"] = &HunterAiObjectContextInternal::disengage_over_trap;
        creators["critical disengage"] = &HunterAiObjectContextInternal::critical_disengage;
        creators["viper sting on healer"] = &HunterAiObjectContextInternal::viper_sting_on_healer;
        creators["wing clip on melee"] = &HunterAiObjectContextInternal::wing_clip_on_melee;
        creators["disengage from melee"] = &HunterAiObjectContextInternal::disengage_from_melee;
        creators["master's call"] = &HunterAiObjectContextInternal::masters_call;
        creators["hunter kite"] = &HunterAiObjectContextInternal::hunter_kite;
        creators["concussive shot on melee"] = &HunterAiObjectContextInternal::concussive_shot_on_melee;
        creators["scare beast on feral"] = &HunterAiObjectContextInternal::scare_beast_on_feral;
    }

private:
    static Action* scare_beast(PlayerbotAI* botAI) { return new CastScareBeastAction(botAI); }
    static Action* scare_beast_on_cc(PlayerbotAI* botAI) { return new CastScareBeastCcAction(botAI); }
    static Action* bestial_wrath(PlayerbotAI* botAI) { return new CastBestialWrathAction(botAI); }
    static Action* feed_pet(PlayerbotAI* botAI) { return new FeedPetAction(botAI); }
    static Action* feign_death(PlayerbotAI* botAI) { return new CastFeignDeathAction(botAI); }
    static Action* trueshot_aura(PlayerbotAI* botAI) { return new CastTrueshotAuraAction(botAI); }
    static Action* track_humanoids(PlayerbotAI* botAI) { return new CastBuffSpellAction(botAI, "track humanoids"); }
    static Action* auto_shot(PlayerbotAI* botAI) { return new CastAutoShotAction(botAI); }
    static Action* aimed_shot(PlayerbotAI* botAI) { return new CastAimedShotAction(botAI); }
    static Action* chimera_shot(PlayerbotAI* botAI) { return new CastChimeraShotAction(botAI); }
    static Action* arcane_shot(PlayerbotAI* botAI) { return new CastArcaneShotAction(botAI); }
    static Action* concussive_shot(PlayerbotAI* botAI) { return new CastConcussiveShotAction(botAI); }
    static Action* distracting_shot(PlayerbotAI* botAI) { return new CastDistractingShotAction(botAI); }
    static Action* multi_shot(PlayerbotAI* botAI) { return new CastMultiShotAction(botAI); }
    static Action* volley(PlayerbotAI* botAI) { return new CastVolleyAction(botAI); }
    static Action* serpent_sting(PlayerbotAI* botAI) { return new CastSerpentStingAction(botAI); }
    static Action* serpent_sting_on_attacker(PlayerbotAI* botAI) { return new CastSerpentStingOnAttackerAction(botAI); }
    static Action* wyvern_sting(PlayerbotAI* botAI) { return new CastWyvernStingAction(botAI); }
    static Action* viper_sting(PlayerbotAI* botAI) { return new CastViperStingAction(botAI); }
    static Action* scorpid_sting(PlayerbotAI* botAI) { return new CastScorpidStingAction(botAI); }
    static Action* hunters_mark(PlayerbotAI* botAI) { return new CastHuntersMarkAction(botAI); }
    static Action* mend_pet(PlayerbotAI* botAI) { return new CastMendPetAction(botAI); }
    static Action* kill_command(PlayerbotAI* botAI) { return new CastKillCommandAction(botAI); }
    static Action* revive_pet(PlayerbotAI* botAI) { return new CastRevivePetAction(botAI); }
    static Action* call_pet(PlayerbotAI* botAI) { return new CastCallPetAction(botAI); }
    static Action* black_arrow(PlayerbotAI* botAI) { return new CastBlackArrowAction(botAI); }
    static Action* freezing_trap(PlayerbotAI* botAI) { return new CastFreezingTrap(botAI); }
    static Action* rapid_fire(PlayerbotAI* botAI) { return new CastRapidFireAction(botAI); }
    static Action* deterrence(PlayerbotAI* botAI) { return new CastDeterrenceAction(botAI); }
    static Action* readiness(PlayerbotAI* botAI) { return new CastReadinessAction(botAI); }
    static Action* aspect_of_the_hawk(PlayerbotAI* botAI) { return new CastAspectOfTheHawkAction(botAI); }
    static Action* aspect_of_the_dragonhawk(PlayerbotAI* botAI) { return new CastAspectOfTheDragonhawkAction(botAI); }
    static Action* aspect_of_the_monkey(PlayerbotAI* botAI) { return new CastAspectOfTheMonkeyAction(botAI); }
    static Action* aspect_of_the_wild(PlayerbotAI* botAI) { return new CastAspectOfTheWildAction(botAI); }
    static Action* aspect_of_the_viper(PlayerbotAI* botAI) { return new CastAspectOfTheViperAction(botAI); }
    static Action* aspect_of_the_pack(PlayerbotAI* botAI) { return new CastAspectOfThePackAction(botAI); }
    static Action* aspect_of_the_cheetah(PlayerbotAI* botAI) { return new CastAspectOfTheCheetahAction(botAI); }
    static Action* wing_clip(PlayerbotAI* botAI) { return new CastWingClipAction(botAI); }
    static Action* raptor_strike(PlayerbotAI* botAI) { return new CastRaptorStrikeAction(botAI); }
    static Action* mongoose_bite(PlayerbotAI* botAI) { return new CastMongooseBiteAction(botAI); }
    static Action* tranquilizing_shot(PlayerbotAI* botAI) { return new CastTranquilizingShotAction(botAI); }
    static Action* steady_shot(PlayerbotAI* botAI) { return new CastSteadyShotAction(botAI); }
    static Action* kill_shot(PlayerbotAI* botAI) { return new CastKillShotAction(botAI); }
    static Action* misdirection_on_main_tank(PlayerbotAI* botAI) { return new CastMisdirectionOnMainTankAction(botAI); }
    static Action* silencing_shot(PlayerbotAI* botAI) { return new CastSilencingShotAction(botAI); }
    static Action* silencing_shot_on_enemy_healer(PlayerbotAI* botAI)
    {
        return new CastSilencingShotOnEnemyHealerAction(botAI);
    }
    static Action* silencing_shot_on_pvp_lockout_healer(PlayerbotAI* botAI)
    {
        return new CastPvpHealerLockoutAction(botAI, "silencing shot on pvp lockout healer", "silencing shot");
    }
    static Action* disengage(PlayerbotAI* botAI) { return new CastDisengageAction(botAI); }
    static Action* immolation_trap(PlayerbotAI* botAI) { return new CastImmolationTrapAction(botAI); }
    static Action* explosive_trap(PlayerbotAI* botAI) { return new CastExplosiveTrapAction(botAI); }
    static Action* explosive_shot_base(PlayerbotAI* botAI) { return new CastExplosiveShotBaseAction(botAI); }
    static Action* explosive_shot_rank_4(PlayerbotAI* botAI) { return new CastExplosiveShotRank4Action(botAI); }
    static Action* explosive_shot_rank_3(PlayerbotAI* botAI) { return new CastExplosiveShotRank3Action(botAI); }
    static Action* explosive_shot_rank_2(PlayerbotAI* botAI) { return new CastExplosiveShotRank2Action(botAI); }
    static Action* explosive_shot_rank_1(PlayerbotAI* botAI) { return new CastExplosiveShotRank1Action(botAI); }
    static Action* intimidation(PlayerbotAI* botAI) { return new CastIntimidationAction(botAI); }
    static Action* freezing_arrow_on_scattered(PlayerbotAI* botAI) { return new CastFreezingArrowOnScatteredAction(botAI); }
    static Action* scatter_shot_on_melee(PlayerbotAI* botAI) { return new CastScatterShotOnMeleeAction(botAI); }
    static Action* freezing_arrow_on_healer(PlayerbotAI* botAI) { return new CastFreezingArrowOnHealerAction(botAI); }
    static Action* hunter_pet_attack_pvp(PlayerbotAI* botAI) { return new HunterPetAttackPvpAction(botAI); }
    static Action* hunter_pet_growl_off(PlayerbotAI* botAI) { return new HunterPetGrowlOffAction(botAI); }
    static Action* flare_on_stealth(PlayerbotAI* botAI) { return new CastFlareOnStealthAction(botAI); }
    static Action* silencing_shot_on_key_cast(PlayerbotAI* botAI) { return new CastSilencingShotOnKeyCastAction(botAI); }
    static Action* deterrence_preempt(PlayerbotAI* botAI) { return new CastDeterrencePreemptAction(botAI); }
    static Action* snake_trap_execute(PlayerbotAI* botAI) { return new CastSnakeTrapExecuteAction(botAI); }
    static Action* tranquilizing_shot_on_freedom(PlayerbotAI* botAI)
    {
        return new CastTranquilizingShotOnFreedomAction(botAI);
    }
    static Action* roar_of_sacrifice_on_member(PlayerbotAI* botAI) { return new RoarOfSacrificeAction(botAI); }
    static Action* hunter_pet_recall(PlayerbotAI* botAI) { return new HunterPetRecallAction(botAI); }
    static Action* freezing_arrow_on_healer_melee(PlayerbotAI* botAI)
    {
        return new CastFreezingArrowOnHealerMeleeAction(botAI);
    }
    static Action* pvp_hunter_hold_fire(PlayerbotAI* botAI) { return new HunterHoldFireAction(botAI); }
    static Action* hunter_melee_contact(PlayerbotAI* botAI) { return new HunterMeleeContactAction(botAI); }
    static Action* mongoose_bite_on_melee(PlayerbotAI* botAI) { return new CastMongooseBiteOnMeleeAction(botAI); }
    static Action* raptor_strike_on_melee(PlayerbotAI* botAI) { return new CastRaptorStrikeOnMeleeAction(botAI); }
    static Action* hunter_pet_release(PlayerbotAI* botAI) { return new HunterPetReleaseAction(botAI); }
    static Action* scorpid_sting_on_disarm(PlayerbotAI* botAI) { return new CastScorpidStingOnDisarmAction(botAI); }
    static Action* chimera_shot_on_disarm(PlayerbotAI* botAI) { return new CastChimeraShotOnDisarmAction(botAI); }
    static Action* cancel_deterrence(PlayerbotAI* botAI) { return new CancelDeterrenceAction(botAI); }
    static Action* roar_of_recovery(PlayerbotAI* botAI) { return new RoarOfRecoveryAction(botAI); }
    static Action* pet_control_on_melee(PlayerbotAI* botAI) { return new PetControlOnMeleeAction(botAI); }
    static Action* feign_death_stand_up(PlayerbotAI* botAI) { return new FeignDeathStandUpAction(botAI); }
    static Action* wyvern_sting_on_pvp_cc(PlayerbotAI* botAI)
    {
        return new CastPvpCcAction(botAI, "wyvern sting on pvp cc", "wyvern sting", HunterPvpWyvernStingOptions());
    }
    static Action* freezing_arrow_on_stung(PlayerbotAI* botAI) { return new CastFreezingArrowOnStungAction(botAI); }
    static Action* frost_trap_at_feet(PlayerbotAI* botAI)
    {
        return new CastTrapAtFeetAction(botAI, "frost trap at feet", "frost trap", false);
    }
    static Action* snake_trap_at_feet(PlayerbotAI* botAI)
    {
        return new CastTrapAtFeetAction(botAI, "snake trap at feet", "snake trap", true);
    }
    static Action* disengage_over_trap(PlayerbotAI* botAI)
    {
        return new CastPvpHunterDisengageAction(botAI, "disengage over trap");
    }
    static Action* critical_disengage(PlayerbotAI* botAI)
    {
        return new CastPvpHunterDisengageAction(botAI, "critical disengage");
    }
    static Action* viper_sting_on_healer(PlayerbotAI* botAI) { return new CastViperStingOnHealerAction(botAI); }
    static Action* wing_clip_on_melee(PlayerbotAI* botAI) { return new CastWingClipOnMeleeAction(botAI); }
    static Action* disengage_from_melee(PlayerbotAI* botAI) { return new CastDisengageFromMeleeAction(botAI); }
    static Action* masters_call(PlayerbotAI* botAI) { return new CastMastersCallAction(botAI); }
    static Action* hunter_kite(PlayerbotAI* botAI) { return new HunterKiteAction(botAI); }
    static Action* concussive_shot_on_melee(PlayerbotAI* botAI) { return new CastConcussiveShotOnMeleeAction(botAI); }
    static Action* scare_beast_on_feral(PlayerbotAI* botAI) { return new CastScareBeastPvpAction(botAI); }
};

SharedNamedObjectContextList<Strategy> HunterAiObjectContext::sharedStrategyContexts;
SharedNamedObjectContextList<Action> HunterAiObjectContext::sharedActionContexts;
SharedNamedObjectContextList<Trigger> HunterAiObjectContext::sharedTriggerContexts;
SharedNamedObjectContextList<UntypedValue> HunterAiObjectContext::sharedValueContexts;

HunterAiObjectContext::HunterAiObjectContext(PlayerbotAI* botAI)
    : AiObjectContext(botAI, sharedStrategyContexts, sharedActionContexts, sharedTriggerContexts, sharedValueContexts)
{
}

void HunterAiObjectContext::BuildSharedContexts()
{
    BuildSharedStrategyContexts(sharedStrategyContexts);
    BuildSharedActionContexts(sharedActionContexts);
    BuildSharedTriggerContexts(sharedTriggerContexts);
    BuildSharedValueContexts(sharedValueContexts);
}

void HunterAiObjectContext::BuildSharedStrategyContexts(SharedNamedObjectContextList<Strategy>& strategyContexts)
{
    AiObjectContext::BuildSharedStrategyContexts(strategyContexts);
    strategyContexts.Add(new HunterStrategyFactoryInternal());
    strategyContexts.Add(new HunterBuffStrategyFactoryInternal());
}

void HunterAiObjectContext::BuildSharedActionContexts(SharedNamedObjectContextList<Action>& actionContexts)
{
    AiObjectContext::BuildSharedActionContexts(actionContexts);
    actionContexts.Add(new HunterAiObjectContextInternal());
}

void HunterAiObjectContext::BuildSharedTriggerContexts(SharedNamedObjectContextList<Trigger>& triggerContexts)
{
    AiObjectContext::BuildSharedTriggerContexts(triggerContexts);
    triggerContexts.Add(new HunterTriggerFactoryInternal());
}

void HunterAiObjectContext::BuildSharedValueContexts(SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    AiObjectContext::BuildSharedValueContexts(valueContexts);
}

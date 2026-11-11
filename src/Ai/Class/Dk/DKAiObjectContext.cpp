/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DKAiObjectContext.h"
#include "BloodDKStrategy.h"
#include "DKActions.h"
#include "DKTriggers.h"
#include "DeathKnightPullStrategy.h"
#include "FrostDKStrategy.h"
#include "GenericDKNonCombatStrategy.h"
#include "GenericTriggers.h"
#include "Playerbots.h"
#include "UnholyDKStrategy.h"

class DeathKnightStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    DeathKnightStrategyFactoryInternal()
    {
        creators["nc"] = &DeathKnightStrategyFactoryInternal::nc;
        creators["pull"] = &DeathKnightStrategyFactoryInternal::pull;
        creators["frost aoe"] = &DeathKnightStrategyFactoryInternal::frost_aoe;
        creators["unholy aoe"] = &DeathKnightStrategyFactoryInternal::unholy_aoe;
    }

private:
    static Strategy* nc(PlayerbotAI* botAI) { return new GenericDKNonCombatStrategy(botAI); }
    static Strategy* pull(PlayerbotAI* botAI) { return new DeathKnightPullStrategy(botAI); }
    static Strategy* frost_aoe(PlayerbotAI* botAI) { return new FrostDKAoeStrategy(botAI); }
    static Strategy* unholy_aoe(PlayerbotAI* botAI) { return new UnholyDKAoeStrategy(botAI); }
};

class DeathKnightCombatStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    DeathKnightCombatStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        creators["tank"] = &DeathKnightCombatStrategyFactoryInternal::blood;
        creators["blood"] = &DeathKnightCombatStrategyFactoryInternal::blood;
        creators["frost"] = &DeathKnightCombatStrategyFactoryInternal::frost_dps;
        creators["unholy"] = &DeathKnightCombatStrategyFactoryInternal::unholy_dps;
    }

private:
    static Strategy* tank(PlayerbotAI* botAI) { return new BloodDKStrategy(botAI); }
    static Strategy* blood(PlayerbotAI* botAI) { return new BloodDKStrategy(botAI); }
    static Strategy* frost_dps(PlayerbotAI* botAI) { return new FrostDKStrategy(botAI); }
    static Strategy* unholy_dps(PlayerbotAI* botAI) { return new UnholyDKStrategy(botAI); }
};

class DeathKnightTriggerFactoryInternal : public NamedObjectContext<Trigger>
{
public:
    DeathKnightTriggerFactoryInternal()
    {
        creators["bone shield"] = &DeathKnightTriggerFactoryInternal::bone_shield;
        creators["rune strike"] = &DeathKnightTriggerFactoryInternal::rune_strike_ready;  // local: Blood strategy used it, never registered
        creators["obliterate ready"] = &DeathKnightTriggerFactoryInternal::obliterate_ready;
        creators["frost strike ready"] = &DeathKnightTriggerFactoryInternal::frost_strike_ready;
        creators["heart strike ready"] = &DeathKnightTriggerFactoryInternal::heart_strike_ready;
        creators["pestilence glyph"] = &DeathKnightTriggerFactoryInternal::pestilence_glyph;
        creators["blood strike"] = &DeathKnightTriggerFactoryInternal::blood_strike;
        creators["plague strike"] = &DeathKnightTriggerFactoryInternal::plague_strike;
        creators["plague strike on attacker"] = &DeathKnightTriggerFactoryInternal::plague_strike_on_attacker;
        creators["icy touch"] = &DeathKnightTriggerFactoryInternal::icy_touch;
        creators["icy touch 3s"] = &DeathKnightTriggerFactoryInternal::icy_touch_3s;
        creators["dd cd and icy touch 3s"] = &DeathKnightTriggerFactoryInternal::dd_cd_and_icy_touch_3s;
        creators["death coil"] = &DeathKnightTriggerFactoryInternal::death_coil;
        creators["icy touch on attacker"] = &DeathKnightTriggerFactoryInternal::icy_touch_on_attacker;
        creators["improved icy talons"] = &DeathKnightTriggerFactoryInternal::improved_icy_talons;
        creators["plague strike"] = &DeathKnightTriggerFactoryInternal::plague_strike;
        creators["plague strike 3s"] = &DeathKnightTriggerFactoryInternal::plague_strike_3s;
        creators["dd cd and plague strike 3s"] = &DeathKnightTriggerFactoryInternal::dd_cd_and_plague_strike_3s;
        creators["horn of winter"] = &DeathKnightTriggerFactoryInternal::horn_of_winter;
        creators["mind freeze"] = &DeathKnightTriggerFactoryInternal::mind_freeze;
        creators["mind freeze on enemy healer"] = &DeathKnightTriggerFactoryInternal::mind_freeze_on_enemy_healer;
        creators["strangulate"] = &DeathKnightTriggerFactoryInternal::strangulate;
        creators["strangulate on enemy healer"] = &DeathKnightTriggerFactoryInternal::strangulate_on_enemy_healer;
        creators["blood tap"] = &DeathKnightTriggerFactoryInternal::blood_tap;
        creators["raise dead"] = &DeathKnightTriggerFactoryInternal::raise_dead;
        creators["chains of ice"] = &DeathKnightTriggerFactoryInternal::chains_of_ice;
        creators["unbreakable armor"] = &DeathKnightTriggerFactoryInternal::unbreakable_armor;
        creators["high blood rune"] = &DeathKnightTriggerFactoryInternal::high_blood_rune;
        creators["high frost rune"] = &DeathKnightTriggerFactoryInternal::high_frost_rune;
        creators["high unholy rune"] = &DeathKnightTriggerFactoryInternal::high_unholy_rune;
        creators["no rune"] = &DeathKnightTriggerFactoryInternal::no_rune;
        creators["freezing fog"] = &DeathKnightTriggerFactoryInternal::freezing_fog;
        creators["no desolation"] = &DeathKnightTriggerFactoryInternal::no_desolation;
        creators["dd cd and no desolation"] = &DeathKnightTriggerFactoryInternal::dd_cd_and_no_desolation;
        creators["death and decay cooldown"] = &DeathKnightTriggerFactoryInternal::death_and_decay_cooldown;
        creators["army of the dead"] = &DeathKnightTriggerFactoryInternal::army_of_the_dead;
        creators["hysteria no cd"] = &DeathKnightTriggerFactoryInternal::hysteria_no_cd;
        creators["anti magic shell"] = &DeathKnightTriggerFactoryInternal::anti_magic_shell;
        creators["icebound fortitude stunned"] = &DeathKnightTriggerFactoryInternal::icebound_fortitude_stunned;
        creators["lichborne incoming cc"] = &DeathKnightTriggerFactoryInternal::lichborne_incoming_cc;
        creators["lichborne low health"] = &DeathKnightTriggerFactoryInternal::lichborne_low_health;
        creators["lichborne heal"] = &DeathKnightTriggerFactoryInternal::lichborne_heal;
        creators["gnaw"] = &DeathKnightTriggerFactoryInternal::gnaw;
        creators["pvp ghoul target"] = &DeathKnightTriggerFactoryInternal::pvp_ghoul_target;
        creators["pvp scourge strike"] = &DeathKnightTriggerFactoryInternal::pvp_scourge_strike;
        creators["death grip kill target"] = &DeathKnightTriggerFactoryInternal::death_grip_kill_target;
        creators["killing machine proc"] = &DeathKnightTriggerFactoryInternal::killing_machine_proc;
        creators["chains of ice kill target"] = &DeathKnightTriggerFactoryInternal::chains_of_ice_kill_target;
        creators["hungering cold pvp"] = &DeathKnightTriggerFactoryInternal::hungering_cold_pvp;
        creators["deathchill kill window"] = &DeathKnightTriggerFactoryInternal::deathchill_kill_window;
        creators["anti magic zone on party"] = &DeathKnightTriggerFactoryInternal::anti_magic_zone_on_party;
        creators["pvp mind freeze"] = &DeathKnightTriggerFactoryInternal::pvp_mind_freeze;
        creators["pvp death grip interrupt"] = &DeathKnightTriggerFactoryInternal::pvp_death_grip_interrupt;
        creators["mind freeze interrupt"] = &DeathKnightTriggerFactoryInternal::mind_freeze_interrupt;
        creators["strangulate interrupt"] = &DeathKnightTriggerFactoryInternal::strangulate_interrupt;
        creators["pvp death coil kited"] = &DeathKnightTriggerFactoryInternal::pvp_death_coil_kited;
    }

private:
    static Trigger* bone_shield(PlayerbotAI* botAI) { return new BoneShieldTrigger(botAI); }
    static Trigger* pestilence_glyph(PlayerbotAI* botAI) { return new PestilenceGlyphTrigger(botAI); }
    static Trigger* blood_strike(PlayerbotAI* botAI) { return new BloodStrikeTrigger(botAI); }
    static Trigger* rune_strike_ready(PlayerbotAI* botAI) { return new RuneStrikeTrigger(botAI); }
    static Trigger* obliterate_ready(PlayerbotAI* botAI) { return new SpellCanBeCastTrigger(botAI, "obliterate"); }
    static Trigger* frost_strike_ready(PlayerbotAI* botAI) { return new SpellCanBeCastTrigger(botAI, "frost strike"); }
    static Trigger* heart_strike_ready(PlayerbotAI* botAI) { return new SpellCanBeCastTrigger(botAI, "heart strike"); }
    static Trigger* plague_strike(PlayerbotAI* botAI) { return new PlagueStrikeDebuffTrigger(botAI); }
    static Trigger* plague_strike_3s(PlayerbotAI* botAI) { return new PlagueStrike3sDebuffTrigger(botAI); }
    static Trigger* dd_cd_and_plague_strike_3s(PlayerbotAI* botAI)
    {
        return new TwoTriggers(botAI, "death and decay cooldown", "plague strike 3s");
    }
    static Trigger* plague_strike_on_attacker(PlayerbotAI* botAI)
    {
        return new PlagueStrikeDebuffOnAttackerTrigger(botAI);
    }
    static Trigger* icy_touch(PlayerbotAI* botAI) { return new IcyTouchDebuffTrigger(botAI); }
    static Trigger* icy_touch_3s(PlayerbotAI* botAI) { return new IcyTouch3sDebuffTrigger(botAI); }
    static Trigger* dd_cd_and_icy_touch_3s(PlayerbotAI* botAI)
    {
        return new TwoTriggers(botAI, "death and decay cooldown", "icy touch 3s");
    }
    static Trigger* death_coil(PlayerbotAI* botAI) { return new DeathCoilTrigger(botAI); }
    static Trigger* icy_touch_on_attacker(PlayerbotAI* botAI) { return new IcyTouchDebuffOnAttackerTrigger(botAI); }
    static Trigger* improved_icy_talons(PlayerbotAI* botAI) { return new ImprovedIcyTalonsTrigger(botAI); }
    static Trigger* horn_of_winter(PlayerbotAI* botAI) { return new HornOfWinterTrigger(botAI); }
    static Trigger* mind_freeze(PlayerbotAI* botAI) { return new MindFreezeInterruptSpellTrigger(botAI); }
    static Trigger* mind_freeze_on_enemy_healer(PlayerbotAI* botAI)
    {
        return new MindFreezeOnEnemyHealerTrigger(botAI);
    }
    static Trigger* strangulate(PlayerbotAI* botAI) { return new StrangulateInterruptSpellTrigger(botAI); }
    static Trigger* strangulate_on_enemy_healer(PlayerbotAI* botAI)
    {
        return new StrangulateOnEnemyHealerTrigger(botAI);
    }
    static Trigger* blood_tap(PlayerbotAI* botAI) { return new BloodTapTrigger(botAI); }
    static Trigger* raise_dead(PlayerbotAI* botAI) { return new RaiseDeadTrigger(botAI); }
    static Trigger* chains_of_ice(PlayerbotAI* botAI) { return new ChainsOfIceSnareTrigger(botAI); }
    static Trigger* unbreakable_armor(PlayerbotAI* botAI) { return new UnbreakableArmorTrigger(botAI); }
    static Trigger* high_blood_rune(PlayerbotAI* botAI) { return new HighBloodRuneTrigger(botAI); }
    static Trigger* high_frost_rune(PlayerbotAI* botAI) { return new HighFrostRuneTrigger(botAI); }
    static Trigger* high_unholy_rune(PlayerbotAI* botAI) { return new HighUnholyRuneTrigger(botAI); }
    static Trigger* no_rune(PlayerbotAI* botAI) { return new NoRuneTrigger(botAI); }
    static Trigger* freezing_fog(PlayerbotAI* botAI) { return new FreezingFogTrigger(botAI); }
    static Trigger* no_desolation(PlayerbotAI* botAI) { return new DesolationTrigger(botAI); }
    static Trigger* dd_cd_and_no_desolation(PlayerbotAI* botAI)
    {
        return new TwoTriggers(botAI, "death and decay cooldown", "no desolation");
    }
    static Trigger* death_and_decay_cooldown(PlayerbotAI* botAI) { return new DeathAndDecayCooldownTrigger(botAI); }
    static Trigger* army_of_the_dead(PlayerbotAI* botAI) { return new ArmyOfTheDeadTrigger(botAI); }
    static Trigger* hysteria_no_cd(PlayerbotAI* botAI) { return new HysteriaNoCooldownTrigger(botAI); }
    static Trigger* anti_magic_shell(PlayerbotAI* botAI) { return new AntiMagicShellTrigger(botAI); }
    static Trigger* icebound_fortitude_stunned(PlayerbotAI* botAI)
    {
        return new IceboundFortitudeStunnedTrigger(botAI);
    }
    static Trigger* lichborne_incoming_cc(PlayerbotAI* botAI) { return new LichborneIncomingCcTrigger(botAI); }
    static Trigger* lichborne_low_health(PlayerbotAI* botAI) { return new LichborneLowHealthTrigger(botAI); }
    static Trigger* lichborne_heal(PlayerbotAI* botAI) { return new LichborneHealTrigger(botAI); }
    static Trigger* gnaw(PlayerbotAI* botAI) { return new GnawTrigger(botAI); }
    static Trigger* pvp_ghoul_target(PlayerbotAI* botAI) { return new GhoulTargetPvpTrigger(botAI); }
    static Trigger* pvp_scourge_strike(PlayerbotAI* botAI) { return new PvpScourgeStrikeTrigger(botAI); }
    static Trigger* death_grip_kill_target(PlayerbotAI* botAI) { return new DeathGripKillTargetTrigger(botAI); }
    static Trigger* killing_machine_proc(PlayerbotAI* botAI) { return new KillingMachineProcTrigger(botAI); }
    static Trigger* chains_of_ice_kill_target(PlayerbotAI* botAI) { return new ChainsOfIceKillTargetTrigger(botAI); }
    static Trigger* hungering_cold_pvp(PlayerbotAI* botAI) { return new HungeringColdPvpTrigger(botAI); }
    static Trigger* deathchill_kill_window(PlayerbotAI* botAI) { return new DeathchillKillWindowTrigger(botAI); }
    static Trigger* anti_magic_zone_on_party(PlayerbotAI* botAI) { return new AntiMagicZoneOnPartyTrigger(botAI); }
    static Trigger* pvp_mind_freeze(PlayerbotAI* botAI) { return new MindFreezePvpTrigger(botAI); }
    static Trigger* pvp_death_grip_interrupt(PlayerbotAI* botAI) { return new DeathGripInterruptPvpTrigger(botAI); }
    static Trigger* mind_freeze_interrupt(PlayerbotAI* botAI)
    {
        return new DkInterruptTrigger(botAI, "mind freeze interrupt", "mind freeze");
    }
    static Trigger* strangulate_interrupt(PlayerbotAI* botAI)
    {
        return new DkInterruptTrigger(botAI, "strangulate interrupt", "strangulate");
    }
    static Trigger* pvp_death_coil_kited(PlayerbotAI* botAI) { return new DeathCoilKitedPvpTrigger(botAI); }
};

class DeathKnightAiObjectContextInternal : public NamedObjectContext<Action>
{
public:
    DeathKnightAiObjectContextInternal()
    {
        // Unholy
        creators["bone shield"] = &DeathKnightAiObjectContextInternal::bone_shield;
        creators["plague strike"] = &DeathKnightAiObjectContextInternal::plague_strike;
        creators["plague strike on attacker"] = &DeathKnightAiObjectContextInternal::plague_strike_on_attacker;
        creators["death grip"] = &DeathKnightAiObjectContextInternal::death_grip;
        creators["death coil"] = &DeathKnightAiObjectContextInternal::death_coil;
        creators["death strike"] = &DeathKnightAiObjectContextInternal::death_strike;
        creators["unholy blight"] = &DeathKnightAiObjectContextInternal::unholy_blight;
        creators["scourge strike"] = &DeathKnightAiObjectContextInternal::scourge_strike;
        creators["death and decay"] = &DeathKnightAiObjectContextInternal::death_and_decay;
        creators["unholy presence"] = &DeathKnightAiObjectContextInternal::unholy_presence;
        creators["raise dead"] = &DeathKnightAiObjectContextInternal::raise_dead;
        creators["army of the dead"] = &DeathKnightAiObjectContextInternal::army_of_the_dead;
        creators["summon gargoyle"] = &DeathKnightAiObjectContextInternal::summon_gargoyle;
        creators["anti magic shell"] = &DeathKnightAiObjectContextInternal::anti_magic_shell;
        creators["anti magic zone"] = &DeathKnightAiObjectContextInternal::anti_magic_zone;
        creators["ghoul frenzy"] = &DeathKnightAiObjectContextInternal::ghoul_frenzy;
        creators["corpse explosion"] = &DeathKnightAiObjectContextInternal::corpse_explosion;
        // Frost
        creators["icy touch"] = &DeathKnightAiObjectContextInternal::icy_touch;
        creators["icy touch on attacker"] = &DeathKnightAiObjectContextInternal::icy_touch_on_attacker;
        creators["obliterate"] = &DeathKnightAiObjectContextInternal::obliterate;
        creators["howling blast"] = &DeathKnightAiObjectContextInternal::howling_blast;
        creators["frost strike"] = &DeathKnightAiObjectContextInternal::frost_strike;
        creators["chains of ice"] = &DeathKnightAiObjectContextInternal::chains_of_ice;
        creators["rune strike"] = &DeathKnightAiObjectContextInternal::rune_strike;
        // creators["icy clutch"] = &DeathKnightAiObjectContextInternal::icy_clutch;
        creators["horn of winter"] = &DeathKnightAiObjectContextInternal::horn_of_winter;
        creators["killing machine"] = &DeathKnightAiObjectContextInternal::killing_machine;
        creators["frost presence"] = &DeathKnightAiObjectContextInternal::frost_presence;
        creators["deathchill"] = &DeathKnightAiObjectContextInternal::deathchill;
        creators["icebound fortitude"] = &DeathKnightAiObjectContextInternal::icebound_fortitude;
        creators["mind freeze"] = &DeathKnightAiObjectContextInternal::mind_freeze;
        creators["empower rune weapon"] = &DeathKnightAiObjectContextInternal::empower_rune_weapon;
        creators["hungering cold"] = &DeathKnightAiObjectContextInternal::hungering_cold;
        creators["unbreakable armor"] = &DeathKnightAiObjectContextInternal::unbreakable_armor;
        creators["improved icy talons"] = &DeathKnightAiObjectContextInternal::improved_icy_talons;
        // blood
        creators["blood strike"] = &DeathKnightAiObjectContextInternal::blood_strike;
        creators["blood tap"] = &DeathKnightAiObjectContextInternal::blood_tap;
        creators["pestilence"] = &DeathKnightAiObjectContextInternal::pestilence;
        creators["strangulate"] = &DeathKnightAiObjectContextInternal::strangulate;
        creators["blood boil"] = &DeathKnightAiObjectContextInternal::blood_boil;
        creators["heart strike"] = &DeathKnightAiObjectContextInternal::heart_strike;
        creators["mark of_blood"] = &DeathKnightAiObjectContextInternal::mark_of_blood;
        creators["blood presence"] = &DeathKnightAiObjectContextInternal::blood_presence;
        creators["rune tap"] = &DeathKnightAiObjectContextInternal::rune_tap;
        creators["vampiric blood"] = &DeathKnightAiObjectContextInternal::vampiric_blood;
        creators["death pact"] = &DeathKnightAiObjectContextInternal::death_pact;
        creators["death rune_mastery"] = &DeathKnightAiObjectContextInternal::death_rune_mastery;
        creators["hysteria"] = &DeathKnightAiObjectContextInternal::hysteria;
        creators["dancing rune weapon"] = &DeathKnightAiObjectContextInternal::dancing_rune_weapon;
        creators["dark command"] = &DeathKnightAiObjectContextInternal::dark_command;
        creators["lichborne"] = &DeathKnightAiObjectContextInternal::lichborne;
        creators["death coil on self"] = &DeathKnightAiObjectContextInternal::death_coil_on_self;
        creators["strangulate on enemy healer"] = &DeathKnightAiObjectContextInternal::strangulate_on_enemy_healer;
        creators["gnaw"] = &DeathKnightAiObjectContextInternal::gnaw;
        creators["ghoul attack pvp"] = &DeathKnightAiObjectContextInternal::ghoul_attack_pvp;
        creators["mind freeze on enemy healer"] = &DeathKnightAiObjectContextInternal::mind_freeze_on_enemy_healer;
        creators["deathchill burst"] = &DeathKnightAiObjectContextInternal::deathchill_burst;
        creators["anti magic zone on party"] = &DeathKnightAiObjectContextInternal::anti_magic_zone_on_party;
        creators["death grip interrupt"] = &DeathKnightAiObjectContextInternal::death_grip_interrupt;
        creators["mind freeze on interrupt target"] = &DeathKnightAiObjectContextInternal::mind_freeze_on_interrupt_target;
        creators["strangulate on interrupt target"] = &DeathKnightAiObjectContextInternal::strangulate_on_interrupt_target;
    }

private:
    // Unholy
    static Action* bone_shield(PlayerbotAI* botAI) { return new CastBoneShieldAction(botAI); }
    static Action* plague_strike(PlayerbotAI* botAI) { return new CastPlagueStrikeAction(botAI); }
    static Action* plague_strike_on_attacker(PlayerbotAI* botAI) { return new CastPlagueStrikeOnAttackerAction(botAI); }
    static Action* death_grip(PlayerbotAI* botAI) { return new CastDeathGripAction(botAI); }
    static Action* death_coil(PlayerbotAI* botAI) { return new CastDeathCoilAction(botAI); }
    static Action* death_strike(PlayerbotAI* botAI) { return new CastDeathStrikeAction(botAI); }
    static Action* unholy_blight(PlayerbotAI* botAI) { return new CastUnholyBlightAction(botAI); }
    static Action* scourge_strike(PlayerbotAI* botAI) { return new CastScourgeStrikeAction(botAI); }
    static Action* death_and_decay(PlayerbotAI* botAI) { return new CastDeathAndDecayAction(botAI); }
    static Action* unholy_presence(PlayerbotAI* botAI) { return new CastUnholyPresenceAction(botAI); }
    static Action* raise_dead(PlayerbotAI* botAI) { return new CastRaiseDeadAction(botAI); }
    static Action* army_of_the_dead(PlayerbotAI* botAI) { return new CastArmyOfTheDeadAction(botAI); }
    static Action* summon_gargoyle(PlayerbotAI* botAI) { return new CastSummonGargoyleAction(botAI); }
    static Action* anti_magic_shell(PlayerbotAI* botAI) { return new CastAntiMagicShellAction(botAI); }
    static Action* anti_magic_zone(PlayerbotAI* botAI) { return new CastAntiMagicZoneAction(botAI); }
    static Action* ghoul_frenzy(PlayerbotAI* botAI) { return new CastGhoulFrenzyAction(botAI); }
    static Action* corpse_explosion(PlayerbotAI* botAI) { return new CastCorpseExplosionAction(botAI); }
    // Frost
    static Action* icy_touch(PlayerbotAI* botAI) { return new CastIcyTouchAction(botAI); }
    static Action* icy_touch_on_attacker(PlayerbotAI* botAI) { return new CastIcyTouchOnAttackerAction(botAI); }
    static Action* obliterate(PlayerbotAI* botAI) { return new CastObliterateAction(botAI); }
    static Action* howling_blast(PlayerbotAI* botAI) { return new CastHowlingBlastAction(botAI); }
    static Action* frost_strike(PlayerbotAI* botAI) { return new CastFrostStrikeAction(botAI); }
    static Action* chains_of_ice(PlayerbotAI* botAI) { return new CastChainsOfIceAction(botAI); }
    static Action* rune_strike(PlayerbotAI* botAI) { return new CastRuneStrikeAction(botAI); }
    // static Action* icy_clutch(PlayerbotAI* botAI) { return new CastIcyClutchAction(botAI); }
    static Action* horn_of_winter(PlayerbotAI* botAI) { return new CastHornOfWinterAction(botAI); }
    static Action* killing_machine(PlayerbotAI* botAI) { return new CastKillingMachineAction(botAI); }
    static Action* frost_presence(PlayerbotAI* botAI) { return new CastFrostPresenceAction(botAI); }
    static Action* deathchill(PlayerbotAI* botAI) { return new CastDeathchillAction(botAI); }
    static Action* icebound_fortitude(PlayerbotAI* botAI) { return new CastIceboundFortitudeAction(botAI); }
    static Action* mind_freeze(PlayerbotAI* botAI) { return new CastMindFreezeAction(botAI); }
    static Action* empower_rune_weapon(PlayerbotAI* botAI) { return new CastEmpowerRuneWeaponAction(botAI); }
    static Action* hungering_cold(PlayerbotAI* botAI) { return new CastHungeringColdAction(botAI); }
    static Action* unbreakable_armor(PlayerbotAI* botAI) { return new CastUnbreakableArmorAction(botAI); }
    static Action* improved_icy_talons(PlayerbotAI* botAI) { return new CastImprovedIcyTalonsAction(botAI); }
    // blood
    static Action* blood_strike(PlayerbotAI* botAI) { return new CastBloodStrikeAction(botAI); }
    static Action* blood_tap(PlayerbotAI* botAI) { return new CastBloodTapAction(botAI); }
    static Action* pestilence(PlayerbotAI* botAI) { return new CastPestilenceAction(botAI); }
    static Action* strangulate(PlayerbotAI* botAI) { return new CastStrangulateAction(botAI); }
    static Action* blood_boil(PlayerbotAI* botAI) { return new CastBloodBoilAction(botAI); }
    static Action* heart_strike(PlayerbotAI* botAI) { return new CastHeartStrikeAction(botAI); }
    static Action* mark_of_blood(PlayerbotAI* botAI) { return new CastMarkOfBloodAction(botAI); }
    static Action* blood_presence(PlayerbotAI* botAI) { return new CastBloodPresenceAction(botAI); }
    static Action* rune_tap(PlayerbotAI* botAI) { return new CastRuneTapAction(botAI); }
    static Action* vampiric_blood(PlayerbotAI* botAI) { return new CastVampiricBloodAction(botAI); }
    static Action* death_pact(PlayerbotAI* botAI) { return new CastDeathPactAction(botAI); }
    static Action* death_rune_mastery(PlayerbotAI* botAI) { return new CastDeathRuneMasteryAction(botAI); }
    static Action* hysteria(PlayerbotAI* botAI) { return new CastHysteriaAction(botAI); }
    static Action* dancing_rune_weapon(PlayerbotAI* botAI) { return new CastDancingRuneWeaponAction(botAI); }
    static Action* dark_command(PlayerbotAI* botAI) { return new CastDarkCommandAction(botAI); }
    static Action* lichborne(PlayerbotAI* botAI) { return new CastLichborneAction(botAI); }
    static Action* death_coil_on_self(PlayerbotAI* botAI) { return new CastDeathCoilOnSelfAction(botAI); }
    static Action* strangulate_on_enemy_healer(PlayerbotAI* botAI)
    {
        return new CastStrangulateOnEnemyHealerAction(botAI);
    }
    static Action* gnaw(PlayerbotAI* botAI) { return new CastGnawAction(botAI); }
    static Action* ghoul_attack_pvp(PlayerbotAI* botAI) { return new GhoulAttackPvpAction(botAI); }
    static Action* mind_freeze_on_enemy_healer(PlayerbotAI* botAI)
    {
        return new CastMindFreezeOnEnemyHealerAction(botAI);
    }
    static Action* deathchill_burst(PlayerbotAI* botAI) { return new CastDeathchillBurstAction(botAI); }
    static Action* anti_magic_zone_on_party(PlayerbotAI* botAI) { return new CastAntiMagicZoneOnPartyAction(botAI); }
    static Action* death_grip_interrupt(PlayerbotAI* botAI) { return new CastDeathGripInterruptAction(botAI); }
    static Action* mind_freeze_on_interrupt_target(PlayerbotAI* botAI)
    {
        return new CastDkInterruptAction(botAI, "mind freeze on interrupt target", "mind freeze");
    }
    static Action* strangulate_on_interrupt_target(PlayerbotAI* botAI)
    {
        return new CastDkInterruptAction(botAI, "strangulate on interrupt target", "strangulate");
    }
};

SharedNamedObjectContextList<Strategy> DKAiObjectContext::sharedStrategyContexts;
SharedNamedObjectContextList<Action> DKAiObjectContext::sharedActionContexts;
SharedNamedObjectContextList<Trigger> DKAiObjectContext::sharedTriggerContexts;
SharedNamedObjectContextList<UntypedValue> DKAiObjectContext::sharedValueContexts;

DKAiObjectContext::DKAiObjectContext(PlayerbotAI* botAI)
    : AiObjectContext(botAI, sharedStrategyContexts, sharedActionContexts, sharedTriggerContexts, sharedValueContexts)
{
}

void DKAiObjectContext::BuildSharedContexts()
{
    BuildSharedStrategyContexts(sharedStrategyContexts);
    BuildSharedActionContexts(sharedActionContexts);
    BuildSharedTriggerContexts(sharedTriggerContexts);
    BuildSharedValueContexts(sharedValueContexts);
}

void DKAiObjectContext::BuildSharedStrategyContexts(SharedNamedObjectContextList<Strategy>& strategyContexts)
{
    AiObjectContext::BuildSharedStrategyContexts(strategyContexts);
    strategyContexts.Add(new DeathKnightStrategyFactoryInternal());
    strategyContexts.Add(new DeathKnightCombatStrategyFactoryInternal());
}

void DKAiObjectContext::BuildSharedActionContexts(SharedNamedObjectContextList<Action>& actionContexts)
{
    AiObjectContext::BuildSharedActionContexts(actionContexts);
    actionContexts.Add(new DeathKnightAiObjectContextInternal());
}

void DKAiObjectContext::BuildSharedTriggerContexts(SharedNamedObjectContextList<Trigger>& triggerContexts)
{
    AiObjectContext::BuildSharedTriggerContexts(triggerContexts);
    triggerContexts.Add(new DeathKnightTriggerFactoryInternal());
}

void DKAiObjectContext::BuildSharedValueContexts(SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    AiObjectContext::BuildSharedValueContexts(valueContexts);
}

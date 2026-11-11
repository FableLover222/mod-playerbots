/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RogueAiObjectContext.h"
#include "AiObjectContext.h"
#include "AiFactory.h"
#include "AssassinationRogueStrategy.h"
#include "CombatRogueStrategy.h"
#include "GenericRogueNonCombatStrategy.h"
#include "GenericRogueStrategy.h"
#include "NamedObjectContext.h"
#include "Playerbots.h"
#include "PullStrategy.h"
#include "RogueActions.h"
#include "RogueComboActions.h"
#include "RogueFinishingActions.h"
#include "RogueOpeningActions.h"
#include "RoguePvpCc.h"
#include "RoguePveStealth.h"
#include "RogueTriggers.h"
#include "SubtletyRogueStrategy.h"

class RogueStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    RogueStrategyFactoryInternal()
    {
        creators["nc"] = &RogueStrategyFactoryInternal::nc;
        creators["pull"] = &RogueStrategyFactoryInternal::pull;
        creators["aoe"] = &RogueStrategyFactoryInternal::aoe;
        creators["boost"] = &RogueStrategyFactoryInternal::boost;
        creators["stealthed"] = &RogueStrategyFactoryInternal::stealthed;
        creators["stealth"] = &RogueStrategyFactoryInternal::stealth;
        creators["cc"] = &RogueStrategyFactoryInternal::cc;
    }

private:
    static Strategy* boost(PlayerbotAI* botAI) { return new RogueBoostStrategy(botAI); }
    static Strategy* aoe(PlayerbotAI* botAI) { return new RogueAoeStrategy(botAI); }
    static Strategy* nc(PlayerbotAI* botAI) { return new GenericRogueNonCombatStrategy(botAI); }
    static Strategy* pull(PlayerbotAI* botAI) { return new PullStrategy(botAI, "shoot"); }
    static Strategy* stealthed(PlayerbotAI* botAI) { return new StealthedRogueStrategy(botAI); }
    static Strategy* stealth(PlayerbotAI* botAI) { return new StealthStrategy(botAI); }
    static Strategy* cc(PlayerbotAI* botAI) { return new RogueCcStrategy(botAI); }
};

class RogueCombatStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    RogueCombatStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        creators["combat"] = &RogueCombatStrategyFactoryInternal::combat;
        creators["assassin"] = &RogueCombatStrategyFactoryInternal::assassin;
        creators["subtlety"] = &RogueCombatStrategyFactoryInternal::subtlety;
    }

private:
    static Strategy* combat(PlayerbotAI* botAI) { return new CombatRogueStrategy(botAI); }
    static Strategy* assassin(PlayerbotAI* botAI) { return new AssassinationRogueStrategy(botAI); }
    static Strategy* subtlety(PlayerbotAI* botAI) { return new SubtletyRogueStrategy(botAI); }
};

class RogueTriggerFactoryInternal : public NamedObjectContext<Trigger>
{
public:
    RogueTriggerFactoryInternal()
    {
        creators["kick"] = &RogueTriggerFactoryInternal::kick;
        creators["riposte"] = &RogueTriggerFactoryInternal::riposte;
        creators["rupture"] = &RogueTriggerFactoryInternal::rupture;
        creators["slice and dice"] = &RogueTriggerFactoryInternal::slice_and_dice;
        creators["hunger for blood"] = &RogueTriggerFactoryInternal::hunger_for_blood;
        creators["expose armor"] = &RogueTriggerFactoryInternal::expose_armor;
        creators["kick on enemy healer"] = &RogueTriggerFactoryInternal::kick_on_enemy_healer;
        creators["unstealth"] = &RogueTriggerFactoryInternal::unstealth;
        creators["sap"] = &RogueTriggerFactoryInternal::sap;
        creators["in stealth"] = &RogueTriggerFactoryInternal::in_stealth;
        creators["no stealth"] = &RogueTriggerFactoryInternal::no_stealth;
        creators["stealth"] = &RogueTriggerFactoryInternal::stealth;
        creators["sprint"] = &RogueTriggerFactoryInternal::sprint;
        creators["main hand weapon no enchant"] =
            &RogueTriggerFactoryInternal::main_hand_weapon_no_enchant;
        creators["off hand weapon no enchant"] =
            &RogueTriggerFactoryInternal::off_hand_weapon_no_enchant;
        creators["tricks of the trade on main tank"] =
            &RogueTriggerFactoryInternal::tricks_of_the_trade_on_main_tank;
        creators["adrenaline rush"] = &RogueTriggerFactoryInternal::adrenaline_rush;
        creators["blade flurry"] = &RogueTriggerFactoryInternal::blade_flurry;
        creators["pvp opener"] = &RogueTriggerFactoryInternal::pvp_opener;
        creators["pvp cloak of shadows"] = &RogueTriggerFactoryInternal::pvp_cloak_of_shadows;
        creators["pvp evasion"] = &RogueTriggerFactoryInternal::pvp_evasion;
        creators["pvp dismantle"] = &RogueTriggerFactoryInternal::pvp_dismantle;
        creators["pvp shadowstep"] = &RogueTriggerFactoryInternal::pvp_shadowstep;
        creators["pvp shadow dance"] = &RogueTriggerFactoryInternal::pvp_shadow_dance;
        creators["pvp preparation"] = &RogueTriggerFactoryInternal::pvp_preparation;
        creators["pvp hemorrhage"] = &RogueTriggerFactoryInternal::pvp_hemorrhage;
        creators["pvp blind healer"] = &RogueTriggerFactoryInternal::pvp_blind_healer;
        creators["pvp blind peel"] = &RogueTriggerFactoryInternal::pvp_blind_peel;
        creators["pvp sap"] = &RogueTriggerFactoryInternal::pvp_sap;
        creators["pvp rupture"] = &RogueTriggerFactoryInternal::pvp_rupture;
        creators["pvp premeditation"] = &RogueTriggerFactoryInternal::pvp_premeditation;
        creators["pvp ambush"] = &RogueTriggerFactoryInternal::pvp_ambush;
        creators["pvp vanish"] = &RogueTriggerFactoryInternal::pvp_vanish;
        creators["pvp kidney shot"] = &RogueTriggerFactoryInternal::pvp_kidney_shot;
        creators["pvp gouge"] = &RogueTriggerFactoryInternal::pvp_gouge;
        creators["pve stealth approach"] = &RogueTriggerFactoryInternal::pve_stealth_approach;
        creators["pve stealth opener"] = &RogueTriggerFactoryInternal::pve_stealth_opener;
        creators["pve stealth hold"] = &RogueTriggerFactoryInternal::pve_stealth_hold;
        creators["pve sap"] = &RogueTriggerFactoryInternal::pve_sap;
        creators["pve premeditation"] = &RogueTriggerFactoryInternal::pve_premeditation;
        creators["pve shadowstep"] = &RogueTriggerFactoryInternal::pve_shadowstep;
        creators["pve killing spree"] = &RogueTriggerFactoryInternal::pve_killing_spree;
        creators["pve adrenaline rush"] = &RogueTriggerFactoryInternal::pve_adrenaline_rush;
        creators["pve blade flurry"] = &RogueTriggerFactoryInternal::pve_blade_flurry;
        creators["pve rupture"] = &RogueTriggerFactoryInternal::pve_rupture;
        creators["pve shadow dance"] = &RogueTriggerFactoryInternal::pve_shadow_dance;
        creators["pve shadow dance ambush"] = &RogueTriggerFactoryInternal::pve_shadow_dance_ambush;
        creators["pve hemorrhage"] = &RogueTriggerFactoryInternal::pve_hemorrhage;
    }

private:
    static Trigger* kick(PlayerbotAI* botAI) { return new KickInterruptSpellTrigger(botAI); }
    static Trigger* riposte(PlayerbotAI* botAI) { return new RiposteAvailableTrigger(botAI); }
    static Trigger* rupture(PlayerbotAI* botAI) { return new RuptureTrigger(botAI); }
    static Trigger* slice_and_dice(PlayerbotAI* botAI) { return new SliceAndDiceTrigger(botAI); }
    static Trigger* hunger_for_blood(PlayerbotAI* botAI) { return new HungerForBloodTrigger(botAI); }
    static Trigger* expose_armor(PlayerbotAI* botAI) { return new ExposeArmorTrigger(botAI); }
    static Trigger* kick_on_enemy_healer(PlayerbotAI* botAI)
    {
        return new KickInterruptEnemyHealerSpellTrigger(botAI);
    }
    static Trigger* unstealth(PlayerbotAI* botAI) { return new UnstealthTrigger(botAI); }
    static Trigger* sap(PlayerbotAI* botAI) { return new SapTrigger(botAI); }
    static Trigger* in_stealth(PlayerbotAI* botAI) { return new InStealthTrigger(botAI); }
    static Trigger* no_stealth(PlayerbotAI* botAI) { return new NoStealthTrigger(botAI); }
    static Trigger* stealth(PlayerbotAI* botAI) { return new StealthTrigger(botAI); }
    static Trigger* sprint(PlayerbotAI* botAI) { return new SprintTrigger(botAI); }
    static Trigger* main_hand_weapon_no_enchant(PlayerbotAI* botAI)
    {
        return new MainHandWeaponNoEnchantTrigger(botAI);
    }
    static Trigger* off_hand_weapon_no_enchant(PlayerbotAI* botAI)
    {
        return new OffHandWeaponNoEnchantTrigger(botAI);
    }
    static Trigger* tricks_of_the_trade_on_main_tank(PlayerbotAI* botAI)
    {
        return new TricksOfTheTradeOnMainTankTrigger(botAI);
    }
    static Trigger* adrenaline_rush(PlayerbotAI* botAI) { return new AdrenalineRushTrigger(botAI); }
    static Trigger* blade_flurry(PlayerbotAI* botAI) { return new BladeFlurryTrigger(botAI); }
    static Trigger* pvp_opener(PlayerbotAI* botAI) { return new PvpOpenerTrigger(botAI); }
    static Trigger* pvp_cloak_of_shadows(PlayerbotAI* botAI) { return new PvpCloakOfShadowsTrigger(botAI); }
    static Trigger* pvp_evasion(PlayerbotAI* botAI) { return new PvpEvasionTrigger(botAI); }
    static Trigger* pvp_dismantle(PlayerbotAI* botAI) { return new PvpDismantleTrigger(botAI); }
    static Trigger* pvp_shadowstep(PlayerbotAI* botAI) { return new PvpShadowstepTrigger(botAI); }
    static Trigger* pvp_shadow_dance(PlayerbotAI* botAI) { return new PvpShadowDanceTrigger(botAI); }
    static Trigger* pvp_preparation(PlayerbotAI* botAI) { return new PvpPreparationTrigger(botAI); }
    static Trigger* pvp_hemorrhage(PlayerbotAI* botAI) { return new PvpHemorrhageTrigger(botAI); }
    static Trigger* pvp_blind_healer(PlayerbotAI* botAI)
    {
        return new PvpCcTrigger(botAI, "pvp blind healer", "blind", ai::pvp::rogue::BlindHealerOptions());
    }
    static Trigger* pvp_blind_peel(PlayerbotAI* botAI)
    {
        return new PvpCcTrigger(botAI, "pvp blind peel", "blind", ai::pvp::rogue::BlindPeelOptions());
    }
    static Trigger* pvp_sap(PlayerbotAI* botAI) { return new PvpSapTrigger(botAI); }
    static Trigger* pvp_rupture(PlayerbotAI* botAI) { return new PvpRuptureTrigger(botAI); }
    static Trigger* pvp_premeditation(PlayerbotAI* botAI) { return new PvpPremeditationTrigger(botAI); }
    static Trigger* pvp_ambush(PlayerbotAI* botAI) { return new PvpAmbushTrigger(botAI); }
    static Trigger* pvp_vanish(PlayerbotAI* botAI) { return new PvpVanishTrigger(botAI); }
    static Trigger* pvp_kidney_shot(PlayerbotAI* botAI) { return new PvpKidneyShotTrigger(botAI); }
    static Trigger* pvp_gouge(PlayerbotAI* botAI) { return new PvpGougeTrigger(botAI); }
    static Trigger* pve_stealth_approach(PlayerbotAI* botAI) { return new PveStealthApproachTrigger(botAI); }
    static Trigger* pve_stealth_opener(PlayerbotAI* botAI) { return new PveStealthOpenerTrigger(botAI); }
    static Trigger* pve_stealth_hold(PlayerbotAI* botAI) { return new PveStealthHoldTrigger(botAI); }
    static Trigger* pve_sap(PlayerbotAI* botAI) { return new PveSapTrigger(botAI); }
    static Trigger* pve_premeditation(PlayerbotAI* botAI) { return new PvePremeditationTrigger(botAI); }
    static Trigger* pve_shadowstep(PlayerbotAI* botAI) { return new PveShadowstepTrigger(botAI); }
    static Trigger* pve_killing_spree(PlayerbotAI* botAI) { return new RoguePveKillingSpreeTrigger(botAI); }
    static Trigger* pve_adrenaline_rush(PlayerbotAI* botAI) { return new RoguePveAdrenalineRushTrigger(botAI); }
    static Trigger* pve_blade_flurry(PlayerbotAI* botAI) { return new RoguePveBladeFlurryTrigger(botAI); }
    static Trigger* pve_rupture(PlayerbotAI* botAI) { return new RoguePveRuptureTrigger(botAI); }
    static Trigger* pve_shadow_dance(PlayerbotAI* botAI) { return new RoguePveShadowDanceTrigger(botAI); }
    static Trigger* pve_shadow_dance_ambush(PlayerbotAI* botAI) { return new RoguePveShadowDanceAmbushTrigger(botAI); }
    static Trigger* pve_hemorrhage(PlayerbotAI* botAI) { return new RoguePveHemorrhageTrigger(botAI); }
};

class RogueAiObjectContextInternal : public NamedObjectContext<Action>
{
public:
    RogueAiObjectContextInternal()
    {
        creators["riposte"] = &RogueAiObjectContextInternal::riposte;
        creators["mutilate"] = &RogueAiObjectContextInternal::mutilate;
        creators["sinister strike"] = &RogueAiObjectContextInternal::sinister_strike;
        creators["gouge"] = &RogueAiObjectContextInternal::gouge;
        creators["kidney shot"] = &RogueAiObjectContextInternal::kidney_shot;
        creators["rupture"] = &RogueAiObjectContextInternal::rupture;
        creators["slice and dice"] = &RogueAiObjectContextInternal::slice_and_dice;
        creators["hunger for blood"] = &RogueAiObjectContextInternal::hunger_for_blood;
        creators["eviscerate"] = &RogueAiObjectContextInternal::eviscerate;
        creators["vanish"] = &RogueAiObjectContextInternal::vanish;
        creators["evasion"] = &RogueAiObjectContextInternal::evasion;
        creators["cloak of shadows"] = &RogueAiObjectContextInternal::cloak_of_shadows;
        creators["kick"] = &RogueAiObjectContextInternal::kick;
        creators["feint"] = &RogueAiObjectContextInternal::feint;
        creators["backstab"] = &RogueAiObjectContextInternal::backstab;
        creators["expose armor"] = &RogueAiObjectContextInternal::expose_armor;
        creators["kick on enemy healer"] = &RogueAiObjectContextInternal::kick_on_enemy_healer;
        creators["blade flurry"] = &RogueAiObjectContextInternal::blade_flurry;
        creators["adrenaline rush"] = &RogueAiObjectContextInternal::adrenaline_rush;
        creators["ambush"] = &RogueAiObjectContextInternal::ambush;
        creators["stealth"] = &RogueAiObjectContextInternal::stealth;
        creators["sprint"] = &RogueAiObjectContextInternal::sprint;
        creators["garrote"] = &RogueAiObjectContextInternal::garrote;
        creators["cheap shot"] = &RogueAiObjectContextInternal::cheap_shot;
        creators["blind"] = &RogueAiObjectContextInternal::blind;
        creators["unstealth"] = &RogueAiObjectContextInternal::unstealth;
        creators["sap"] = &RogueAiObjectContextInternal::sap;
        creators["check stealth"] = &RogueAiObjectContextInternal::check_stealth;
        creators["envenom"] = &RogueAiObjectContextInternal::envenom;
        creators["gouge on pvp target"] = &RogueAiObjectContextInternal::gouge_on_pvp_target;
        creators["tricks of the trade on main tank"] =
            &RogueAiObjectContextInternal::tricks_of_the_trade_on_main_tank;
        creators["use instant poison on main hand"] =
            &RogueAiObjectContextInternal::use_instant_poison;
        creators["use deadly poison on off hand"] =
            &RogueAiObjectContextInternal::use_deadly_poison;
        creators["use instant poison on off hand"] =
            &RogueAiObjectContextInternal::use_instant_poison_off_hand;
        creators["fan of knives"] = &RogueAiObjectContextInternal::fan_of_knives;
        creators["killing spree"] = &RogueAiObjectContextInternal::killing_spree;
        creators["cold blood"] = &RogueAiObjectContextInternal::cold_blood;
        creators["dismantle"] = &RogueAiObjectContextInternal::dismantle;
        creators["shadowstep"] = &RogueAiObjectContextInternal::shadowstep;
        creators["shadow dance"] = &RogueAiObjectContextInternal::shadow_dance;
        creators["preparation"] = &RogueAiObjectContextInternal::preparation;
        creators["hemorrhage"] = &RogueAiObjectContextInternal::hemorrhage;
        creators["blind on pvp healer"] = &RogueAiObjectContextInternal::blind_on_pvp_healer;
        creators["blind on pvp peel"] = &RogueAiObjectContextInternal::blind_on_pvp_peel;
        creators["sap on pvp target"] = &RogueAiObjectContextInternal::sap_on_pvp_target;
        creators["premeditation"] = &RogueAiObjectContextInternal::premeditation;
        creators["pve stealth"] = &RogueAiObjectContextInternal::pve_stealth;
        creators["pve stealth opener"] = &RogueAiObjectContextInternal::pve_stealth_opener;
        creators["pve stealth hold"] = &RogueAiObjectContextInternal::pve_stealth_hold;
        creators["pve sap"] = &RogueAiObjectContextInternal::pve_sap;
    }

private:
    static Action* adrenaline_rush(PlayerbotAI* botAI)
    {
        return new CastAdrenalineRushAction(botAI);
    }
    static Action* blade_flurry(PlayerbotAI* botAI) { return new CastBladeFlurryAction(botAI); }
    static Action* riposte(PlayerbotAI* botAI) { return new CastRiposteAction(botAI); }
    static Action* mutilate(PlayerbotAI* botAI) { return new CastMutilateAction(botAI); }
    static Action* sinister_strike(PlayerbotAI* botAI)
    {
        return new CastSinisterStrikeAction(botAI);
    }
    static Action* gouge(PlayerbotAI* botAI) { return new CastGougeAction(botAI); }
    static Action* kidney_shot(PlayerbotAI* botAI) { return new CastKidneyShotAction(botAI); }
    static Action* rupture(PlayerbotAI* botAI) { return new CastRuptureAction(botAI); }
    static Action* slice_and_dice(PlayerbotAI* botAI) { return new CastSliceAndDiceAction(botAI); }
    static Action* hunger_for_blood(PlayerbotAI* botAI)
    {
        return new CastHungerForBloodAction(botAI);
    }
    static Action* eviscerate(PlayerbotAI* botAI) { return new CastEviscerateAction(botAI); }
    static Action* vanish(PlayerbotAI* botAI) { return new CastVanishAction(botAI); }
    static Action* evasion(PlayerbotAI* botAI) { return new CastEvasionAction(botAI); }
    static Action* cloak_of_shadows(PlayerbotAI* botAI)
    {
        return new CastCloakOfShadowsAction(botAI);
    }
    static Action* kick(PlayerbotAI* botAI) { return new CastKickAction(botAI); }
    static Action* feint(PlayerbotAI* botAI) { return new CastFeintAction(botAI); }
    static Action* backstab(PlayerbotAI* botAI) { return new CastBackstabAction(botAI); }
    static Action* expose_armor(PlayerbotAI* botAI) { return new CastExposeArmorAction(botAI); }
    static Action* kick_on_enemy_healer(PlayerbotAI* botAI)
    {
        return new CastKickOnEnemyHealerAction(botAI);
    }
    static Action* ambush(PlayerbotAI* botAI) { return new CastAmbushAction(botAI); }
    static Action* stealth(PlayerbotAI* botAI) { return new CastStealthAction(botAI); }
    static Action* sprint(PlayerbotAI* botAI) { return new CastSprintAction(botAI); }
    static Action* garrote(PlayerbotAI* botAI) { return new CastGarroteAction(botAI); }
    static Action* cheap_shot(PlayerbotAI* botAI) { return new CastCheapShotAction(botAI); }
    static Action* blind(PlayerbotAI* botAI) { return new CastBlindAction(botAI); }
    static Action* check_stealth(PlayerbotAI* botAI) { return new CheckStealthAction(botAI); }
    static Action* sap(PlayerbotAI* botAI) { return new CastSapAction(botAI); }
    static Action* unstealth(PlayerbotAI* botAI) { return new UnstealthAction(botAI); }
    static Action* envenom(PlayerbotAI* botAI) { return new CastEnvenomAction(botAI); }
    static Action* gouge_on_pvp_target(PlayerbotAI* botAI) { return new CastGougeOnPvpTargetAction(botAI); }
    static Action* tricks_of_the_trade_on_main_tank(PlayerbotAI* botAI)
    {
        return new CastTricksOfTheTradeOnMainTankAction(botAI);
    }
    static Action* use_instant_poison(PlayerbotAI* botAI)
    {
        return new UseInstantPoisonAction(botAI);
    }
    static Action* use_deadly_poison(PlayerbotAI* botAI)
    {
        return new UseDeadlyPoisonAction(botAI);
    }
    static Action* use_instant_poison_off_hand(PlayerbotAI* botAI)
    {
        return new UseInstantPoisonOffHandAction(botAI);
    }
    static Action* fan_of_knives(PlayerbotAI* botAI) { return new FanOfKnivesAction(botAI); }
    static Action* killing_spree(PlayerbotAI* botAI) { return new CastKillingSpreeAction(botAI); }
    static Action* cold_blood(PlayerbotAI* botAI) { return new CastColdBloodAction(botAI); }
    static Action* dismantle(PlayerbotAI* botAI) { return new CastDismantleAction(botAI); }
    static Action* shadowstep(PlayerbotAI* botAI) { return new CastShadowstepAction(botAI); }
    static Action* shadow_dance(PlayerbotAI* botAI) { return new CastShadowDanceAction(botAI); }
    static Action* preparation(PlayerbotAI* botAI) { return new CastPreparationAction(botAI); }
    static Action* hemorrhage(PlayerbotAI* botAI) { return new CastHemorrhageAction(botAI); }
    static Action* blind_on_pvp_healer(PlayerbotAI* botAI)
    {
        return new CastPvpCcAction(botAI, "blind on pvp healer", "blind", ai::pvp::rogue::BlindHealerOptions());
    }
    static Action* blind_on_pvp_peel(PlayerbotAI* botAI)
    {
        return new CastPvpCcAction(botAI, "blind on pvp peel", "blind", ai::pvp::rogue::BlindPeelOptions());
    }
    static Action* sap_on_pvp_target(PlayerbotAI* botAI) { return new PvpSapAction(botAI); }
    static Action* premeditation(PlayerbotAI* botAI) { return new CastPremeditationAction(botAI); }
    static Action* pve_stealth(PlayerbotAI* botAI) { return new CastPveStealthAction(botAI); }
    static Action* pve_stealth_opener(PlayerbotAI* botAI) { return new PveStealthOpenerAction(botAI); }
    static Action* pve_stealth_hold(PlayerbotAI* botAI) { return new PveStealthHoldAction(botAI); }
    static Action* pve_sap(PlayerbotAI* botAI) { return new PveSapAction(botAI); }
};

SharedNamedObjectContextList<Strategy> RogueAiObjectContext::sharedStrategyContexts;
SharedNamedObjectContextList<Action> RogueAiObjectContext::sharedActionContexts;
SharedNamedObjectContextList<Trigger> RogueAiObjectContext::sharedTriggerContexts;
SharedNamedObjectContextList<UntypedValue> RogueAiObjectContext::sharedValueContexts;

RogueAiObjectContext::RogueAiObjectContext(PlayerbotAI* botAI)
    : AiObjectContext(botAI, sharedStrategyContexts, sharedActionContexts,
                      sharedTriggerContexts, sharedValueContexts)
{
}

void RogueAiObjectContext::BuildSharedContexts()
{
    BuildSharedStrategyContexts(sharedStrategyContexts);
    BuildSharedActionContexts(sharedActionContexts);
    BuildSharedTriggerContexts(sharedTriggerContexts);
    BuildSharedValueContexts(sharedValueContexts);
}

void RogueAiObjectContext::BuildSharedStrategyContexts(
    SharedNamedObjectContextList<Strategy>& strategyContexts)
{
    AiObjectContext::BuildSharedStrategyContexts(strategyContexts);
    strategyContexts.Add(new RogueStrategyFactoryInternal());
    strategyContexts.Add(new RogueCombatStrategyFactoryInternal());
}

void RogueAiObjectContext::BuildSharedActionContexts(
    SharedNamedObjectContextList<Action>& actionContexts)
{
    AiObjectContext::BuildSharedActionContexts(actionContexts);
    actionContexts.Add(new RogueAiObjectContextInternal());
}

void RogueAiObjectContext::BuildSharedTriggerContexts(
    SharedNamedObjectContextList<Trigger>& triggerContexts)
{
    AiObjectContext::BuildSharedTriggerContexts(triggerContexts);
    triggerContexts.Add(new RogueTriggerFactoryInternal());
}

void RogueAiObjectContext::BuildSharedValueContexts(
    SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    AiObjectContext::BuildSharedValueContexts(valueContexts);
}

std::string ai::rogue::SpecStrategyName(Player* player)
{
    switch (AiFactory::GetPlayerSpecTab(player))
    {
        case ROGUE_TAB_COMBAT:
            return "combat";
        case ROGUE_TAB_SUBTLETY:
            return player->InBattleground() || player->InArena() ? "assassin" : "subtlety";
        default:
            return "assassin";
    }
}

void ai::rogue::SyncSpecStrategy(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->getClass() != CLASS_ROGUE)
        return;

    std::string const wanted = SpecStrategyName(bot);
    std::string change;
    bool found = false;
    for (char const* name : { "combat", "assassin", "subtlety" })
    {
        if (!botAI->HasStrategy(name, BOT_STATE_COMBAT))
            continue;

        found = true;
        if (wanted != name)
            change += std::string("-") + name + ",";
    }

    // Nothing to fix, or no spec strategy at all (removed on purpose).
    if (!found || change.empty())
        return;

    botAI->ChangeStrategy(change + "+" + wanted, BOT_STATE_COMBAT);
}

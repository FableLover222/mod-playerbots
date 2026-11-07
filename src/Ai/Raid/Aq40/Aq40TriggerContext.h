/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AQ40TRIGGERCONTEXT_H
#define PLAYERBOTS_AQ40TRIGGERCONTEXT_H

#include "Aq40Triggers.h"
#include "NamedObjectContext.h"

class RaidAq40TriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidAq40TriggerContext()
    {
        creators["aq40 twins not in combat"] = &RaidAq40TriggerContext::not_in_combat;
        creators["aq40 twins in explode radius"] = &RaidAq40TriggerContext::in_explode_radius;
        creators["aq40 twins in blizzard"] = &RaidAq40TriggerContext::in_blizzard;
        creators["aq40 twins wrong target"] = &RaidAq40TriggerContext::wrong_target;
        creators["aq40 twins too close"] = &RaidAq40TriggerContext::too_close;
        creators["aq40 twins tank out of position"] = &RaidAq40TriggerContext::tank_out_of_position;
        creators["aq40 twins healer off spot"] = &RaidAq40TriggerContext::healer_off_spot;
        creators["aq40 twins pet on wrong twin"] = &RaidAq40TriggerContext::pet_on_wrong_twin;
        creators["aq40 cthun not in combat"] = &RaidAq40TriggerContext::cthun_not_in_combat;
        creators["aq40 cthun in stomach"] = &RaidAq40TriggerContext::cthun_in_stomach;
        creators["aq40 cthun mounted in place"] = &RaidAq40TriggerContext::cthun_mounted_in_place;
        creators["aq40 cthun stomach airborne"] = &RaidAq40TriggerContext::cthun_stomach_airborne;
        creators["aq40 cthun stomach far from tentacle"] = &RaidAq40TriggerContext::cthun_stomach_far;
        creators["aq40 cthun in glare path"] = &RaidAq40TriggerContext::cthun_in_glare_path;
        creators["aq40 cthun near beam target"] = &RaidAq40TriggerContext::cthun_near_beam_target;
        creators["aq40 cthun opening puller"] = &RaidAq40TriggerContext::cthun_opening_puller;
        creators["aq40 cthun wrong target"] = &RaidAq40TriggerContext::cthun_wrong_target;
        creators["aq40 cthun not formed"] = &RaidAq40TriggerContext::cthun_not_formed;
        creators["aq40 huhuran not in combat"] = &RaidAq40TriggerContext::huhuran_not_in_combat;
        creators["aq40 huhuran mt has work"] = &RaidAq40TriggerContext::huhuran_mt_has_work;
        creators["aq40 huhuran off tank idle"] = &RaidAq40TriggerContext::huhuran_off_tank_idle;
        creators["aq40 huhuran off spot"] = &RaidAq40TriggerContext::huhuran_off_spot;
        creators["aq40 huhuran threat hold"] = &RaidAq40TriggerContext::huhuran_threat_hold;
        creators["aq40 huhuran tank heal"] = &RaidAq40TriggerContext::huhuran_tank_heal;
        creators["aq40 huhuran mt berserk defensive"] = &RaidAq40TriggerContext::huhuran_mt_berserk_defensive;
        creators["aq40 viscidus toxin"] = &RaidAq40TriggerContext::viscidus_toxin;
        creators["aq40 viscidus frost"] = &RaidAq40TriggerContext::viscidus_frost;
        creators["aq40 viscidus shatter"] = &RaidAq40TriggerContext::viscidus_shatter;
        creators["aq40 viscidus prestage"] = &RaidAq40TriggerContext::viscidus_prestage;
        creators["aq40 viscidus globs"] = &RaidAq40TriggerContext::viscidus_globs;
    }

private:
    static Trigger* not_in_combat(PlayerbotAI* b) { return new Aq40TwinsNotInCombatTrigger(b); }
    static Trigger* in_explode_radius(PlayerbotAI* b) { return new Aq40TwinsInExplodeRadiusTrigger(b); }
    static Trigger* in_blizzard(PlayerbotAI* b) { return new Aq40TwinsInBlizzardTrigger(b); }
    static Trigger* wrong_target(PlayerbotAI* b) { return new Aq40TwinsWrongTargetTrigger(b); }
    static Trigger* too_close(PlayerbotAI* b) { return new Aq40TwinsTooCloseTrigger(b); }
    static Trigger* tank_out_of_position(PlayerbotAI* b) { return new Aq40TwinsTankOutOfPositionTrigger(b); }
    static Trigger* healer_off_spot(PlayerbotAI* b) { return new Aq40TwinsHealerOffSpotTrigger(b); }
    static Trigger* pet_on_wrong_twin(PlayerbotAI* b) { return new Aq40TwinsPetOnWrongTwinTrigger(b); }
    static Trigger* cthun_not_in_combat(PlayerbotAI* b) { return new Aq40CthunNotInCombatTrigger(b); }
    static Trigger* cthun_in_stomach(PlayerbotAI* b) { return new Aq40CthunInStomachTrigger(b); }
    static Trigger* cthun_mounted_in_place(PlayerbotAI* b) { return new Aq40CthunMountedInPlaceTrigger(b); }
    static Trigger* cthun_stomach_airborne(PlayerbotAI* b) { return new Aq40CthunStomachAirborneTrigger(b); }
    static Trigger* cthun_stomach_far(PlayerbotAI* b) { return new Aq40CthunStomachFarFromTentacleTrigger(b); }
    static Trigger* cthun_in_glare_path(PlayerbotAI* b) { return new Aq40CthunInGlarePathTrigger(b); }
    static Trigger* cthun_near_beam_target(PlayerbotAI* b) { return new Aq40CthunNearBeamTargetTrigger(b); }
    static Trigger* cthun_opening_puller(PlayerbotAI* b) { return new Aq40CthunOpeningPullerTrigger(b); }
    static Trigger* cthun_wrong_target(PlayerbotAI* b) { return new Aq40CthunWrongTargetTrigger(b); }
    static Trigger* cthun_not_formed(PlayerbotAI* b) { return new Aq40CthunNotFormedTrigger(b); }
    static Trigger* huhuran_not_in_combat(PlayerbotAI* b) { return new Aq40HuhuranNotInCombatTrigger(b); }
    static Trigger* huhuran_mt_has_work(PlayerbotAI* b) { return new Aq40HuhuranMtHasWorkTrigger(b); }
    static Trigger* huhuran_off_tank_idle(PlayerbotAI* b) { return new Aq40HuhuranOffTankIdleTrigger(b); }
    static Trigger* huhuran_off_spot(PlayerbotAI* b) { return new Aq40HuhuranOffSpotTrigger(b); }
    static Trigger* huhuran_threat_hold(PlayerbotAI* b) { return new Aq40HuhuranThreatHoldTrigger(b); }
    static Trigger* huhuran_tank_heal(PlayerbotAI* b) { return new Aq40HuhuranTankHealTrigger(b); }
    static Trigger* huhuran_mt_berserk_defensive(PlayerbotAI* b) { return new Aq40HuhuranMtBerserkDefensiveTrigger(b); }
    static Trigger* viscidus_toxin(PlayerbotAI* b) { return new Aq40ViscidusToxinTrigger(b); }
    static Trigger* viscidus_frost(PlayerbotAI* b) { return new Aq40ViscidusFrostTrigger(b); }
    static Trigger* viscidus_shatter(PlayerbotAI* b) { return new Aq40ViscidusShatterTrigger(b); }
    static Trigger* viscidus_prestage(PlayerbotAI* b) { return new Aq40ViscidusPrestageTrigger(b); }
    static Trigger* viscidus_globs(PlayerbotAI* b) { return new Aq40ViscidusGlobsTrigger(b); }
};

#endif

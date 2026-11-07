/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AQ40TRIGGERS_H
#define PLAYERBOTS_AQ40TRIGGERS_H

#include "Trigger.h"

// EVERY NAME IS PREFIXED "aq40 twins". SWP registers ten "twins ..." names for the Eredar Twins,
// and NamedObjectContext creators are keyed by string in a shared registry - a duplicate silently
// shadows and the trigger never fires.

class Aq40TwinsNotInCombatTrigger : public Trigger
{
public:
    Aq40TwinsNotInCombatTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "aq40 twins not in combat") {}
    bool IsActive() override;
};

class Aq40TwinsInExplodeRadiusTrigger : public Trigger
{
public:
    Aq40TwinsInExplodeRadiusTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "aq40 twins in explode radius") {}
    bool IsActive() override;
};

class Aq40TwinsInBlizzardTrigger : public Trigger
{
public:
    Aq40TwinsInBlizzardTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "aq40 twins in blizzard") {}
    bool IsActive() override;
};

class Aq40TwinsWrongTargetTrigger : public Trigger
{
public:
    Aq40TwinsWrongTargetTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "aq40 twins wrong target") {}
    bool IsActive() override;
};

class Aq40TwinsTooCloseTrigger : public Trigger
{
public:
    Aq40TwinsTooCloseTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "aq40 twins too close") {}
    bool IsActive() override;
};

class Aq40TwinsTankOutOfPositionTrigger : public Trigger
{
public:
    Aq40TwinsTankOutOfPositionTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "aq40 twins tank out of position") {}
    bool IsActive() override;
};

class Aq40TwinsHealerOffSpotTrigger : public Trigger
{
public:
    Aq40TwinsHealerOffSpotTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "aq40 twins healer off spot") {}
    bool IsActive() override;
};

class Aq40TwinsPetOnWrongTwinTrigger : public Trigger
{
public:
    Aq40TwinsPetOnWrongTwinTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "aq40 twins pet on wrong twin") {}
    bool IsActive() override;
};

// C'Thun. Every name is prefixed "aq40 cthun" for the same shared-registry reason as above.

class Aq40CthunNotInCombatTrigger : public Trigger
{
public:
    Aq40CthunNotInCombatTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 cthun not in combat") {}
    bool IsActive() override;
};

class Aq40CthunInStomachTrigger : public Trigger
{
public:
    Aq40CthunInStomachTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 cthun in stomach") {}
    bool IsActive() override;
};

class Aq40CthunMountedInPlaceTrigger : public Trigger
{
public:
    Aq40CthunMountedInPlaceTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 cthun mounted in place") {}
    bool IsActive() override;
};

class Aq40CthunStomachAirborneTrigger : public Trigger
{
public:
    Aq40CthunStomachAirborneTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "aq40 cthun stomach airborne") {}
    bool IsActive() override;
};

class Aq40CthunStomachFarFromTentacleTrigger : public Trigger
{
public:
    Aq40CthunStomachFarFromTentacleTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "aq40 cthun stomach far from tentacle") {}
    bool IsActive() override;
};

class Aq40CthunInGlarePathTrigger : public Trigger
{
public:
    Aq40CthunInGlarePathTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 cthun in glare path") {}
    bool IsActive() override;
};

class Aq40CthunNearBeamTargetTrigger : public Trigger
{
public:
    Aq40CthunNearBeamTargetTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "aq40 cthun near beam target") {}
    bool IsActive() override;
};

class Aq40CthunOpeningPullerTrigger : public Trigger
{
public:
    Aq40CthunOpeningPullerTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "aq40 cthun opening puller") {}
    bool IsActive() override;
};

class Aq40CthunWrongTargetTrigger : public Trigger
{
public:
    Aq40CthunWrongTargetTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 cthun wrong target") {}
    bool IsActive() override;
};

class Aq40CthunNotFormedTrigger : public Trigger
{
public:
    Aq40CthunNotFormedTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 cthun not formed") {}
    bool IsActive() override;
};

// Princess Huhuran. Every name is prefixed "aq40 huhuran" for the same shared-registry reason as above.

class Aq40HuhuranNotInCombatTrigger : public Trigger
{
public:
    Aq40HuhuranNotInCombatTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 huhuran not in combat") {}
    bool IsActive() override;
};

class Aq40HuhuranMtHasWorkTrigger : public Trigger
{
public:
    Aq40HuhuranMtHasWorkTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 huhuran mt has work") {}
    bool IsActive() override;
};

class Aq40HuhuranOffTankIdleTrigger : public Trigger
{
public:
    Aq40HuhuranOffTankIdleTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 huhuran off tank idle") {}
    bool IsActive() override;
};

class Aq40HuhuranOffSpotTrigger : public Trigger
{
public:
    Aq40HuhuranOffSpotTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 huhuran off spot") {}
    bool IsActive() override;
};

// Rev 2 (spec §7.2 #2): the hard stop of a running auto-attack/auto-shot at 0.90 of the MT's threat (BWL's
// "bwl threat hold", mirrored).
class Aq40HuhuranThreatHoldTrigger : public Trigger
{
public:
    Aq40HuhuranThreatHoldTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 huhuran threat hold") {}
    bool IsActive() override;
};

// Rev 2 (spec §7.2 #4): a Berserk tank healer has a castable fast heal for a tank under 90 %.
class Aq40HuhuranTankHealTrigger : public Trigger
{
public:
    Aq40HuhuranTankHealTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 huhuran tank heal") {}
    bool IsActive() override;
};

// Rev 3 (spec §8.2 #2): the MT has an unused, castable Berserk defensive.
class Aq40HuhuranMtBerserkDefensiveTrigger : public Trigger
{
public:
    Aq40HuhuranMtBerserkDefensiveTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 huhuran mt berserk defensive") {}
    bool IsActive() override;
};

// Viscidus. Every name is prefixed "aq40 viscidus" (shared registry).

class Aq40ViscidusToxinTrigger : public Trigger
{
public:
    Aq40ViscidusToxinTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 viscidus toxin") {}
    bool IsActive() override;
};

// Frost phase: the bot has a frost spell (or frost wand) castable on Viscidus right now.
class Aq40ViscidusFrostTrigger : public Trigger
{
public:
    Aq40ViscidusFrostTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 viscidus frost") {}
    bool IsActive() override;
};

// Frozen phase: the bot is a shatterer and is not yet white-swinging at him in melee range.
class Aq40ViscidusShatterTrigger : public Trigger
{
public:
    Aq40ViscidusShatterTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 viscidus shatter") {}
    bool IsActive() override;
};

// Frost phase at Slowed More (150+ frost hits): non-frost, non-healer bot not yet swinging in melee.
class Aq40ViscidusPrestageTrigger : public Trigger
{
public:
    Aq40ViscidusPrestageTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 viscidus prestage") {}
    bool IsActive() override;
};

// Glob phase: the bot is not on a glob.
class Aq40ViscidusGlobsTrigger : public Trigger
{
public:
    Aq40ViscidusGlobsTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq40 viscidus globs") {}
    bool IsActive() override;
};

#endif

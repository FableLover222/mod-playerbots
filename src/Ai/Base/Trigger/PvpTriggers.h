/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PVPTRIGGERS_H
#define PLAYERBOTS_PVPTRIGGERS_H

#include "ObjectGuid.h"
#include "Trigger.h"

class PlayerbotAI;
class Unit;

class WsgSupportThreat : public Trigger
{
public:
    WsgSupportThreat(PlayerbotAI* botAI) : Trigger(botAI, "wsg support threat", 250) {}
    bool IsActive() override;
};

class EnemyPlayerNear : public Trigger
{
public:
    // v103: checked every tick (was every 3 s). The old AI took ~2 s to pick up an enemy player already in range and
    // shot nothing meanwhile (bench m1152: the hunter at 22 yd cast only Trueshot Aura before the warrior's Charge).
    // Cheap: it reads "enemy player target" (cached 1 s), and it only fires with a hostile enemy player in range, so
    // PvE is unaffected; "attack enemy player" (55) then outranks the non-combat buffs (Trueshot Aura 2).
    EnemyPlayerNear(PlayerbotAI* botAI) : Trigger(botAI, "enemy player near", 1) {}

    bool IsActive() override;
};

class PlayerHasNoFlag : public Trigger
{
public:
    PlayerHasNoFlag(PlayerbotAI* botAI) : Trigger(botAI, "player has no flag") {}

    bool IsActive() override;
};

// NOTE this trigger is only active when bot is actively returning flag
// (not when hiding in base because enemy has flag too)
class PlayerHasFlag : public Trigger
{
public:
    PlayerHasFlag(PlayerbotAI* botAI) : Trigger(botAI, "player has flag") {}

    bool IsActive() override;
    static bool IsCapturingFlag(Player* bot);
};

class EnemyFlagCarrierNear : public Trigger
{
public:
    EnemyFlagCarrierNear(PlayerbotAI* botAI) : Trigger(botAI, "enemy flagcarrier near") {}

    bool IsActive() override;
};

class WsgEscortSeparated : public Trigger
{
public:
    WsgEscortSeparated(PlayerbotAI* botAI) : Trigger(botAI, "wsg escort separated", 250) {}
    bool IsActive() override;
};

class WsgFlagStateChanged : public Trigger
{
public:
    WsgFlagStateChanged(PlayerbotAI* botAI) : Trigger(botAI, "wsg flag state changed", 250) {}

    bool IsActive() override;

private:
    bool _initialized = false;
    uint32 _instanceId = 0;
    uint8 _allianceFlagState = 0;
    uint8 _hordeFlagState = 0;
    ObjectGuid _alliancePicker;
    ObjectGuid _hordePicker;
    ObjectGuid _allianceDropped;
    ObjectGuid _hordeDropped;
    bool _allianceBaseReady = false;
    bool _hordeBaseReady = false;
    uint32 _role = 0;
    uint8 _defenders = 0;
    uint8 _escorts = 0;
    uint8 _escortIndex = 0;
    bool _escort = false;
    bool _baseDefender = false;
    bool _defender = false;
    bool _attacker = false;
    bool _returner = false;
    bool _committedAttack = false;
    bool _assignmentValid = false;
    uint32 _lastMarkerSampleMs = 0;
    ObjectGuid _markerGuid;
    float _markerX = 0.0f;
    float _markerY = 0.0f;
    bool _markerValid = false;
};

class TeamHasFlag : public Trigger
{
public:
    TeamHasFlag(PlayerbotAI* botAI) : Trigger(botAI, "team has flag") {}

    bool IsActive() override;
};

class EnemyTeamHasFlag : public Trigger
{
public:
    EnemyTeamHasFlag(PlayerbotAI* botAI) : Trigger(botAI, "enemy team has flag") {}

    bool IsActive() override;
};

class PlayerIsInBattleground : public Trigger
{
public:
    PlayerIsInBattleground(PlayerbotAI* botAI) : Trigger(botAI, "in Battleground") {}

    bool IsActive() override;
};

class BgWaitingTrigger : public Trigger
{
public:
    BgWaitingTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bg waiting", 30) {}

    bool IsActive() override;
};

class BgActiveTrigger : public Trigger
{
public:
    BgActiveTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bg active", 1) {}

    bool IsActive() override;
};

class BgInviteActiveTrigger : public Trigger
{
public:
    BgInviteActiveTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bg invite active", 10) {}

    bool IsActive() override;
};

class InsideBGTrigger : public Trigger
{
public:
    InsideBGTrigger(PlayerbotAI* botAI) : Trigger(botAI, "inside bg", 1) {}

    bool IsActive() override;
};
class PlayerIsInBattlegroundWithoutFlag : public Trigger
{
public:
    PlayerIsInBattlegroundWithoutFlag(PlayerbotAI* botAI) : Trigger(botAI, "in Battleground without flag") {}

    bool IsActive() override;
};

class PlayerWantsInBattlegroundTrigger : public Trigger
{
public:
    PlayerWantsInBattlegroundTrigger(PlayerbotAI* botAI) : Trigger(botAI, "wants in bg") {}

    bool IsActive() override;
};

class VehicleNearTrigger : public Trigger
{
public:
    VehicleNearTrigger(PlayerbotAI* botAI) : Trigger(botAI, "vehicle near", 10) {}

    bool IsActive() override;
};

class InVehicleTrigger : public Trigger
{
public:
    InVehicleTrigger(PlayerbotAI* botAI) : Trigger(botAI, "in vehicle") {}

    bool IsActive() override;
};

// Cross-class PvP reflexes (PvpUtils.h "cross-class PvP reflexes"); both are nullptr for legacy-PvP bots.
// An enemy Grounding / Tremor / Cleansing / Earthbind totem the bot can kill now, and how: `spell` is an instant
// (or the wand) to fire at it, empty for a melee swing.
Unit* FindPvpTotemToKill(PlayerbotAI* botAI, std::string& spell);
// The unit the bot should attack instead of its decoyed target: the mage behind a Mirror Image, or a hunter who just
// Feigned Death and was dropped.
Unit* FindPvpDecoyRetarget(PlayerbotAI* botAI);

class PvpEnemyTotemTrigger : public Trigger
{
public:
    PvpEnemyTotemTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp enemy totem", 500) {}

    bool IsActive() override;
};

class PvpDecoyTargetTrigger : public Trigger
{
public:
    PvpDecoyTargetTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp decoy target") {}

    bool IsActive() override;
};

// Dwarf in PvP (not legacy): Stoneform (armor +10%, physical burst) when two+ enemy players aim at the bot below 70%, or
// one below 50%. Bleeds / poisons / diseases are the racials strategy's "poison disease bleed" node.
class PvpStoneformBurstTrigger : public Trigger
{
public:
    PvpStoneformBurstTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp stoneform burst") {}

    bool IsActive() override;
};

// Old-AI PvP healer offense (not legacy): a healer spec whose group (itself included) is all at or above
// PVP_HEALER_OFFENSE_HEALTH, with a worthwhile enemy player as its current target. The class healer-dps strategies put
// their damage / control spells on it above the top-up heals (PvE untouched: needs PvP combat).
class PvpHealerOffenseTrigger : public Trigger
{
public:
    PvpHealerOffenseTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp healer offense") {}

    bool IsActive() override;
};

#endif

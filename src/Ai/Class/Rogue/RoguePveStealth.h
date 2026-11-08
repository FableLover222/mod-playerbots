/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ROGUEPVESTEALTH_H
#define PLAYERBOTS_ROGUEPVESTEALTH_H

#include <string>

#include "Trigger.h"

class PlayerbotAI;
class Unit;

// ---- Rogue PvE stealth (owner request 2026-11-09: "even in PvE, rogues should use stealth more often") --------------
// Out of PvP only: a rogue whose current target is a creature (not a player's pet), outside battlegrounds / arenas and
// without PvP combat. The PvP stealth logic (RogueKeepsStealthForPvp, "pvp *" triggers) is untouched.
//  - Approach: Stealth within Playerbots.RogueStealthRange (group: RogueStealthGroupRange) of the target before the
//    pull, rolled per bot and target (Playerbots.RogueStealthOpenerChance), never mounted / in combat / far away.
//  - No auto-attack while stealthed and an opener is coming: the melee swing on arrival used to break Stealth first.
//  - Opener: behind the target Garrote (Assassination) / Ambush (dagger in the main hand) first, else Cheap Shot.
//    Premeditation and Shadowstep (Subtlety) before it, Sap on a second humanoid / beast / demon / dragonkin of the
//    pull when solo.
//  - Group with a tank: stealth while the tank pulls, open only once the tank has the target (or the target is below
//    90% health, or after 25 s in stealth).
namespace ai::pve::rogue
{
// The rogue bot fights `target` in a PvE context and Playerbots.RogueStealth.Enable is on.
bool IsPveContext(PlayerbotAI* botAI, Unit* target);

// Stealth before reaching `target` (the "pve stealth approach" trigger).
bool WantsStealthApproach(PlayerbotAI* botAI, Unit* target);

// In a group with a tank that does not hold `target` yet: hold the opener.
bool MustWaitForTank(PlayerbotAI* botAI, Unit* target);

// The opener to cast on `target` now ("garrote", "ambush", "cheap shot"), empty when none is usable.
std::string PickOpener(PlayerbotAI* botAI, Unit* target);

// Stealthed in PvE with an opener (or the tank) to wait for: no auto-attack on `target` (AttackAction / MeleeAction).
bool DefersMelee(PlayerbotAI* botAI, Unit* target);

// Solo, stealthed before the pull: a second mob of the pull to Sap, or nullptr.
Unit* FindSapTarget(PlayerbotAI* botAI);

// Stealthed and allowed to open: Premeditation / Shadowstep (Subtlety talents) are worth it now.
bool WantsPremeditation(PlayerbotAI* botAI);
bool WantsShadowstep(PlayerbotAI* botAI);
}  // namespace ai::pve::rogue

class PveStealthApproachTrigger : public Trigger
{
public:
    PveStealthApproachTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pve stealth approach") {}

    bool IsActive() override;
};

class PveStealthOpenerTrigger : public Trigger
{
public:
    PveStealthOpenerTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pve stealth opener") {}

    bool IsActive() override;
};

// Stealthed in melee reach, waiting for the tank or for "set behind": keep the builders from breaking Stealth.
class PveStealthHoldTrigger : public Trigger
{
public:
    PveStealthHoldTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pve stealth hold") {}

    bool IsActive() override;
};

class PveSapTrigger : public Trigger
{
public:
    PveSapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pve sap") {}

    bool IsActive() override { return ai::pve::rogue::FindSapTarget(botAI) != nullptr; }
};

class PvePremeditationTrigger : public Trigger
{
public:
    PvePremeditationTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pve premeditation") {}

    bool IsActive() override { return ai::pve::rogue::WantsPremeditation(botAI); }
};

class PveShadowstepTrigger : public Trigger
{
public:
    PveShadowstepTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pve shadowstep") {}

    bool IsActive() override { return ai::pve::rogue::WantsShadowstep(botAI); }
};

#endif

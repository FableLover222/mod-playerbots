/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ROGUEOPENINGACTIONS_H
#define PLAYERBOTS_ROGUEOPENINGACTIONS_H

#include "GenericSpellActions.h"
#include "MovementActions.h"

class PlayerbotAI;
class Unit;

class CastSapAction : public CastMeleeSpellAction
{
public:
    CastSapAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "sap") {}

    Value<Unit*>* GetTargetValue() override;
    bool isUseful() override { return true; }
};

class CastGarroteAction : public CastDebuffSpellAction
{
public:
    CastGarroteAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "garrote", true, 8.0f) {}
};

class CastCheapShotAction : public CastMeleeSpellAction
{
public:
    CastCheapShotAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "cheap shot") {}
};

class CastAmbushAction : public CastMeleeSpellAction
{
public:
    CastAmbushAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "ambush") {}
};

// ---- PvE stealth (RoguePveStealth.h) ----

// Stealth on the way to a PvE target; turns auto-attack off so the first swing does not break it.
class CastPveStealthAction : public CastBuffSpellAction
{
public:
    CastPveStealthAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "stealth") {}

    std::string const getName() override { return "pve stealth"; }
    std::string const GetTargetName() override { return "self target"; }
    bool isUseful() override;
    bool isPossible() override;
    bool Execute(Event event) override;
};

// Garrote / Ambush / Cheap Shot on the current target (ai::pve::rogue::PickOpener).
class PveStealthOpenerAction : public Action
{
public:
    PveStealthOpenerAction(PlayerbotAI* botAI) : Action(botAI, "pve stealth opener") {}

    bool isUseful() override;
    bool isPossible() override;
    bool Execute(Event event) override;
};

// Waits in Stealth (no builder, no auto-attack) for the tank's aggro or for "set behind".
class PveStealthHoldAction : public Action
{
public:
    PveStealthHoldAction(PlayerbotAI* botAI) : Action(botAI, "pve stealth hold") {}

    bool isUseful() override;
    bool Execute(Event event) override;
};

// Sap a second mob of the pull (walks into Sap range in Stealth first).
class PveSapAction : public MovementAction
{
public:
    PveSapAction(PlayerbotAI* botAI) : MovementAction(botAI, "pve sap") {}

    bool isUseful() override;
    bool Execute(Event event) override;
};

#endif

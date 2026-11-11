/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_CONTROLINTERRUPT_H
#define PLAYERBOTS_CONTROLINTERRUPT_H

#include <algorithm>
#include <string>

#include "GenericSpellActions.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "Trigger.h"

// ---- Stuns / incapacitates used as interrupts (PvE + PvP) ------------------------------------------------------------
// PlayerbotAI::IsInterruptableSpellCasting only accepts interrupt / silence spells, so every stock interrupt trigger
// built on a stun or incapacitate (Hammer of Justice, Repentance, Bash, Intercept) never fired. FindControlInterruptTarget
// picks a casting enemy the control can land on instead: a casting enemy healer first (a beneficial cast), then the
// casting current target, then another casting attacker (or enemy player in PvP) in the spell's range. Checked: the
// spell is known and off cooldown, creature type, immunities, PvP diminishing returns, damage-immune turtles, and PvP
// interrupt timing (InterruptTimingAllows: no fake-cast bait). Legacy-PvP bots skip the PvP-only checks.
namespace ai::pvp
{
constexpr uint8 CONTROL_PICK_CURRENT = 1;   // the current target
constexpr uint8 CONTROL_PICK_HEALER = 2;    // an enemy casting a beneficial spell; the current target only together
                                            // with CONTROL_PICK_CURRENT
constexpr uint8 CONTROL_PICK_ATTACKER = 4;  // any other attacker casting

// The spell `unit` is casting or channeling (cast bar or channel; delayed projectiles and auto-repeat excluded).
inline Spell* CurrentCastOf(Unit* unit)
{
    if (!unit->IsNonMeleeSpellCast(false, false, true))
        return nullptr;

    if (Spell* channel = unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        return channel;

    return unit->GetCurrentSpell(CURRENT_GENERIC_SPELL);
}

// `minRange`: spells with a minimum range (Intercept 8 yd).
inline Unit* FindControlInterruptTarget(PlayerbotAI* botAI, std::string const& spell, uint8 pick, float minRange = 0.0f)
{
    Player* bot = botAI->GetBot();
    // A duel opener is not combat yet (no hit landed): the first cast at the bot must still be answerable.
    if ((!bot->IsInCombat() && !IsInPvpCombat(bot)) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return nullptr;

    AiObjectContext* context = botAI->GetAiObjectContext();
    uint32 const spellId = context->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || !bot->HasSpell(spellId) || bot->HasSpellCooldown(spellId))
        return nullptr;

    float const range = info->GetMaxRange(false, bot);
    bool const melee = range <= NOMINAL_MELEE_RANGE + 0.5f;
    bool const legacy = botAI->IsLegacyPvp();
    Unit* current = context->GetValue<Unit*>("current target")->Get();

    auto valid = [&](Unit* unit, bool healOnly) -> bool
    {
        if (!unit || !unit->IsAlive() || !unit->IsInWorld() || !unit->IsInMap(bot) || !bot->IsValidAttackTarget(unit))
            return false;

        Spell* cast = CurrentCastOf(unit);
        if (!cast || (healOnly && !cast->m_spellInfo->IsPositive()))
            return false;

        if (melee ? !bot->IsWithinMeleeRange(unit)
                  : (bot->GetDistance(unit) > range || bot->GetDistance(unit) < minRange ||
                     !bot->IsWithinLOSInMap(unit)))
            return false;

        if (!info->CheckTargetCreatureType(unit) || unit->IsImmunedToSpell(info))
            return false;

        if (unit->GetCharmerOrOwnerPlayerOrPlayerItself() && !legacy &&
            (IsDamageImmuneTurtle(unit) || !DrAllowsSpell(unit, info) || !InterruptTimingAllows(unit)))
            return false;

        return true;
    };

    GuidVector candidates = context->GetValue<GuidVector>("attackers")->Get();
    if (IsInPvpCombat(bot))
        for (ObjectGuid const& guid : context->GetValue<GuidVector>("nearest enemy players")->Get())
            if (std::find(candidates.begin(), candidates.end(), guid) == candidates.end())
                candidates.push_back(guid);

    if (pick & CONTROL_PICK_HEALER)
        for (ObjectGuid const& guid : candidates)
        {
            Unit* unit = botAI->GetUnit(guid);
            if (unit && (unit != current || (pick & CONTROL_PICK_CURRENT)) && valid(unit, true))
                return unit;
        }

    if ((pick & CONTROL_PICK_CURRENT) && valid(current, false))
        return current;

    if (pick & CONTROL_PICK_ATTACKER)
        for (ObjectGuid const& guid : candidates)
        {
            Unit* unit = botAI->GetUnit(guid);
            if (unit && unit != current && valid(unit, false))
                return unit;
        }

    return nullptr;
}
}  // namespace ai::pvp

// Fires while FindControlInterruptTarget(spell, pick, minRange) has a target.
class ControlInterruptTrigger : public Trigger
{
public:
    ControlInterruptTrigger(PlayerbotAI* botAI, std::string const name, std::string const spell, uint8 pick,
                            float minRange = 0.0f)
        : Trigger(botAI, name), controlSpell(spell), pick(pick), minRange(minRange)
    {
    }

    bool IsActive() override
    {
        return ai::pvp::FindControlInterruptTarget(botAI, controlSpell, pick, minRange) != nullptr;
    }

private:
    std::string const controlSpell;
    uint8 const pick;
    float const minRange;
};

// Casts `spell` on FindControlInterruptTarget(spell, pick, minRange).
class CastControlInterruptAction : public CastSpellAction
{
public:
    CastControlInterruptAction(PlayerbotAI* botAI, std::string const name, std::string const spell, uint8 pick,
                               float minRange = 0.0f)
        : CastSpellAction(botAI, spell), actionName(name), pick(pick), minRange(minRange)
    {
    }

    std::string const getName() override { return actionName; }
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
    Unit* GetTarget() override { return ai::pvp::FindControlInterruptTarget(botAI, spell, pick, minRange); }
    bool isUseful() override { return GetTarget() && CastSpellAction::isUseful(); }

private:
    std::string const actionName;
    uint8 const pick;
    float const minRange;
};

#endif

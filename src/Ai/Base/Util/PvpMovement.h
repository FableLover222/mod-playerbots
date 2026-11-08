/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PVPMOVEMENT_H
#define PLAYERBOTS_PVPMOVEMENT_H

#include <cmath>

#include "Player.h"
#include "PlayerbotAI.h"
#include "PvpUtils.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

// PvP movement against enemy players: melee rear orbit and caster kiting. Shared by the "pvp rear orbit" /
// "pvp caster kite" triggers and actions (MovementActions.cpp); class kites (hunter / mage / warlock) reuse
// MovementAction::PvpRetreatStep. Callers gate on ai::pvp::IsInPvpCombat and !PlayerbotAI::IsLegacyPvp.
namespace ai::pvp
{
constexpr float CASTER_KITE_RANGE = 10.0f;        // a rooted / snared / controlled melee this close: step away
constexpr float CASTER_KITE_STEP = 8.0f;          // ~1.1 s of running
constexpr uint32 CASTER_KITE_INTERVAL_MS = 1500;  // between steps: room for an instant / short cast
constexpr uint32 HEALER_KITE_INTERVAL_MS = 2500;  // healer bots: a heal finishes between steps
constexpr uint32 KITE_STEP_INTERVAL_MS = 1200;    // mage / warlock kite steps
constexpr uint32 HUNTER_KITE_INTERVAL_MS = 1800;  // hunter kite steps: a shot fits between them

enum class RearOrbitClass
{
    None,
    Agile,       // rogue, cat druid, enhancement shaman: every 1.5-3 s
    Occasional,  // warrior, death knight (not tanks): every 3.5-6 s and only every other chance
};

inline RearOrbitClass GetRearOrbitClass(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_ROGUE:
            return RearOrbitClass::Agile;
        case CLASS_DRUID:
            return bot->GetShapeshiftForm() == FORM_CAT ? RearOrbitClass::Agile : RearOrbitClass::None;
        case CLASS_SHAMAN:
            return PlayerbotAI::IsMelee(bot) ? RearOrbitClass::Agile : RearOrbitClass::None;
        case CLASS_WARRIOR:
        case CLASS_DEATH_KNIGHT:
            return PlayerbotAI::IsTank(bot) ? RearOrbitClass::None : RearOrbitClass::Occasional;
        default:
            return RearOrbitClass::None;
    }
}

// The enemy player `target` faces the bot (bot in its frontal 180 degrees), stands still, and the bot is in melee
// range, free to move and not casting / channelling. The rate limit is the action's.
inline bool WantsRearOrbit(Player* bot, Unit* target)
{
    if (!target || !target->IsPlayer() || !target->IsAlive() || !target->IsInWorld() ||
        target->GetMapId() != bot->GetMapId())
        return false;

    if (bot->HasRootAura() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || bot->IsInWater() || bot->isMoving() ||
        bot->IsNonMeleeSpellCast(false) || IsStealthed(bot))
        return false;

    // A moving target is chased (orbiting a runner wastes the step).
    if (target->isMoving() || !bot->IsWithinMeleeRange(target))
        return false;

    return target->HasInArc(static_cast<float>(M_PI), bot);
}

// Casters with an escape but no class kite: priest, caster druid, elemental / restoration shaman, holy paladin.
// Hunters, mages and warlocks have "hunter kite" / "mage kite" / "warlock kite".
inline bool IsCasterKiteClass(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_PRIEST:
            return true;
        case CLASS_DRUID:
        {
            ShapeshiftForm const form = bot->GetShapeshiftForm();
            return form != FORM_CAT && form != FORM_BEAR && form != FORM_DIREBEAR && !PlayerbotAI::IsMelee(bot);
        }
        case CLASS_SHAMAN:
            return !PlayerbotAI::IsMelee(bot);
        case CLASS_PALADIN:
            return PlayerbotAI::IsHeal(bot);
        default:
            return false;
    }
}

// The global cooldown is running (StartRecoveryCategory 133 is the GCD category of every class).
inline bool IsGcdRunning(Player* bot)
{
    static SpellInfo const* const gcdSpell = sSpellMgr->GetSpellInfo(1752);  // Sinister Strike rank 1
    return gcdSpell && gcdSpell->StartRecoveryCategory && bot->GetGlobalCooldownMgr().HasGlobalCooldown(gcdSpell);
}

// Nothing to press right now: rogue / cat below 40 energy, warrior below 15 rage (stored x10).
inline bool IsResourceStarved(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_ROGUE:
        case CLASS_DRUID:
            return bot->getPowerType() == POWER_ENERGY && bot->GetPower(POWER_ENERGY) < 40;
        case CLASS_WARRIOR:
            return bot->GetPower(POWER_RAGE) < 150;
        default:
            return false;
    }
}
}  // namespace ai::pvp

#endif

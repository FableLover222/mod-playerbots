/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PVPCCTARGET_H
#define PLAYERBOTS_PVPCCTARGET_H

#include <cstring>
#include <string>
#include <vector>

#include "ArenaCoordValues.h"
#include "GenericSpellActions.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PvpPeel.h"
#include "PvpUtils.h"
#include "SpellAuraEffects.h"
#include "SpellMgr.h"
#include "Trigger.h"

// ---- Shared PvP crowd-control target finder ------------------------------------------------------------------------
// Audit: no caster picked the ENEMY HEALER for its crowd control. Fear / Hex fired only on a raid-marked (RTI) target,
// which arena bots never have, and Polymorph went to any non-target enemy above medium health with no healer priority
// and no diminishing returns. Every class CC in PvP (Fear, Polymorph, Hex, Cyclone, Wyvern Sting, Blind, Sap) now asks
// FindPvpCcTarget:
//   1. the enemy healer (talent spec), unless he is our kill target;
//   2. else an enemy melee player hitting our healer or the bot (or, per options, any member under a health line).
// A candidate is skipped when it is our kill target / current target / a target our team is bursting, already under
// anyone's control (or a teammate's control cast is in flight at it), immune (Divine Shield, Ice Block, Cyclone,
// Anti-Magic Shell, Cloak of Shadows, Berserker Rage, Fear Ward / Tremor Totem vs fears...), reflecting / grounded for a
// cast-bar spell, on exhausted diminishing returns for the spell's DR group, out of range or line of sight, or - for a
// control that damage breaks at once - carrying a damage-over-time effect that would break ours. Never for legacy bots.
namespace ai::pvp
{
enum PvpCcPick : uint8
{
    CC_PICK_HEALER = 1,  // the enemy healer only
    CC_PICK_PEEL = 2,    // the enemy melee on our healer / the bot only
    CC_PICK_ANY = 3      // healer first, then peel
};

struct PvpCcOptions
{
    uint8 pick = CC_PICK_ANY;
    float maxRange = 0.0f;          // 0: the spell's own max range (range talents included)
    bool damageCapped = false;      // fears survive some damage: damage-over-time on the target is tolerated
    bool preCombat = false;         // Sap: no PvP combat needed, the target must be out of combat
    bool peelSelf = true;           // peel the melee on the bot
    bool peelAnyMember = false;     // peel the melee on any member (else only our healers)
    float peelBelowPct = 101.0f;    // peel only off a victim below this health
    bool (*gate)(PlayerbotAI*) = nullptr;  // extra class condition (burst window, healing load, stealth...)
};

constexpr float CC_PEEL_MELEE_RANGE = 8.0f;
constexpr float CC_TREMOR_RADIUS = 30.0f;
constexpr uint32 CC_FEAR_WARD_AURA = 6346;

// `unit` is already under a control a new CC would overlap: stun, fear, incapacitate / polymorph / sap / hex (confuse),
// charm, Cyclone, sleep, banish, horror.
inline bool IsUnderAnyControl(Unit* unit)
{
    if (!unit)
        return false;

    constexpr uint64 CONTROL_MECHANICS = (1ULL << MECHANIC_POLYMORPH) | (1ULL << MECHANIC_SLEEP) |
                                         (1ULL << MECHANIC_BANISH) | (1ULL << MECHANIC_SAPPED) |
                                         (1ULL << MECHANIC_HORROR) | (1ULL << MECHANIC_DISORIENTED) |
                                         (1ULL << MECHANIC_KNOCKOUT);

    return unit->HasAuraType(SPELL_AURA_MOD_STUN) || unit->HasAuraType(SPELL_AURA_MOD_FEAR) ||
           unit->HasAuraType(SPELL_AURA_MOD_CONFUSE) || unit->HasAuraType(SPELL_AURA_MOD_CHARM) ||
           unit->HasAura(SPELL_CYCLONE) || unit->HasAuraWithMechanic(CONTROL_MECHANICS);
}

// Damage-over-time on `unit` (any caster): it breaks Polymorph / Hex / Blind / Sap / Wyvern Sting on the next tick.
inline bool HasPeriodicDamage(Unit* unit)
{
    return unit && (unit->HasAuraType(SPELL_AURA_PERIODIC_DAMAGE) || unit->HasAuraType(SPELL_AURA_PERIODIC_LEECH) ||
                    unit->HasAuraType(SPELL_AURA_PERIODIC_DAMAGE_PERCENT));
}

// A member of `team` (or its pet) is casting a loss-of-control spell at `unit`: do not double it.
inline bool TeamControlInFlight(Unit* unit, std::vector<Player*> const& team)
{
    for (Player* member : team)
    {
        for (Unit* caster : {static_cast<Unit*>(member), static_cast<Unit*>(member->GetPet())})
        {
            Spell* spell = GetHarmfulCastAt(caster, unit);
            if (spell && IsLossOfControlSpell(spell->m_spellInfo))
                return true;
        }
    }

    return false;
}

// An enemy Tremor Totem pulses within reach of `unit`: a fear would be removed within a second.
inline bool TremorCovers(Player* bot, Unit* unit, GuidVector const& enemies)
{
    for (ObjectGuid const& guid : enemies)
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (!enemy || enemy->getClass() != CLASS_SHAMAN)
            continue;

        ObjectGuid const totemGuid = enemy->m_SummonSlot[SUMMON_SLOT_TOTEM_EARTH];
        Unit* totem = totemGuid ? ObjectAccessor::GetUnit(*bot, totemGuid) : nullptr;
        if (totem && totem->IsAlive() && totem->GetUInt32Value(UNIT_CREATED_BY_SPELL) == TREMOR_TOTEM_SPELL &&
            totem->IsInMap(unit) && totem->GetExactDist2d(unit) <= CC_TREMOR_RADIUS)
            return true;
    }

    return false;
}

inline Unit* FindPvpCcTarget(PlayerbotAI* botAI, std::string const& spell, PvpCcOptions const& options = {})
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || botAI->IsLegacyPvp() || !bot->IsAlive() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return nullptr;

    if (!options.preCombat && !IsInPvpCombat(bot))
        return nullptr;

    if (options.gate && !options.gate(botAI))
        return nullptr;

    AiObjectContext* context = botAI->GetAiObjectContext();
    uint32 const spellId = context->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || bot->HasSpellCooldown(spellId))
        return nullptr;

    float const range = options.maxRange > 0.0f ? options.maxRange : info->GetMaxRange(false, bot);
    bool const fear = info->HasAura(SPELL_AURA_MOD_FEAR);
    bool const breaksOnDamage = !options.damageCapped && (info->AuraInterruptFlags & AURA_INTERRUPT_FLAG_TAKE_DAMAGE);

    Unit* currentTarget = context->GetValue<Unit*>("current target")->Get();
    Unit* killTarget = bot->InArena() ? context->GetValue<Unit*>("arena kill target")->Get() : nullptr;
    GuidVector const enemies = context->GetValue<GuidVector>("nearest enemy players")->Get();
    std::vector<Player*> const team = GroupMembersInRange(bot, CURE_HOLD_RANGE, true);

    auto valid = [&](Unit* unit) -> bool
    {
        if (!unit || !unit->IsPlayer() || !unit->IsAlive() || !unit->IsInWorld() || !unit->IsInMap(bot) ||
            !unit->IsHostileTo(bot) || unit == currentTarget || unit == killTarget)
            return false;

        if (bot->GetDistance(unit) > range || !bot->CanSeeOrDetect(unit) || !bot->IsWithinLOSInMap(unit))
            return false;

        if (options.preCombat && unit->IsInCombat())
            return false;

        if (IsUnderAnyControl(unit) || TeamControlInFlight(unit, team) || IsTeamBurstTarget(bot, unit))
            return false;

        if (IsDamageImmuneTurtle(unit) || unit->IsImmunedToSpell(info) || !DrAllowsSpell(unit, info) ||
            IsWastedIntoReflect(bot, unit, info))
            return false;

        if (info->DmgClass == SPELL_DAMAGE_CLASS_MAGIC &&
            (unit->HasAura(SPELL_ANTI_MAGIC_SHELL) || unit->HasAura(SPELL_CLOAK_OF_SHADOWS)))
            return false;

        if (fear && (unit->HasAura(CC_FEAR_WARD_AURA) || TremorCovers(bot, unit, enemies)))
            return false;

        return !breaksOnDamage || !HasPeriodicDamage(unit);
    };

    if (options.pick & CC_PICK_HEALER)
    {
        Unit* best = nullptr;
        float bestDistance = 0.0f;
        for (ObjectGuid const& guid : enemies)
        {
            Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
            if (!enemy || !ArenaKillTargetValue::IsHealerSpec(enemy) || !valid(enemy))
                continue;

            float const distance = bot->GetDistance(enemy);
            if (!best || distance < bestDistance)
            {
                best = enemy;
                bestDistance = distance;
            }
        }

        if (best)
            return best;
    }

    if (!(options.pick & CC_PICK_PEEL))
        return nullptr;

    // Victims, most important first: our healers (not the bot), the bot, then any member when allowed.
    std::vector<Player*> victims;
    for (Player* member : team)
        if (member != bot && ArenaKillTargetValue::IsHealerSpec(member))
            victims.push_back(member);
    if (options.peelSelf)
        victims.push_back(bot);
    if (options.peelAnyMember)
        for (Player* member : team)
            if (member != bot && !ArenaKillTargetValue::IsHealerSpec(member))
                victims.push_back(member);

    for (Player* victim : victims)
    {
        if (victim->GetHealthPct() >= options.peelBelowPct)
            continue;

        Unit* best = nullptr;
        float bestDistance = 0.0f;
        for (Unit* attacker : victim->getAttackers())
        {
            if (!attacker || attacker->GetVictim() != victim || attacker->GetDistance(victim) > CC_PEEL_MELEE_RANGE ||
                !valid(attacker))
                continue;

            float const distance = bot->GetDistance(attacker);
            if (!best || distance < bestDistance)
            {
                best = attacker;
                bestDistance = distance;
            }
        }

        if (best)
            return best;
    }

    return nullptr;
}

// ---- class gates -----------------------------------------------------------------------------------------------------

// Our burst window: the kill target is a player below 50% or held in a stun, or the bot runs a burst cooldown.
inline bool IsOurBurstWindow(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (target && target->IsAlive() && target->IsPlayer() &&
        (target->GetHealthPct() < 50.0f || target->HasAuraType(SPELL_AURA_MOD_STUN)))
        return true;

    for (char const* burst : {"shadow dance", "cold blood", "adrenaline rush", "killing spree", "arcane power",
                              "icy veins", "combustion", "metamorphosis", "bestial wrath", "avenging wrath"})
        if (botAI->HasAura(burst, bot))
            return true;

    return false;
}

// A healer only spends a global cooldown on CC while nobody in range needs a heal (all above 60%, mana above 20%).
inline bool HealerHasTimeForCc(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->GetPowerPct(POWER_MANA) < 20.0f)
        return false;

    for (Player* member : GroupMembersInRange(bot, CURE_HOLD_RANGE, true))
        if (member->GetHealthPct() < CURE_HOLD_HEALTH)
            return false;

    return true;
}

inline bool IsBotStealthed(PlayerbotAI* botAI) { return IsStealthed(botAI->GetBot()); }
}  // namespace ai::pvp

// Fires while FindPvpCcTarget(spell, options) has a target.
class PvpCcTrigger : public Trigger
{
public:
    PvpCcTrigger(PlayerbotAI* botAI, std::string const name, std::string const spell,
                 ai::pvp::PvpCcOptions const& options)
        : Trigger(botAI, name), ccSpell(spell), options(options)
    {
    }

    bool IsActive() override { return ai::pvp::FindPvpCcTarget(botAI, ccSpell, options) != nullptr; }

private:
    std::string const ccSpell;
    ai::pvp::PvpCcOptions const options;
};

// Casts `spell` on FindPvpCcTarget(spell, options).
class CastPvpCcAction : public CastSpellAction
{
public:
    CastPvpCcAction(PlayerbotAI* botAI, std::string const name, std::string const spell,
                    ai::pvp::PvpCcOptions const& options)
        : CastSpellAction(botAI, spell), actionName(name), options(options)
    {
    }

    std::string const getName() override { return actionName; }
    ActionThreatType getThreatType() override { return ActionThreatType::None; }
    Unit* GetTarget() override { return ai::pvp::FindPvpCcTarget(botAI, spell, options); }
    bool isUseful() override { return GetTarget() && CastSpellAction::isUseful(); }

protected:
    std::string const actionName;
    ai::pvp::PvpCcOptions const options;
};

#endif

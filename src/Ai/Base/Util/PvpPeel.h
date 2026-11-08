/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PVPPEEL_H
#define PLAYERBOTS_PVPPEEL_H

#include <ctime>
#include <string>

#include "GenericSpellActions.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "ServerFacade.h"
#include "SpellMgr.h"
#include "Trigger.h"

// PvP peels BEFORE the melee connects (5v5 telemetry: the caster comp lost its first bot at a median 17 s while its
// Howl / Death Coil / Roots came at a median 32 s, Psychic Scream at 17 s; only the mage, Frost Nova at 8 s, lived).
// The class peels fire on `getAttackers()` (a melee already beating on the bot); "pvp melee closing" fires on an enemy
// melee player running at the bot, not yet slowed. Callers gate on IsInPvpCombat and !PlayerbotAI::IsLegacyPvp.
namespace ai::pvp
{
constexpr float PEEL_CLOSING_RANGE = 15.0f;  // ~2 s of a melee's run: one global cooldown to peel before it connects
constexpr uint8 PEEL_BURST_MEMBERS = 2;      // group members (the bot included) aiming at a target = our burst target
constexpr time_t PEEL_KITE_WINDOW_S = 2;     // after our own slow / root / peel: may step from a full-speed melee

// Closest living enemy melee player (by spec) among `enemies`, within `range` yards of `bot` and in line of sight,
// aiming at the bot (melee victim or selection) and not yet slowed / rooted / controlled.
inline Player* FindClosingEnemyMelee(Player* bot, GuidVector const& enemies, float range)
{
    if (!bot)
        return nullptr;

    Player* closest = nullptr;
    float closestDistance = range;
    for (ObjectGuid const& guid : enemies)
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsInWorld() || enemy->GetMapId() != bot->GetMapId() ||
            !enemy->IsHostileTo(bot) || !IsTargeting(enemy, bot) || IsMovementImpaired(enemy) ||
            !PlayerbotAI::IsMelee(enemy, true))
            continue;

        float const distance = bot->GetDistance(enemy);
        if (distance > closestDistance || !bot->IsWithinLOSInMap(enemy))
            continue;

        closest = enemy;
        closestDistance = distance;
    }

    return closest;
}

// Our team is bursting `target`: at least PEEL_BURST_MEMBERS group members in range (the bot included) aim at it.
// A breakable control (fear) on it would break on the next hit and only spend its diminishing returns.
inline bool IsTeamBurstTarget(Player* bot, Unit* target)
{
    if (!bot || !target)
        return false;

    uint8 count = 0;
    for (Player* member : GroupMembersInRange(bot, CURE_HOLD_RANGE, true))
        if (IsTargeting(member, target) && ++count >= PEEL_BURST_MEMBERS)
            return true;

    return false;
}

// The bot's `spell` would land its control on `target`: diminishing returns allow it, and `target` is neither immune
// to it (Divine Shield, Ice Block, Cyclone, Anti-Magic Shell, Cloak of Shadows, Berserker Rage vs fear...).
inline bool CanPeelWith(PlayerbotAI* botAI, Unit* target, std::string const& spell)
{
    if (!target)
        return false;

    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || IsImmuneToBotDamage(target, true) || IsDamageImmuneTurtle(target) || target->IsImmunedToSpell(info))
        return false;

    return DrAllowsSpell(target, info);
}

// The bot cast one of its slows / roots / peels within the last PEEL_KITE_WINDOW_S seconds ("last spell cast time" is
// set by PlayerbotAI::CastSpell per spell name).
inline bool JustCastPeel(PlayerbotAI* botAI)
{
    static char const* const PEEL_SPELLS[] = {
        "earthbind totem", "frost shock",   "frost nova",     "cone of cold",   "entangling roots", "typhoon",
        "howl of terror",  "death coil",    "psychic scream", "psychic horror", "hammer of justice"};

    time_t const now = time(nullptr);
    for (char const* spell : PEEL_SPELLS)
    {
        if (!botAI->HasSpell(spell))
            continue;

        time_t const castAt = botAI->GetAiObjectContext()->GetValue<time_t>("last spell cast time", spell)->Get();
        if (castAt && now - castAt <= PEEL_KITE_WINDOW_S)
            return true;
    }

    return false;
}

// The melee player "pvp caster kite" steps away from: one already rooted / snared / controlled on the bot (the plain
// step), or - right after the bot's own slow / root / peel, the same sequence (Earthbind then step, Frost Nova then
// step) - a full-speed melee player on or closing on the bot.
inline Unit* FindCasterKiteMelee(PlayerbotAI* botAI, float range)
{
    Player* bot = botAI->GetBot();
    if (Unit* impaired = FindEnemyPlayerOnBot(bot, range, true))
        return impaired;

    if (!JustCastPeel(botAI))
        return nullptr;

    Unit* attacker = FindEnemyPlayerOnBot(bot, range, false);
    Player* melee = attacker ? attacker->ToPlayer() : nullptr;
    if (melee && PlayerbotAI::IsMelee(melee, true) && !IsHardControlled(melee))
        return melee;

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    return FindClosingEnemyMelee(bot, enemies, range);
}

// v52: the healer regroups with its partner so the partner can peel (bench v48: the Disc priest died 0.88 times a match
// with the hunter at 87%, often far apart). v54: no longer used by "pvp caster kite" (a full-speed melee follows; the
// steps only cost cast-time heals); FindHealerPartner still steers the kite steps from an impaired melee.
constexpr float HEALER_REGROUP_PARTNER_RANGE = 15.0f;  // partner farther than this: step towards it

// The closest living non-healer group member on the bot's map (the healer's damage partner), or nullptr.
inline Player* FindHealerPartner(Player* bot)
{
    Player* best = nullptr;
    float bestDistance = 0.0f;
    for (Player* member : GroupMembersInRange(bot, 60.0f, false))
    {
        if (PlayerbotAI::IsHeal(member, true))
            continue;

        float const distance = bot->GetDistance(member);
        if (!best || distance < bestDistance)
        {
            best = member;
            bestDistance = distance;
        }
    }

    return best;
}

// A healer bot (PvP, not legacy) with a full-speed enemy melee player on it, shielded (Power Word: Shield absorbs the
// pushback) and its partner more than HEALER_REGROUP_PARTNER_RANGE away: the melee to step away from (towards the
// partner), else nullptr.
inline Unit* FindHealerRegroupMelee(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsHeal(bot) || !bot->HasAuraType(SPELL_AURA_SCHOOL_ABSORB))
        return nullptr;

    Player* partner = FindHealerPartner(bot);
    if (!partner || bot->GetDistance(partner) <= HEALER_REGROUP_PARTNER_RANGE)
        return nullptr;

    Unit* attacker = FindEnemyPlayerOnBot(bot, 8.0f, false);
    Player* melee = attacker ? attacker->ToPlayer() : nullptr;
    return melee && PlayerbotAI::IsMelee(melee, true) && !IsHardControlled(melee) ? melee : nullptr;
}
}  // namespace ai::pvp

// An enemy melee player runs at this bot (within 15 yd, aiming at it) and is not slowed yet: peel before it connects.
// Each class strategy hangs its own peels on it (GenericWarlockStrategy, GenericPriestStrategy, ...).
class PvpMeleeClosingTrigger : public Trigger
{
public:
    PvpMeleeClosingTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp melee closing") {}

    bool IsActive() override
    {
        if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
            return false;

        return ai::pvp::FindClosingEnemyMelee(bot, AI_VALUE(GuidVector, "nearest enemy players"),
                                              ai::pvp::PEEL_CLOSING_RANGE) != nullptr;
    }
};

// A peel on the enemy melee closing on the bot (ai::pvp::FindClosingEnemyMelee), DR / immunity aware.
//  - `radius` > 0: cast around / in front of the bot (Howl of Terror, Psychic Scream, Frost Nova, Typhoon, Earthbind
//    Totem) once the melee is within `radius`; the bot turns to the melee first (Typhoon is a frontal cone).
//  - `breakable`: damage breaks it (fears): never on a target our team is bursting.
//  - `backupFor`: only while that spell is unknown or on cooldown (Death Coil behind Howl of Terror).
//  - `targetMelee` with `radius`: a frontal cone cast at the melee (Typhoon, like the stock "typhoon" action).
class CastPeelOnClosingMeleeAction : public CastSpellAction
{
public:
    CastPeelOnClosingMeleeAction(PlayerbotAI* botAI, std::string const name, std::string const spell, float radius,
                                 bool breakable, std::string const backupFor = "", bool targetMelee = false)
        : CastSpellAction(botAI, spell),
          actionName(name),
          radius(radius),
          breakable(breakable),
          backupFor(backupFor),
          targetMelee(targetMelee)
    {
    }

    std::string const getName() override { return actionName; }
    ActionThreatType getThreatType() override { return ActionThreatType::None; }

    Unit* GetTarget() override { return radius > 0.0f && !targetMelee ? bot : FindPeelTarget(); }

    bool isUseful() override
    {
        Unit* melee = FindPeelTarget();
        if (!melee || (radius > 0.0f && bot->GetDistance(melee) > radius))
            return false;

        if (!backupFor.empty() && botAI->HasSpell(backupFor))
        {
            uint32 const backupId = AI_VALUE2(uint32, "spell id", backupFor);
            if (backupId && !bot->HasSpellCooldown(backupId))
                return false;
        }

        return CastSpellAction::isUseful();
    }

    bool Execute(Event event) override
    {
        if (radius > 0.0f)
        {
            Unit* melee = FindPeelTarget();
            if (melee && !bot->HasInArc(CAST_ANGLE_IN_FRONT, melee))
                ServerFacade::instance().SetFacingTo(bot, melee);
        }

        return CastSpellAction::Execute(event);
    }

protected:
    Unit* FindPeelTarget()
    {
        if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
            return nullptr;

        Player* melee = ai::pvp::FindClosingEnemyMelee(bot, AI_VALUE(GuidVector, "nearest enemy players"),
                                                      ai::pvp::PEEL_CLOSING_RANGE);
        if (!melee || !ai::pvp::CanPeelWith(botAI, melee, spell))
            return nullptr;

        if (breakable && ai::pvp::IsTeamBurstTarget(bot, melee))
            return nullptr;

        return melee;
    }

    std::string const actionName;
    float const radius;
    bool const breakable;
    std::string const backupFor;
    bool const targetMelee;
};

#endif

/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PvpCastGate.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "Config.h"
#include "Creature.h"
#include "GameTime.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PvpUtils.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

namespace ai::pvp::castgate
{
namespace
{
constexpr uint64 STREAK_GAP_MS = 1000;           // a pause this long ends a "blocked" streak
constexpr uint64 REFLECT_RELEASE_MS = 5000;      // Spell Reflection lasts 5 s
constexpr uint64 GROUNDING_RELEASE_MS = 2000;    // then anything may eat the totem
constexpr uint64 GROUNDING_CHEAP_WAIT_MS = 750;  // a cheap cast waits this long for an instant first
constexpr int32 GROUNDING_LONG_CAST_MS = 2500;
constexpr uint64 ABANDON_WINDOW_MS = 10000;
constexpr uint32 ABANDON_MAX = 3;

struct State
{
    uint64 streakStartMs = 0;
    uint64 lastBlockMs = 0;
    uint64 abandonWindowMs = 0;
    uint32 abandons = 0;
};

std::mutex g_lock;
std::unordered_map<uint64, State> g_state;  // raw bot guid

uint64 NowMs() { return uint64(GameTime::GetGameTimeMS().count()); }

State& Get(Player* bot) { return g_state[bot->GetGUID().GetRawValue()]; }  // g_lock held

bool IsChaosBolt(SpellInfo const* info)
{
    return info->SpellFamilyName == SPELLFAMILY_WARLOCK && info->SpellName[0] &&
           !std::strcmp(info->SpellName[0], "Chaos Bolt");
}
}  // namespace

bool BlockedByReflectOrGrounding(Player* bot, Unit* target, SpellInfo const* info)
{
    if (!bot || !target || !info || target == bot || !target->IsPlayer() || !target->IsHostileTo(bot) ||
        !HasCastBar(bot, info))
        return false;

    bool const reflected = WouldBeReflected(target, info);
    if (!reflected && !WouldBeGrounded(target, info))
        return false;

    uint64 const now = NowMs();
    std::lock_guard<std::mutex> lock(g_lock);
    State& s = Get(bot);
    uint64 const blockedFor = now - s.lastBlockMs > STREAK_GAP_MS ? 0 : now - s.streakStartMs;

    bool block;
    if (reflected)
        block = blockedFor < REFLECT_RELEASE_MS;
    else if (blockedFor >= GROUNDING_RELEASE_MS)
        block = false;
    else if (IsLossOfControlSpell(info) || IsChaosBolt(info) || info->CalcCastTime(bot) >= GROUNDING_LONG_CAST_MS)
        block = true;
    else
        block = blockedFor < GROUNDING_CHEAP_WAIT_MS;

    // The streak runs while the target stays reflecting / grounded, also after the release: refreshing it only on a
    // block let it lapse 1 s after the release, so the next check (the cast-bar check runs every tick) blocked again
    // and cancelled the cast the release had allowed. (Bench: most frost mage Frostbolt cancels, ~half of them, are
    // the shaman dropping a fresh Grounding Totem on the cast bar - the intended cancel - so the share did not move.)
    if (now - s.lastBlockMs > STREAK_GAP_MS)
        s.streakStartMs = now;
    s.lastBlockMs = now;

    if (g_state.size() > 8192)  // bots that logged out
        for (auto it = g_state.begin(); it != g_state.end();)
            it = now - std::max(it->second.lastBlockMs, it->second.abandonWindowMs) > 60000 ? g_state.erase(it)
                                                                                            : std::next(it);
    return block;
}

bool TakeControlAbandon(Player* bot)
{
    if (!bot)
        return false;
    uint64 const now = NowMs();
    std::lock_guard<std::mutex> lock(g_lock);
    State& s = Get(bot);
    if (now - s.abandonWindowMs > ABANDON_WINDOW_MS)
    {
        s.abandonWindowMs = now;
        s.abandons = 0;
    }
    if (s.abandons >= ABANDON_MAX)
        return false;
    ++s.abandons;
    return true;
}

bool ControlAbandonExhausted(Player* bot)
{
    if (!bot)
        return false;
    uint64 const now = NowMs();
    std::lock_guard<std::mutex> lock(g_lock);
    auto it = g_state.find(bot->GetGUID().GetRawValue());
    return it != g_state.end() && now - it->second.abandonWindowMs <= ABANDON_WINDOW_MS &&
           it->second.abandons >= ABANDON_MAX;
}

// ---- own team's breakable CC: no bouncing / area damage into it ----------------------------------------------------
namespace
{
constexpr float MAX_ZONE_RADIUS = 40.0f;                 // "unlimited" radius entries
constexpr float CONE_ARC = 2.0944f;                      // 120 deg, wider than any 3.3.5 cone (24..104)
constexpr float SWEEP_RADIUS = 8.0f;                     // Sweeping Strikes / Blade Flurry extra-target reach
constexpr float KILLED_HEALTH_PCT = 35.0f;
constexpr uint8 MAX_TRIGGER_DEPTH = 2;
constexpr uint32 SPELL_SWEEPING_STRIKES = 12328;
constexpr uint32 SPELL_BLADE_FLURRY = 13877;

struct Zone
{
    enum Kind : uint8
    {
        AREA,
        CONE,
        CHAIN
    };

    Kind kind;
    bool atCaster;  // centred on the bot, else on the spell target
    float radius;   // area / cone radius, or the chain jump radius
    uint32 hops;    // chain: jumps followed through the visible enemies
};

// Scripted or self-aura AoE whose radius the SpellInfo does not carry (or carries only in a script).
struct NamedZone
{
    char const* name;
    bool atCaster;
    float radius;
};

constexpr NamedZone NAMED_ZONES[] = {
    {"Seed of Corruption", false, 15.0f}, {"Living Bomb", false, 10.0f}, {"Explosive Trap", true, 10.0f},
    {"Starfall", true, 30.0f},            {"Fan of Knives", true, 8.0f}, {"Whirlwind", true, 8.0f},
    {"Bladestorm", true, 8.0f},           {"Sweeping Strikes", true, SWEEP_RADIUS},
    {"Blade Flurry", true, SWEEP_RADIUS}, {"Volley", false, 8.0f},       {"Cleave", true, 8.0f},
};

bool IsAllyCheck(SpellTargetCheckTypes check)
{
    return check == TARGET_CHECK_ALLY || check == TARGET_CHECK_PARTY || check == TARGET_CHECK_RAID ||
           check == TARGET_CHECK_RAID_CLASS;
}

// The effect's area starts at the caster (Arcane Explosion, Consecration, Thunder Clap...), not at the target / dest.
bool CentredOnCaster(SpellImplicitTargetInfo const& a)
{
    if (a.GetSelectionCategory() == TARGET_SELECT_CATEGORY_CHANNEL)
        return false;

    SpellTargetReferenceTypes const ref = a.GetReferenceType();
    return ref == TARGET_REFERENCE_TYPE_CASTER ||
           (ref == TARGET_REFERENCE_TYPE_SRC && a.GetSelectionCategory() == TARGET_SELECT_CATEGORY_AREA);
}

void CollectZones(Player* bot, SpellInfo const* info, std::vector<Zone>& zones, uint8 depth, bool forceTarget)
{
    for (SpellEffectInfo const& eff : info->GetEffects())
    {
        if (!eff.IsEffect())
            continue;

        SpellTargetCheckTypes const checkA = eff.TargetA.GetCheckType();
        SpellTargetCheckTypes const checkB = eff.TargetB.GetCheckType();
        bool const enemy = checkA == TARGET_CHECK_ENEMY || checkB == TARGET_CHECK_ENEMY;
        if (!enemy && (IsAllyCheck(checkA) || IsAllyCheck(checkB)))  // Chain Heal, Holy Nova's heal...
            continue;

        bool const onTarget = forceTarget || !CentredOnCaster(eff.TargetA);

        // Hellfire, Bladestorm, Volley, Mind Sear, Hurricane...: the damage is a triggered spell.
        if (depth < MAX_TRIGGER_DEPTH && eff.TriggerSpell &&
            (eff.Effect == SPELL_EFFECT_TRIGGER_SPELL || eff.Effect == SPELL_EFFECT_TRIGGER_MISSILE ||
             eff.IsAura(SPELL_AURA_PERIODIC_TRIGGER_SPELL) || eff.IsAura(SPELL_AURA_PERIODIC_TRIGGER_SPELL_WITH_VALUE)))
            if (SpellInfo const* triggered = sSpellMgr->GetSpellInfo(eff.TriggerSpell); triggered && triggered != info)
                CollectZones(bot, triggered, zones, depth + 1, onTarget);

        if (!enemy && info->IsPositiveEffect(eff.EffectIndex))
            continue;

        if (eff.ChainTarget > 1)
        {
            uint32 chains = eff.ChainTarget;
            if (Player* modOwner = bot->GetSpellModOwner())
                modOwner->ApplySpellMod(info->Id, SPELLMOD_JUMP_TARGETS, chains);

            // Spell::SelectImplicitChainTargets
            float jump = info->DmgClass == SPELL_DAMAGE_CLASS_RANGED ? 7.5f : 10.0f;
            if (info->JumpDistance > 0.0f)
                jump = info->JumpDistance;
            bool const farBounce = info->HasAttribute(SPELL_ATTR4_BOUNCY_CHAIN_MISSILES) ||
                             info->DmgClass == SPELL_DAMAGE_CLASS_NONE || info->DmgClass == SPELL_DAMAGE_CLASS_MAGIC;
            bool const fromCaster = info->HasAttribute(SPELL_ATTR2_CHAIN_FROM_CASTER);
            // A small margin over the jump radius: the owner asked for ~12 yd on Chain Lightning.
            zones.push_back(
                {Zone::CHAIN, fromCaster && !forceTarget, jump + 2.0f, farBounce ? std::max(chains, 2u) - 1 : 1u});
        }

        if (eff.HasRadius() && (eff.IsTargetingArea() || eff.Effect == SPELL_EFFECT_PERSISTENT_AREA_AURA))
        {
            float const radius = std::min(eff.CalcRadius(bot), MAX_ZONE_RADIUS);
            bool const cone = eff.TargetA.GetSelectionCategory() == TARGET_SELECT_CATEGORY_CONE ||
                              eff.TargetB.GetSelectionCategory() == TARGET_SELECT_CATEGORY_CONE;
            if (radius > 0.0f)
                zones.push_back({cone ? Zone::CONE : Zone::AREA, cone || !onTarget, radius, 0});
        }
    }
}

bool InZone(Player* bot, Unit* centre, Zone const& zone, Unit* enemy)
{
    if (zone.kind == Zone::CONE && !bot->HasInArc(CONE_ARC, enemy))
        return false;
    return centre->GetDistance(enemy) <= zone.radius;
}
}  // namespace

bool BreaksTeamControl(Player* bot, Unit* target, SpellInfo const* info, GuidVector const& enemies)
{
    // No early IsPositive() out: Sweeping Strikes, Blade Flurry and Bladestorm are positive self auras.
    if (!bot || !info || info->IsPassive())
        return false;

    std::vector<Zone> zones;
    CollectZones(bot, info, zones, 0, false);

    if (char const* name = info->SpellName[0]; name && *name)
        for (NamedZone const& named : NAMED_ZONES)
            if (!std::strcmp(name, named.name))
            {
                zones.push_back({Zone::AREA, named.atCaster, named.radius, 0});
                break;
            }

    // Sweeping Strikes / Blade Flurry up: a multi-target melee attack also feeds the extra hit around the bot.
    if (!zones.empty() && info->DmgClass == SPELL_DAMAGE_CLASS_MELEE &&
        (bot->HasAura(SPELL_SWEEPING_STRIKES) || bot->HasAura(SPELL_BLADE_FLURRY)))
        zones.push_back({Zone::AREA, true, SWEEP_RADIUS, 0});

    if (zones.empty())
        return false;

    // The visible enemies and, among them, the ones in our side's breakable control (the primary target is the
    // target pickers' business: a single-target spell would hit it as well).
    Unit* primary = target && target != bot ? target : nullptr;
    std::vector<Unit*> visible;
    std::vector<Unit*> controlled;
    visible.reserve(enemies.size());
    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = ObjectAccessor::GetUnit(*bot, guid);
        if (!enemy || enemy == bot || !enemy->IsAlive() || !enemy->IsInMap(bot) ||
            std::find(visible.begin(), visible.end(), enemy) != visible.end())
            continue;
        visible.push_back(enemy);
        if (enemy != primary && ai::pvp::HasTeamBreakableControl(bot, enemy))
            controlled.push_back(enemy);
    }

    if (controlled.empty())
        return false;

    bool hits = false;
    for (Zone const& zone : zones)
    {
        Unit* centre = zone.atCaster || !primary ? static_cast<Unit*>(bot) : primary;
        if (zone.kind == Zone::CHAIN)
        {
            // Hops go through every visible enemy; only reaching a controlled one counts.
            std::vector<Unit*> frontier{centre};
            std::vector<bool> reached(visible.size(), false);
            for (uint32 hop = 0; hop < zone.hops && !frontier.empty() && !hits; ++hop)
            {
                std::vector<Unit*> next;
                for (size_t i = 0; i < visible.size(); ++i)
                {
                    Unit* enemy = visible[i];
                    if (reached[i] || enemy == centre)
                        continue;
                    for (Unit* from : frontier)
                        if (from->GetDistance(enemy) <= zone.radius)
                        {
                            reached[i] = true;
                            next.push_back(enemy);
                            break;
                        }
                }
                for (Unit* enemy : next)
                    if (std::find(controlled.begin(), controlled.end(), enemy) != controlled.end())
                        hits = true;
                frontier.swap(next);
            }
        }
        else
            for (Unit* enemy : controlled)
                if (InZone(bot, centre, zone, enemy))
                {
                    hits = true;
                    break;
                }

        if (hits)
            break;
    }

    if (!hits)
        return false;

    // Being killed with nothing else to hit: allow it.
    if (bot->GetHealthPct() < KILLED_HEALTH_PCT && !bot->getAttackers().empty())
    {
        bool const spellDamage = info->DmgClass == SPELL_DAMAGE_CLASS_MAGIC;
        bool otherTarget = false;
        for (Unit* enemy : visible)
            if (!ai::pvp::IsPoorPvpTarget(bot, enemy, spellDamage))
            {
                otherTarget = true;
                break;
            }
        if (!otherTarget)
            return false;
    }

    return true;
}

namespace
{
// FREEZE is left out on purpose: Frost Nova / Frostbite are roots (Freezing Trap counts through its MOD_STUN aura).
constexpr uint64 HARD_CC_MECHANICS =
    (1ULL << MECHANIC_STUN) | (1ULL << MECHANIC_FEAR) | (1ULL << MECHANIC_CHARM) | (1ULL << MECHANIC_POLYMORPH) |
    (1ULL << MECHANIC_SAPPED) | (1ULL << MECHANIC_SLEEP) | (1ULL << MECHANIC_HORROR) | (1ULL << MECHANIC_KNOCKOUT) |
    (1ULL << MECHANIC_DISORIENTED) | (1ULL << MECHANIC_BANISH);
constexpr int32 PERMANENT_CC_MS = 60000;
constexpr float CC_CAST_SCAN = 40.0f;
constexpr uint32 SPELL_DEEP_FREEZE = 44572;

bool IsHardCcAuraType(uint32 aura)
{
    switch (aura)
    {
        case SPELL_AURA_MOD_STUN:
        case SPELL_AURA_MOD_FEAR:
        case SPELL_AURA_MOD_CONFUSE:
        case SPELL_AURA_MOD_CHARM:
        case SPELL_AURA_MOD_POSSESS:
            return true;
        default:
            return false;
    }
}

uint64 HardCcMechanics(SpellInfo const* info)
{
    uint64 m = info->GetAllEffectsMechanicMask();
    if (info->Mechanic)
        m |= 1ULL << info->Mechanic;
    return m & HARD_CC_MECHANICS;
}

// `info` itself puts a hard control on its target (aura type or mechanic).
bool AppliesHardCc(SpellInfo const* info)
{
    if (!info || info->IsPositive())
        return false;
    if (HardCcMechanics(info))
        return true;
    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        if (IsHardCcAuraType(info->Effects[i].ApplyAuraName))
            return true;
    return false;
}

bool IsGapCloser(SpellInfo const* info)
{
    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        switch (info->Effects[i].Effect)
        {
            case SPELL_EFFECT_CHARGE:
            case SPELL_EFFECT_CHARGE_DEST:
            case SPELL_EFFECT_JUMP:
            case SPELL_EFFECT_JUMP_DEST:
                return true;
            default:
                break;
        }
    return false;
}

// The spell carrying the hard control of `info`: itself, or a spell it triggers on the target; nullptr if none.
SpellInfo const* HardCcCarrier(SpellInfo const* info)
{
    if (AppliesHardCc(info))
        return info;
    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
    {
        SpellEffectInfo const& eff = info->Effects[i];
        if ((eff.Effect == SPELL_EFFECT_TRIGGER_SPELL || eff.Effect == SPELL_EFFECT_TRIGGER_MISSILE) && eff.TriggerSpell)
            if (SpellInfo const* trig = sSpellMgr->GetSpellInfo(eff.TriggerSpell); AppliesHardCc(trig))
                return trig;
    }
    return nullptr;
}

// The longest hard control running on `u` (any caster), in ms; 0 if none.
int32 HardCcRemainingMs(Unit* u)
{
    int32 best = 0;
    for (auto const& [auraId, app] : u->GetAppliedAuras())
    {
        if (app->IsPositive())
            continue;
        Aura const* aura = app->GetBase();
        SpellInfo const* info = aura->GetSpellInfo();
        bool hard = HardCcMechanics(info) != 0;
        for (uint8 i = 0; i < MAX_SPELL_EFFECTS && !hard; ++i)
            if (AuraEffect const* eff = aura->GetEffect(i))
                hard = IsHardCcAuraType(eff->GetAuraType());
        if (!hard)
            continue;
        int32 const d = aura->GetDuration() < 0 ? PERMANENT_CC_MS : aura->GetDuration();
        best = std::max(best, d);
    }
    return best;
}

uint32 ChainLeadMs()
{
    int32 const lead = sConfigMgr->GetOption<int32>("BotTactics.Pvp.Chain.LeadMs", 300, false);
    return lead > 0 ? uint32(lead) : 0;
}
}  // namespace

bool WastesHardControl(Player* bot, Unit* target, SpellInfo const* info)
{
    if (!bot || !target || !info || target == bot || !target->IsAlive() || info->IsPositive() || IsGapCloser(info))
        return false;
    SpellInfo const* cc = HardCcCarrier(info);
    if (!cc || !bot->IsValidAttackTarget(target))
        return false;

    // Deep Freeze on a stun-immune creature turns into damage (spell_mage_deep_freeze_immunity_state).
    if (info->Id == SPELL_DEEP_FREEZE)
        if (Creature* c = target->ToCreature(); c && c->HasMechanicTemplateImmunity(1ULL << MECHANIC_STUN))
            return false;

    DiminishingGroup const group = GetDiminishingReturnsGroupForSpell(cc, false);
    bool const drImmune = group != DIMINISHING_NONE && target->GetDiminishing(group) >= DIMINISHING_LEVEL_IMMUNE;
    if (drImmune)
        return !IsDamagingSpell(info);  // a damage + control spell still hits; nothing left to waste

    // Already controlled past the chain window: land as the current control ends, not on top of it.
    uint32 const castMs = info->CalcCastTime(bot);
    uint32 const travelMs = info->Speed > 0.0f ? uint32(bot->GetDistance(target) / info->Speed * 1000.0f) : 0;
    int32 const remaining = HardCcRemainingMs(target);
    if (remaining > int32(castMs + travelMs + ChainLeadMs()))
    {
        LOG_DEBUG("playerbots", "PvP CC chain hold: {} holds {} on {} (hard control {} ms left)", bot->GetName(),
                  info->SpellName[0], target->GetName(), remaining);
        return true;
    }

    // A group member's hard control cast is already on its way to the target.
    for (Player* member : GroupMembersInRange(bot, CC_CAST_SCAN, false))
        if (Spell* sp = GetHarmfulCastAt(member, target))
            if (HardCcCarrier(sp->GetSpellInfo()))
                return true;

    return false;
}

bool OwnControlWindowOn() { return sConfigMgr->GetOption<bool>("Playerbots.OwnCcWindow", true, false); }

int32 TeamBreakableControlLeftMs(Player* bot, Unit* target)
{
    if (!bot || !target || !OwnControlWindowOn())
        return 0;

    int32 best = 0;
    for (auto const& [auraId, application] : target->GetAppliedAuras())
    {
        Aura const* aura = application->GetBase();
        SpellInfo const* info = aura->GetSpellInfo();
        if (application->IsPositive() || aura->IsPassive())
            continue;

        bool const fear = info->HasAura(SPELL_AURA_MOD_FEAR);
        if (!fear && !((info->AuraInterruptFlags & AURA_INTERRUPT_FLAG_TAKE_DAMAGE) && ai::pvp::IsLossOfControlSpell(info)))
            continue;

        Unit* caster = aura->GetCaster();
        Player* owner = caster ? caster->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        if (!owner || !(bot->IsInSameRaidWith(owner) ||
                        (bot->InBattleground() && owner->GetBgTeamId() == bot->GetBgTeamId())))
            continue;

        best = std::max(best, aura->IsPermanent() || aura->GetDuration() < 0 ? PERMANENT_CC_MS : aura->GetDuration());
    }
    return best;
}

int32 DamageLandingMs(Player* bot, Unit* target, SpellInfo const* info)
{
    if (!bot || !target || !info)
        return 0;
    if (info->IsAutoRepeatRangedSpell())
        return 0;  // wand / Auto Shot: the next shot can fire any moment

    bool direct = false;
    int32 firstTick = 0;
    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
    {
        SpellEffectInfo const& eff = info->Effects[i];
        switch (eff.Effect)
        {
            case SPELL_EFFECT_SCHOOL_DAMAGE:
            case SPELL_EFFECT_WEAPON_DAMAGE:
            case SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL:
            case SPELL_EFFECT_NORMALIZED_WEAPON_DMG:
            case SPELL_EFFECT_WEAPON_PERCENT_DAMAGE:
            case SPELL_EFFECT_HEALTH_LEECH:
            case SPELL_EFFECT_ENVIRONMENTAL_DAMAGE:
            case SPELL_EFFECT_POWER_BURN:
                direct = true;
                break;
            case SPELL_EFFECT_APPLY_AURA:
                switch (eff.ApplyAuraName)
                {
                    case SPELL_AURA_PERIODIC_DAMAGE:
                    case SPELL_AURA_PERIODIC_LEECH:
                    case SPELL_AURA_PERIODIC_DAMAGE_PERCENT:
                    case SPELL_AURA_PERIODIC_TRIGGER_SPELL:  // Arcane Missiles
                        if (eff.Amplitude > 0 && (!firstTick || eff.Amplitude < firstTick))
                            firstTick = eff.Amplitude;
                        break;
                    default:
                        break;
                }
                break;
            default:
                break;
        }
    }

    int32 ms = int32(info->CalcCastTime(bot));
    if (info->Speed > 0.0f)
        ms += int32(bot->GetDistance(target) / info->Speed * 1000.0f);
    // A pure damage-over-time (Corruption, Curse of Agony) or a channel (Drain Life, Mind Flay, Arcane Missiles)
    // first hurts on its first tick.
    if (!direct && firstTick)
        ms += firstTick;
    return ms;
}

bool BreaksOwnControlEarly(Player* bot, Unit* target, SpellInfo const* info)
{
    if (!bot || !target || target == bot || !info || info->IsPositive())
        return false;
    bool const channelTrigger = info->IsChanneled() && info->HasAura(SPELL_AURA_PERIODIC_TRIGGER_SPELL);
    if (!IsDamagingSpell(info) && !channelTrigger)
        return false;
    if (target->GetHealthPct() < BREAKABLE_CC_FINISH_HEALTH)
        return false;  // worth finishing: the control may break

    int32 const left = TeamBreakableControlLeftMs(bot, target);
    if (left <= 0)
        return false;

    int32 const landing = DamageLandingMs(bot, target, info);
    if (landing + OWN_CONTROL_LANDING_MARGIN_MS >= left)
        return false;  // the precast: lands as the control ends

    LOG_DEBUG("playerbots", "PvP own CC hold: {} holds {} on {} (lands in {} ms, control {} ms left)", bot->GetName(),
              info->SpellName[0], target->GetName(), landing, left);
    return true;
}

bool HoldsAutoAttackOnOwnControl(Player* bot, Unit* target)
{
    if (!bot || !target || target == bot || target->GetHealthPct() < BREAKABLE_CC_FINISH_HEALTH)
        return false;
    return TeamBreakableControlLeftMs(bot, target) > OWN_CONTROL_LANDING_MARGIN_MS;
}
}  // namespace ai::pvp::castgate

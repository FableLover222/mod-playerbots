/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Aq40ViscidusHelpers.h"
#include "Config.h"

#include <algorithm>
#include <list>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Aq40Helpers.h"
#include "Creature.h"
#include "Group.h"
#include "Item.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"

namespace TempleOfAhnQirajHelpers
{

namespace
{
    // Per map thread, so no lock: a bot only ever reads its own entry, and a stale entry is just a
    // cache miss (the GUID is re-resolved through ObjectAccessor on the bot's own map).
    struct ViscidusCacheEntry
    {
        uint32 stampMs = 0;
        ObjectGuid viscidus;
    };
    thread_local std::unordered_map<ObjectGuid, ViscidusCacheEntry> viscidusCache;
    constexpr uint32 VISCIDUS_CACHE_MS = 1000;

    bool IsUsableEnemy(Unit* u) { return u && u->IsInWorld() && u->IsAlive(); }

    float LowestGroupHealthPct(Player* bot)
    {
        float lowest = bot->GetHealthPct();
        Group* group = bot->GetGroup();
        if (!group)
            return lowest;

        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->IsInWorld() || !member->IsAlive() || member->GetMap() != bot->GetMap())
                continue;
            lowest = std::min(lowest, member->GetHealthPct());
        }
        return lowest;
    }

    uint32 GroupSlot(Player* bot)
    {
        Group* group = bot->GetGroup();
        if (!group)
            return 0;

        uint32 slot = 0;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member)
                continue;
            if (member == bot)
                return slot;
            ++slot;
        }
        return 0;
    }

    bool HasFrostWand(Player* bot)
    {
        Item* wand = bot->GetWeaponForAttack(RANGED_ATTACK);
        if (!wand)
            return false;
        ItemTemplate const* proto = wand->GetTemplate();
        return proto && proto->Class == ITEM_CLASS_WEAPON && proto->SubClass == ITEM_SUBCLASS_WEAPON_WAND &&
               proto->Damage[0].DamageType == SPELL_SCHOOL_FROST;
    }

    bool IsSwingingAt(Player* bot, Unit* target)
    {
        return bot->GetVictim() == target && bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING) &&
               bot->IsWithinMeleeRange(target);
    }

    // ---------------------------------------------------------------------------------------------
    // Diagnostics. Different instances update on parallel map threads: one lock, held briefly.
    // ---------------------------------------------------------------------------------------------
    struct InstanceDiag
    {
        std::string phaseKey;
        uint32 phaseSinceMs = 0;
        uint32 frozenCount = 0;
        uint32 lastStatusMs = 0;
        uint32 frostHitsSent = 0;
        std::unordered_set<ObjectGuid> activeLogged;
        std::unordered_set<ObjectGuid> swungThisFreeze;
    };
    struct BotDiag
    {
        uint32 frostOk = 0;
        uint32 frostFail = 0;
        uint32 windowOk = 0;
        uint32 windowFail = 0;
        uint32 lastReportMs = 0;
        bool firstFrostLogged = false;
        std::string lastSpell;
        uint32 lastMoveLogMs = 0;
        uint32 moveAttempts = 0;
        ObjectGuid lastGlob;
        uint32 lastGlobLogMs = 0;
    };
    std::mutex diagMutex;
    std::unordered_map<uint32, InstanceDiag> instanceDiag;
    std::unordered_map<ObjectGuid, BotDiag> botDiag;

    char const* PhaseName(ViscidusPhase phase)
    {
        switch (phase)
        {
            case ViscidusPhase::FROST: return "frost";
            case ViscidusPhase::FROZEN: return "frozen";
            case ViscidusPhase::GLOBS: return "globs";
            default: return "none";
        }
    }

    char const* RoleName(Player* bot)
    {
        if (PlayerbotAI::IsTank(bot))
            return "tank";
        if (PlayerbotAI::IsHeal(bot))
            return "heal";
        return PlayerbotAI::IsRanged(bot) ? "rdps" : "mdps";
    }

    void DiagObserve(Player* bot, Creature* viscidus, ViscidusPhase phase)
    {
        std::string key = PhaseName(phase);
        if (phase == ViscidusPhase::FROST)
        {
            if (viscidus->HasAura(SPELL_VISCIDUS_SLOWED_MORE))
                key += "/slowed-more(150+)";
            else if (viscidus->HasAura(SPELL_VISCIDUS_SLOWED))
                key += "/slowed(100+)";
        }

        uint32 const now = getMSTime();
        std::lock_guard<std::mutex> lock(diagMutex);
        InstanceDiag& inst = instanceDiag[bot->GetInstanceId()];

        if (inst.activeLogged.insert(bot->GetGUID()).second)
            LOG_INFO("playerbots",
                     "[AQ40:Viscidus] strategy active on {} (class {} {} lvl {}) dist {:.1f} inCombat {} phase {}",
                     bot->GetName(), uint32(bot->getClass()), RoleName(bot), bot->GetLevel(),
                     bot->GetExactDist2d(viscidus), bot->IsInCombat() ? 1 : 0, key);

        if (phase == ViscidusPhase::FROZEN && IsSwingingAt(bot, viscidus))
            inst.swungThisFreeze.insert(bot->GetGUID());

        if (key != inst.phaseKey)
        {
            bool const wasFrozen = inst.phaseKey.rfind("frozen", 0) == 0;
            if (wasFrozen)
                LOG_INFO("playerbots",
                         "[AQ40:Viscidus] frozen #{} ended after {} ms -> {} ({} bots seen white-swinging; hp {:.1f}%)",
                         inst.frozenCount, getMSTimeDiff(inst.phaseSinceMs, now), key, inst.swungThisFreeze.size(),
                         viscidus->GetHealthPct());
            if (phase == ViscidusPhase::FROZEN)
            {
                ++inst.frozenCount;
                inst.swungThisFreeze.clear();
            }
            LOG_INFO("playerbots", "[AQ40:Viscidus] phase {} -> {} (seen by {}) hp {:.1f}% after {} ms; frozen #{}",
                     inst.phaseKey.empty() ? "start" : inst.phaseKey, key, bot->GetName(), viscidus->GetHealthPct(),
                     inst.phaseSinceMs ? getMSTimeDiff(inst.phaseSinceMs, now) : 0, inst.frozenCount);
            inst.phaseKey = key;
            inst.phaseSinceMs = now;
        }

        if (!inst.lastStatusMs || getMSTimeDiff(inst.lastStatusMs, now) >= 30000)
        {
            inst.lastStatusMs = now;
            std::list<Creature*> slimes;
            bot->GetCreatureListWithEntryInGrid(slimes, NPC_VISCIDUS_TOXIC_SLIME, VISCIDUS_SEARCH_RANGE);
            LOG_INFO("playerbots",
                     "[AQ40:Viscidus] status: phase {} for {} ms, hp {:.1f}%, frozen so far {}, frost casts sent {}, "
                     "toxic slimes {}, bots active {}",
                     key, getMSTimeDiff(inst.phaseSinceMs, now), viscidus->GetHealthPct(), inst.frozenCount,
                     inst.frostHitsSent, slimes.size(), inst.activeLogged.size());
        }
    }

    // Lowest known rank of a spell, by name.
    uint32 LowestKnownRank(Player* bot, PlayerbotAI* botAI, std::string const& name)
    {
        uint32 const top = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
        if (!top)
            return 0;

        for (uint32 id = sSpellMgr->GetFirstSpellInChain(top); id; id = sSpellMgr->GetNextSpellInChain(id))
        {
            if (bot->HasSpell(id))
                return id;
            if (id == top)
                break;
        }
        return top;
    }

    // Fills `pick` if the bot knows `name`; returns true when it is castable now (in range, affordable,
    // off cooldown). A known-but-out-of-range spell still sets pick.wantRange so the caller can walk in.
    bool TryFrostSpell(Player* bot, PlayerbotAI* botAI, Unit* viscidus, std::string const& name, bool ground,
                       ViscidusFrostPick& pick)
    {
        uint32 const id = LowestKnownRank(bot, botAI, name);
        if (!id)
            return false;
        SpellInfo const* info = sSpellMgr->GetSpellInfo(id);
        if (!info)
            return false;

        if (bot->HasSpellCooldown(id))
            return false;
        // CanCastSpell ignores power; check it here so an OOM bot falls through to potions/evocation.
        if (info->PowerType == POWER_MANA &&
            int32(bot->GetPower(POWER_MANA)) < info->CalcPowerCost(bot, info->GetSchoolMask()))
            return false;
        bool const hasCastTime = info->IsChanneled() || info->CalcCastTime(bot) > 0;
        if (hasCastTime && bot->isMoving())
            return false;

        float const maxRange = info->GetMaxRange(false, bot);
        bool inRange;
        if (ground)
            inRange = bot->GetExactDist2d(viscidus) <= std::max(5.0f, maxRange - 1.0f);
        else
            inRange = maxRange <= 0.0f || bot->GetDistance(viscidus) <= std::max(1.0f, maxRange - 1.0f);

        if (!inRange)
        {
            // Walk to the LONGEST known frost range: the least walking.
            if (pick.wantRange <= 0.0f || maxRange - 3.0f > pick.wantRange)
            {
                pick.wantRange = std::max(4.0f, maxRange - 3.0f);
                if (!pick.spellId)
                {
                    pick.name = name;
                    pick.ground = ground;
                }
            }
            return false;
        }

        bool const castable = ground
            ? botAI->CanCastSpell(id, viscidus->GetPositionX(), viscidus->GetPositionY(), viscidus->GetPositionZ())
            : botAI->CanCastSpell(id, viscidus);
        if (!castable)
            return false;

        pick.spellId = id;
        pick.ground = ground;
        pick.inRange = true;
        pick.name = name;
        return true;
    }
}

bool IsViscidusGlob(Unit* unit)
{
    return unit && unit->IsCreature() && unit->GetEntry() == NPC_GLOB_OF_VISCIDUS;
}

Creature* FindViscidus(Player* bot, PlayerbotAI* botAI)
{
    if (!bot || bot->GetMapId() != AQ40_MAP_ID)
        return nullptr;
    // Home-server simple mode (core boss_viscidus.cpp, AQ40.Viscidus.Simple = 1): no shatter/globs, he dies to plain
    // damage, so the special freeze/shatter/glob logic is switched off and bots just fight normally.
    static bool const simpleViscidus = sConfigMgr->GetOption<bool>("AQ40.Viscidus.Simple", true);
    if (simpleViscidus)
        return nullptr;

    // Cheapest first: he is usually the current target.
    if (botAI)
    {
        Unit* current = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
        if (IsUsableEnemy(current) && current->GetEntry() == NPC_VISCIDUS)
            return current->ToCreature();
    }

    uint32 const now = getMSTime();
    ViscidusCacheEntry& entry = viscidusCache[bot->GetGUID()];
    if (entry.stampMs && getMSTimeDiff(entry.stampMs, now) < VISCIDUS_CACHE_MS)
    {
        if (entry.viscidus.IsEmpty())
            return nullptr;
        Creature* cached = ObjectAccessor::GetCreature(*bot, entry.viscidus);
        if (IsUsableEnemy(cached))
            return cached;
    }

    entry.stampMs = now;
    Creature* found = bot->FindNearestCreature(NPC_VISCIDUS, VISCIDUS_SEARCH_RANGE, true);
    entry.viscidus = found ? found->GetGUID() : ObjectGuid::Empty;
    return found;
}

ViscidusPhase GetViscidusPhase(Player* bot, PlayerbotAI* botAI)
{
    // NOT gated on the bot's own combat flag: DC healers parked far away drop out of combat and would
    // otherwise never see the phases.
    if (!bot || !bot->IsAlive())
        return ViscidusPhase::NONE;

    Creature* viscidus = FindViscidus(bot, botAI);
    if (!viscidus || !viscidus->IsInCombat())
        return ViscidusPhase::NONE;

    ViscidusPhase phase = ViscidusPhase::FROST;
    if (viscidus->HasAura(SPELL_VISCIDUS_FREEZE))
        phase = ViscidusPhase::FROZEN;
    // Exploding (stunned, ~3 s before the globs appear) or split into globs.
    else if (viscidus->HasAura(SPELL_VISCIDUS_STUN_SELF) || viscidus->HasAura(SPELL_VISCIDUS_INVIS_SELF))
        phase = ViscidusPhase::GLOBS;

    DiagObserve(bot, viscidus, phase);
    return phase;
}

bool IsViscidusFrostClass(Player* bot)
{
    uint8 const cls = bot->getClass();
    return cls == CLASS_MAGE || cls == CLASS_SHAMAN || cls == CLASS_DEATH_KNIGHT;
}

ViscidusFrostPick PickViscidusFrostSpell(Player* bot, PlayerbotAI* botAI, Unit* viscidus)
{
    ViscidusFrostPick pick;
    if (!viscidus)
        return pick;

    // Never cut our own cast short (a Blizzard channel is 8 counted hits).
    if (bot->IsNonMeleeSpellCast(false, false, true))
        return pick;

    // Lowest ranks throughout: a rank-1 hit counts exactly like a max-rank one and costs a fraction of
    // the mana (the previous attempt's mages spent the fight OOM).
    switch (bot->getClass())
    {
        case CLASS_MAGE:
        {
            float const manaPct = bot->GetMaxPower(POWER_MANA)
                ? 100.0f * bot->GetPower(POWER_MANA) / bot->GetMaxPower(POWER_MANA) : 0.0f;
            // Blizzard: 8 counted ticks per channel (~1/s), the best rate there is.
            if (manaPct >= 30.0f && TryFrostSpell(bot, botAI, viscidus, "blizzard", true, pick))
                return pick;
            if (TryFrostSpell(bot, botAI, viscidus, "frostbolt", false, pick))
                return pick;
            if (TryFrostSpell(bot, botAI, viscidus, "ice lance", false, pick))
                return pick;
            if (bot->GetDistance(viscidus) <= 8.0f && TryFrostSpell(bot, botAI, viscidus, "cone of cold", false, pick))
                return pick;
            break;
        }
        case CLASS_SHAMAN:
            if (TryFrostSpell(bot, botAI, viscidus, "frost shock", false, pick))
                return pick;
            break;
        case CLASS_DEATH_KNIGHT:
            if (TryFrostSpell(bot, botAI, viscidus, "howling blast", false, pick))
                return pick;
            if (TryFrostSpell(bot, botAI, viscidus, "icy touch", false, pick))
                return pick;
            if (TryFrostSpell(bot, botAI, viscidus, "frost strike", false, pick))
                return pick;
            break;
        default:
            break;
    }

    // Wand shots count when the wand deals frost damage (script checks the wand's Damage[0] type).
    if ((bot->getClass() == CLASS_PRIEST || bot->getClass() == CLASS_WARLOCK || bot->getClass() == CLASS_MAGE) &&
        HasFrostWand(bot) && !bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL) &&
        TryFrostSpell(bot, botAI, viscidus, "shoot", false, pick))
        return pick;

    return pick;
}

bool ViscidusShouldCastFrost(Player* bot, PlayerbotAI* botAI)
{
    if (GetViscidusPhase(bot, botAI) != ViscidusPhase::FROST)
        return false;

    // Healers keep healing unless the raid is comfortable.
    if (PlayerbotAI::IsHeal(bot) && LowestGroupHealthPct(bot) < VISCIDUS_HEALER_FROST_HP_PCT)
        return false;

    ViscidusFrostPick const pick = PickViscidusFrostSpell(bot, botAI, FindViscidus(bot, botAI));
    if (pick.spellId)
        return true;
    // Known frost spell, just out of range: walk in.
    return pick.wantRange > 0.0f && botAI->CanMove();
}

bool ViscidusIsShatterer(Player* bot, PlayerbotAI* botAI)
{
    if (!bot->IsAlive() || GetViscidusPhase(bot, botAI) != ViscidusPhase::FROZEN)
        return false;

    // He is frozen and casts nothing; only lingering poison ticks, so healers swing too unless needed.
    if (PlayerbotAI::IsHeal(bot) && LowestGroupHealthPct(bot) < VISCIDUS_HEALER_JOIN_HP_PCT)
        return false;

    return true;
}

bool ViscidusIsPrestaged(Player* bot, PlayerbotAI* botAI)
{
    if (!bot->IsAlive() || PlayerbotAI::IsHeal(bot) || IsViscidusFrostClass(bot))
        return false;
    if (GetViscidusPhase(bot, botAI) != ViscidusPhase::FROST)
        return false;
    Creature* viscidus = FindViscidus(bot, botAI);
    return viscidus && viscidus->HasAura(SPELL_VISCIDUS_SLOWED_MORE);
}

bool ViscidusShouldShatter(Player* bot, PlayerbotAI* botAI)
{
    if (!ViscidusIsShatterer(bot, botAI))
        return false;

    Creature* viscidus = FindViscidus(bot, botAI);
    if (!viscidus)
        return false;

    bool const swinging = IsSwingingAt(bot, viscidus) && !bot->IsNonMeleeSpellCast(false, false, true) &&
                          !bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL);
    return !swinging;
}

bool ViscidusShouldPrestage(Player* bot, PlayerbotAI* botAI)
{
    if (!ViscidusIsPrestaged(bot, botAI))
        return false;

    Creature* viscidus = FindViscidus(bot, botAI);
    return viscidus && !IsSwingingAt(bot, viscidus);
}

Unit* GetViscidusGlobTarget(Player* bot, PlayerbotAI* /*botAI*/)
{
    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, NPC_GLOB_OF_VISCIDUS, VISCIDUS_SEARCH_RANGE);

    std::vector<Creature*> globs;
    for (Creature* glob : found)
        if (IsUsableEnemy(glob) && bot->IsValidAttackTarget(glob))
            globs.push_back(glob);

    if (globs.empty())
        return nullptr;

    // Closest to arrival first; spread the raid over the leading few (AoE does the rest as they bunch).
    std::sort(globs.begin(), globs.end(), [](Creature* a, Creature* b)
    {
        return a->GetExactDist2d(VISCIDUS_ROOM_CENTER) < b->GetExactDist2d(VISCIDUS_ROOM_CENTER);
    });

    uint32 const spread = std::min<uint32>(VISCIDUS_GLOB_SPREAD, uint32(globs.size()));
    return globs[GroupSlot(bot) % spread];
}

bool ViscidusShouldSwitchToGlob(Player* bot, PlayerbotAI* botAI)
{
    if (GetViscidusPhase(bot, botAI) != ViscidusPhase::GLOBS)
        return false;

    Unit* current = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (IsViscidusGlob(current) && IsUsableEnemy(current) && bot->GetVictim() == current)
        return false;

    return GetViscidusGlobTarget(bot, botAI) != nullptr;
}

Unit* GetViscidusToxinNearBot(Player* bot)
{
    if (!bot || bot->GetMapId() != AQ40_MAP_ID || !bot->IsAlive())
        return nullptr;

    // Precise: an aura on us cast by a Toxic Slime means we stand in its cloud.
    for (auto const& [spellId, app] : bot->GetAppliedAuras())
    {
        Aura const* aura = app ? app->GetBase() : nullptr;
        if (!aura)
            continue;
        ObjectGuid const caster = aura->GetCasterGUID();
        if (caster.IsCreature() && caster.GetEntry() == NPC_VISCIDUS_TOXIC_SLIME)
            if (Unit* slime = ObjectAccessor::GetUnit(*bot, caster))
                return slime;
    }

    // Fallback (Toxin may hit through a triggered spell that leaves no aura): standing on top of one.
    return bot->FindNearestCreature(NPC_VISCIDUS_TOXIC_SLIME, VISCIDUS_TOXIN_RADIUS, true);
}

bool ViscidusShouldAvoidToxin(Player* bot, PlayerbotAI* botAI)
{
    if (!GetViscidusToxinNearBot(bot))
        return false;

    // The slimes never despawn; a melee spot on a frozen (or nearly frozen) boss is worth some poison.
    if (bot->GetHealthPct() > VISCIDUS_TOXIN_IGNORE_HP_PCT &&
        (ViscidusIsShatterer(bot, botAI) || ViscidusIsPrestaged(bot, botAI)))
        return false;

    return true;
}

void ViscidusDiagFrostCast(Player* bot, ViscidusFrostPick const& pick, bool ok)
{
    uint32 const now = getMSTime();
    std::lock_guard<std::mutex> lock(diagMutex);
    BotDiag& d = botDiag[bot->GetGUID()];
    if (ok)
    {
        ++d.frostOk;
        ++d.windowOk;
        ++instanceDiag[bot->GetInstanceId()].frostHitsSent;
    }
    else
    {
        ++d.frostFail;
        ++d.windowFail;
    }
    d.lastSpell = pick.name;

    if (ok && !d.firstFrostLogged)
    {
        d.firstFrostLogged = true;
        LOG_INFO("playerbots", "[AQ40:Viscidus] {} first frost cast: {} (spell {}{}), mana {}/{}", bot->GetName(),
                 pick.name, pick.spellId, pick.ground ? ", ground" : "", bot->GetPower(POWER_MANA),
                 bot->GetMaxPower(POWER_MANA));
        d.lastReportMs = now;
    }
    else if (getMSTimeDiff(d.lastReportMs, now) >= 10000 && (d.windowOk || d.windowFail))
    {
        LOG_INFO("playerbots",
                 "[AQ40:Viscidus] {} frost casts last {}s: ok {} failed {} (total ok {} failed {}), last {}, mana {}/{}",
                 bot->GetName(), getMSTimeDiff(d.lastReportMs, now) / 1000, d.windowOk, d.windowFail, d.frostOk,
                 d.frostFail, d.lastSpell, bot->GetPower(POWER_MANA), bot->GetMaxPower(POWER_MANA));
        d.windowOk = 0;
        d.windowFail = 0;
        d.lastReportMs = now;
    }
}

void ViscidusDiagMove(Player* bot, char const* what, Unit* target, bool ok)
{
    uint32 const now = getMSTime();
    std::lock_guard<std::mutex> lock(diagMutex);
    BotDiag& d = botDiag[bot->GetGUID()];
    ++d.moveAttempts;
    if (d.lastMoveLogMs && getMSTimeDiff(d.lastMoveLogMs, now) < 3000)
        return;
    d.lastMoveLogMs = now;
    LOG_INFO("playerbots",
             "[AQ40:Viscidus] {} {}: dist {:.1f} inMelee {} victim {} meleeState {} casting {} canMove {} ok {} "
             "(attempts {})",
             bot->GetName(), what, target ? bot->GetDistance(target) : -1.0f,
             target && bot->IsWithinMeleeRange(target) ? 1 : 0,
             bot->GetVictim() ? bot->GetVictim()->GetName() : "-",
             bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING) ? 1 : 0,
             bot->IsNonMeleeSpellCast(false, false, false) ? 1 : 0,
             bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || bot->IsRooted() ? 0 : 1, ok ? 1 : 0, d.moveAttempts);
}

void ViscidusDiagGlob(Player* bot, Unit* glob, bool ok)
{
    uint32 const now = getMSTime();
    std::lock_guard<std::mutex> lock(diagMutex);
    BotDiag& d = botDiag[bot->GetGUID()];
    ObjectGuid const guid = glob ? glob->GetGUID() : ObjectGuid::Empty;
    if (guid == d.lastGlob && d.lastGlobLogMs && getMSTimeDiff(d.lastGlobLogMs, now) < 5000)
        return;
    d.lastGlob = guid;
    d.lastGlobLogMs = now;
    LOG_INFO("playerbots", "[AQ40:Viscidus] {} glob target {} dist {:.1f} toCenter {:.1f} hp {:.0f}% attack {}",
             bot->GetName(), glob ? glob->GetGUID().GetCounter() : 0, glob ? bot->GetDistance(glob) : -1.0f,
             glob ? glob->GetExactDist2d(VISCIDUS_ROOM_CENTER) : -1.0f, glob ? glob->GetHealthPct() : 0.0f,
             ok ? 1 : 0);
}

}  // namespace TempleOfAhnQirajHelpers

/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "WarriorTriggers.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "WarriorPvpHelper.h"
#include "GenericBuffUtils.h"
#include "Item.h"
#include "CellImpl.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"

#include <algorithm>
#include <cstdint>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace
{
constexpr uint32 SPELL_VIGILANCE = 50720;
constexpr uint32 SPELL_SHATTERING_THROW = 64382;
constexpr uint32 SPELL_DIVINE_SHIELD = 642;
constexpr uint32 SPELL_ICE_BLOCK = 45438;
// Hand of Protection ranks 1-3 (41450 is an NPC-only "Blessing of Protection", never seen on players in 3.3.5)
constexpr uint32 SPELL_HAND_OF_PROTECTION_RANKS[] = { 1022, 5599, 10278 };
constexpr uint32 SPELL_COMMANDING_PRESENCE_RANKS[] = { 12318, 12857, 12858, 12860, 12861 };

bool HasShatterableImmunity(Unit* unit)
{
    if (unit->HasAura(SPELL_DIVINE_SHIELD) || unit->HasAura(SPELL_ICE_BLOCK))
        return true;

    for (uint32 spellId : SPELL_HAND_OF_PROTECTION_RANKS)
        if (unit->HasAura(spellId))
            return true;

    return false;
}
}

bool BloodrageBuffTrigger::IsActive()
{
    return AI_VALUE2(uint8, "health", "self target") >= sPlayerbotAIConfig.MediumHealth &&
           AI_VALUE2(uint8, "rage", "self target") < 20;
}

bool VigilanceTrigger::IsActive()
{
    if (!bot->HasSpell(SPELL_VIGILANCE))
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive())
            continue;

        // The action casts Vigilance on dps, but the trigger fails if any party member has
        // Vigilance from the bot (so the player can have a bot cast Vigilance on any group member).
        if (member->HasAura(SPELL_VIGILANCE, bot->GetGUID()))
            return false;
    }

    return true;
}

bool ShatteringThrowTrigger::IsActive()
{
    // PvP: also stance, rage, 30 yd range and line of sight, so a cast that cannot start never holds the slot.
    if (ai::pvp::IsInPvpCombat(bot) && !botAI->IsLegacyPvp())
        return FindPvpShatteringThrowTarget(botAI) != nullptr;

    if (!bot->HasSpell(SPELL_SHATTERING_THROW) || bot->HasSpellCooldown(SPELL_SHATTERING_THROW))
        return false;

    GuidVector enemies = AI_VALUE(GuidVector, "possible targets");

    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = botAI->GetUnit(guid);
        if (!enemy || !enemy->IsAlive() || enemy->IsFriendlyTo(bot))
            continue;

        if (bot->IsWithinDistInMap(enemy, 25.0f) &&
            HasShatterableImmunity(enemy))
        {
            return true;
        }
    }

    return false;
}

bool BattleShoutTrigger::IsActive()
{
    if (!BuffTrigger::IsActive())
        return false;

    uint32 battleShoutSpellId = AI_VALUE2(uint32, "spell id", "battle shout");
    if (!battleShoutSpellId)
        return false;

    SpellInfo const* bsInfo = sSpellMgr->GetSpellInfo(battleShoutSpellId);
    if (!bsInfo)
        return false;

    int32 bsApValue = 0;
    for (uint8 eff = 0; eff < MAX_SPELL_EFFECTS; ++eff)
    {
        if (bsInfo->Effects[eff].ApplyAuraName == SPELL_AURA_MOD_ATTACK_POWER)
        {
            bsApValue = bsInfo->Effects[eff].BasePoints + 1;
            break;
        }
    }
    if (!bsApValue)
        return false;

    static const float commandingPresenceBonus[]   = {
        0.05f, 0.10f, 0.15f, 0.20f, 0.25f };

    float cpBonus = 0.0f;
    for (int rank = 4; rank >= 0; --rank)
    {
        if (bot->HasAura(SPELL_COMMANDING_PRESENCE_RANKS[rank]))
        {
            cpBonus = commandingPresenceBonus[rank];
            break;
        }
    }
    int32 effectiveBsAp = int32(bsApValue * (1.0f + cpBonus));

    static char const* blessingNames[] = {
        "blessing of might", "greater blessing of might", nullptr
    };
    for (int i = 0; blessingNames[i] != nullptr; ++i)
    {
        Aura* bom = botAI->GetAura(blessingNames[i], bot);
        if (!bom)
            continue;

        SpellInfo const* bomInfo = bom->GetSpellInfo();
        if (!bomInfo)
            continue;

        for (uint8 eff = 0; eff < MAX_SPELL_EFFECTS; ++eff)
        {
            if (bomInfo->Effects[eff].ApplyAuraName == SPELL_AURA_MOD_ATTACK_POWER)
            {
                int32 bomApValue = bomInfo->Effects[eff].BasePoints + 1;
                if (bomApValue >= effectiveBsAp)
                    return false;
                break;
            }
        }
    }

    return true;
}

namespace
{
constexpr float INTERCEPT_MIN_RANGE = 8.0f;
constexpr float INTERCEPT_MAX_RANGE = 25.0f;
constexpr float DISARM_PRESSURE_HEALTH = 75.0f;
// Swap to Berserker Stance + Pummel takes two AI ticks; a heal closer to landing than this is not worth the swap.
constexpr int32 PUMMEL_SWAP_MIN_CAST_LEFT_MS = 400;

// Arms PvP stance discipline: Pummel needs Berserker Stance and every swap dumps rage (twice, counting the swap back
// to Battle Stance). Telemetry showed ~13 Berserker swaps per arena match, one per Pummel on anything casting. The
// swap is only worth it to stop a healer-spec player's heal; once in Berserker Stance any interruptible cast is fine.
bool PummelWorthStanceSwap(PlayerbotAI* botAI, Unit* target)
{
    if (botAI->HasAura("berserker stance", botAI->GetBot()))
        return true;

    Player* player = target ? target->ToPlayer() : nullptr;
    if (!player || !PlayerbotAI::IsHeal(player, true))
        return false;

    if (Spell* spell = player->GetCurrentSpell(CURRENT_GENERIC_SPELL))
        if (spell->m_spellInfo->IsPositive() && spell->GetCastTimeRemaining() >= PUMMEL_SWAP_MIN_CAST_LEFT_MS)
            return true;

    Spell* channel = player->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    return channel && channel->m_spellInfo->IsPositive();
}
}

bool SuddenDeathTrigger::IsActive()
{
    if (!HasAuraTrigger::IsActive())
        return false;

    if (botAI->IsLegacyPvp())
        return true;

    if (!ai::pvp::IsInPvpCombat(bot))
        return true;

    // PvP: Mortal Strike (healing debuff, higher damage) first when it is castable; the proc lasts long enough.
    uint32 msId = AI_VALUE2(uint32, "spell id", "mortal strike");
    if (!msId || !bot->HasSpell(msId) || bot->HasSpellCooldown(msId))
        return true;

    SpellInfo const* msInfo = sSpellMgr->GetSpellInfo(msId);
    return !msInfo || !ai::pvp::HasPowerForSpell(bot, msInfo);
}

bool PvpPummelTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    return target && botAI->IsInterruptableSpellCasting(target, "pummel") &&
           ai::warrior::CanUseIgnoringStance(botAI, "pummel", target) && PummelWorthStanceSwap(botAI, target);
}

bool PvpPummelOnEnemyHealerTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* healer = AI_VALUE2(Unit*, "enemy healer target", "pummel");
    return healer && ai::warrior::CanUseIgnoringStance(botAI, "pummel", healer) &&
           PummelWorthStanceSwap(botAI, healer);
}

bool PvpInterceptTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsPlayer() ||
        !ai::warrior::CanUseIgnoringStance(botAI, "intercept", target, INTERCEPT_MIN_RANGE, INTERCEPT_MAX_RANGE))
        return false;

    // Arena leash: do not jump onto a target our healer cannot reach.
    if (bot->InArena())
        if (Player* healer = ai::warrior::FindGroupHealer(bot))
            if (healer->GetDistance(target) > ai::warrior::PVP_HEALER_LEASH)
                return false;

    return true;
}

namespace
{
// Hamstring is renewed when the target's longest snare or root ends within this window.
constexpr int32 HAMSTRING_REFRESH_MS = 2000;

// Milliseconds left on the longest movement slow or root on `unit`: 0 when none, INT32_MAX for one without a timer.
int32 LongestSnareRemainingMs(Unit* unit)
{
    int32 longest = 0;
    for (AuraType type : { SPELL_AURA_MOD_DECREASE_SPEED, SPELL_AURA_MOD_ROOT })
    {
        for (AuraEffect const* effect : unit->GetAuraEffectsByType(type))
        {
            if (type == SPELL_AURA_MOD_DECREASE_SPEED && effect->GetAmount() >= 0)
                continue;

            Aura const* aura = effect->GetBase();
            int32 const remaining = aura->GetDuration() < 0 ? INT32_MAX : aura->GetDuration();
            longest = std::max(longest, remaining);
        }
    }

    return longest;
}
}  // namespace

bool PvpHamstringTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->IsLegacyPvp() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsPlayer() || !target->IsAlive() || !bot->IsWithinMeleeRange(target))
        return false;

    // Only when the target has no snare (any source) or the longest one is about to run out: telemetry showed ~23
    // Hamstrings per match. A stunned target is fine (the snare is in place when the stun breaks).
    if (LongestSnareRemainingMs(target) >= HAMSTRING_REFRESH_MS)
        return false;

    // Battle or Berserker Stance, known, rage (CanCastSpell skips power), and the target not immune to it (Hand of
    // Freedom, Divine Shield, Bladestorm...): a refused Hamstring is a wasted GCD and keeps the trigger firing.
    if (!botAI->HasAura("battle stance", bot) && !botAI->HasAura("berserker stance", bot))
        return false;

    uint32 hamstringId = AI_VALUE2(uint32, "spell id", "hamstring");
    SpellInfo const* info = hamstringId ? sSpellMgr->GetSpellInfo(hamstringId) : nullptr;
    return info && bot->HasSpell(hamstringId) && ai::pvp::HasPowerForSpell(bot, info) &&
           !target->IsImmunedToSpell(info);
}

bool PvpDisarmTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!ai::warrior::IsWeaponMeleePlayer(target) || target->HasAuraType(SPELL_AURA_MOD_DISARM) ||
        target->HasAuraType(SPELL_AURA_MOD_STUN) || !ai::warrior::CanUseIgnoringStance(botAI, "disarm", target))
        return false;

    Unit* victim = target->GetVictim();
    if (!victim || !victim->IsPlayer())
        return false;

    if (victim != bot && !(bot->GetGroup() && victim->ToPlayer()->IsInSameGroupWith(bot)))
        return false;

    return victim->GetHealthPct() < DISARM_PRESSURE_HEALTH;
}

// ---- PvP round 2 ----------------------------------------------------------------------------------------------------

namespace
{
constexpr float INTIMIDATING_SHOUT_RANGE = 8.0f;
constexpr float PEEL_HEALER_HEALTH = 80.0f;
constexpr float PEEL_PARTNER_HEALTH = 60.0f;
constexpr float PIERCING_HOWL_RADIUS = 9.0f;  // 10 yd spell radius, a little margin for movement
constexpr uint8 PIERCING_HOWL_MIN_PLAYERS = 2;
constexpr int32 SPELL_REFLECTION_LANDING_MS = 1000;

// Known, off cooldown and affordable (rage); nullptr otherwise. Stance is not checked.
SpellInfo const* ReadyWarriorSpell(PlayerbotAI* botAI, std::string const& name)
{
    Player* bot = botAI->GetBot();
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    if (!spellId || !bot->HasSpell(spellId) || bot->HasSpellCooldown(spellId))
        return nullptr;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    return ai::pvp::HasPowerForSpell(bot, info) ? info : nullptr;
}
}  // namespace

Unit* FindIntimidatingShoutPeelTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group || !ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return nullptr;

    SpellInfo const* shout = ReadyWarriorSpell(botAI, "intimidating shout");
    if (!shout)
        return nullptr;

    // The kill target is excluded: the bot keeps hitting it and would break the fear at once.
    Unit* killTarget = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !member->IsInMap(bot))
            continue;

        float const threshold = PlayerbotAI::IsHeal(member) ? PEEL_HEALER_HEALTH : PEEL_PARTNER_HEALTH;
        if (member->GetHealthPct() >= threshold)
            continue;

        Unit* enemy = ai::pvp::FindEnemyPlayerMeleeing(bot, member, INTIMIDATING_SHOUT_RANGE, killTarget);
        if (enemy && ai::pvp::DrAllows(enemy, DIMINISHING_FEAR) && !enemy->IsImmunedToSpell(shout) &&
            bot->IsWithinLOSInMap(enemy))
            return enemy;
    }

    return nullptr;
}

namespace
{
struct AntiStealthMemory
{
    struct Seen
    {
        float x = 0, y = 0, z = 0;
        uint32 ms = 0;
    };
    std::unordered_map<uint64, Seen> seen;  // enemy players last seen by this bot
    uint64 key = 0;                         // the disappearance being answered: enemy + ms it was last seen
    uint32 seenMs = 0;
    uint32 lastMs = 0;
    uint8 tries = 0;
};

std::mutex antiStealthLock;
std::unordered_map<uint64, AntiStealthMemory> antiStealthMemory;

// Map update threads: the lock guards the outer map only, an entry is used by its own bot's thread alone.
AntiStealthMemory& AntiStealthOf(Player* bot)
{
    std::lock_guard<std::mutex> lock(antiStealthLock);
    return antiStealthMemory[bot->GetGUID().GetRawValue()];
}
}  // namespace

uint32 FindAntiStealthAoe(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->IsLegacyPvp())
        return 0;

    AntiStealthMemory& mem = AntiStealthOf(bot);
    uint32 const now = getMSTime();
    std::vector<Player*> players;
    Acore::AnyPlayerInObjectRangeCheck check(bot, 40.0f, true);
    Acore::PlayerListSearcher<Acore::AnyPlayerInObjectRangeCheck> searcher(bot, players, check);
    Cell::VisitObjects(bot, searcher, 40.0f);

    bool const canAct = !bot->HasUnitState(UNIT_STATE_LOST_CONTROL);
    uint32 pick = 0;
    for (Player* p : players)
    {
        if (p == bot || !bot->IsHostileTo(p))
            continue;

        uint64 const key = p->GetGUID().GetRawValue();
        AntiStealthMemory::Seen& sn = mem.seen[key];
        if (bot->CanSeeOrDetect(p))
        {
            sn.x = p->GetPositionX();
            sn.y = p->GetPositionY();
            sn.z = p->GetPositionZ();
            sn.ms = now;
            continue;
        }
        if (pick || !canAct || !sn.ms || !p->HasStealthAura())
            continue;

        uint32 const age = getMSTimeDiff(sn.ms, now);
        if (age > 3000)
            continue;
        if (mem.key != key || mem.seenMs != sn.ms)
        {
            mem.key = key;
            mem.seenMs = sn.ms;
            mem.tries = 0;
            mem.lastMs = 0;
        }
        if (mem.tries >= 2 || (mem.lastMs && getMSTimeDiff(mem.lastMs, now) < 1500))
            continue;

        float const d = bot->GetDistance(sn.x, sn.y, sn.z) + 2.5f * float(age) / 1000.0f;
        uint32 const form = bot->GetShapeshiftForm();
        for (char const* name : { "piercing howl", "thunder clap", "demoralizing shout" })
        {
            SpellInfo const* info = ReadyWarriorSpell(botAI, name);
            if (!info || (info->Stances && !(form && (info->Stances & (1u << (form - 1))))))
                continue;
            float const radius = info->GetEffect(EFFECT_0).CalcRadius(bot);
            if (radius > 0.0f && d <= radius)
            {
                pick = info->Id;
                break;
            }
        }
    }
    return pick;
}

void NoteAntiStealthTry(Player* bot)
{
    AntiStealthMemory& mem = AntiStealthOf(bot);
    ++mem.tries;
    mem.lastMs = getMSTime();
}

bool PvpPiercingHowlTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->IsLegacyPvp() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !ReadyWarriorSpell(botAI, "piercing howl"))
        return false;

    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");
    return ai::pvp::CountEnemyPlayersNear(bot, enemies, PIERCING_HOWL_RADIUS, true) >= PIERCING_HOWL_MIN_PLAYERS;
}

bool PvpSpellReflectionTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->IsLegacyPvp() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        botAI->HasAura("spell reflection", bot))
        return false;

    // Spell Reflection needs a shield and Battle or Defensive Stance (a two-hander Arms warrior never gets here).
    Item* offhand = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    if (!offhand || offhand->GetTemplate()->InventoryType != INVTYPE_SHIELD)
        return false;

    if (!botAI->HasAura("battle stance", bot) && !botAI->HasAura("defensive stance", bot))
        return false;

    if (!ReadyWarriorSpell(botAI, "spell reflection"))
        return false;

    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");
    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = botAI->GetUnit(guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsHostileTo(bot) || !bot->IsWithinDistInMap(enemy, 30.0f))
            continue;

        // A cast (not a channel, which cannot be reflected once running) aimed at the bot itself (Chaos Bolt,
        // Polymorph, Fear, Frostbolt, Hex...), that the core would reflect (Spell::m_canReflect), about to land.
        Spell* spell = enemy->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!spell || spell->m_targets.GetUnitTarget() != bot || spell->GetCastTimeRemaining() <= 0 ||
            spell->GetCastTimeRemaining() > SPELL_REFLECTION_LANDING_MS)
            continue;

        SpellInfo const* info = spell->m_spellInfo;
        if (info->DmgClass == SPELL_DAMAGE_CLASS_MAGIC && !info->IsPositive() &&
            !info->HasAttribute(SPELL_ATTR0_IS_ABILITY) && !info->HasAttribute(SPELL_ATTR1_NO_REFLECTION) &&
            !info->HasAttribute(SPELL_ATTR0_NO_IMMUNITIES) && !info->IsPassive())
            return true;
    }

    return false;
}

// ---- Arms PvP round 4 (Warcraft Tavern guide + bench telemetry) -----------------------------------------------------

namespace
{
constexpr float EXECUTE_RANGE_PCT = 20.0f;
constexpr float RETALIATION_SOLO_HEALTH = 60.0f;
constexpr float SHATTERING_THROW_RANGE = 30.0f;

// Known, off spell and category cooldown, affordable; nullptr otherwise. Stance is not checked.
SpellInfo const* ReadyPvpSpell(PlayerbotAI* botAI, std::string const& name)
{
    Player* bot = botAI->GetBot();
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    if (!spellId || !bot->HasSpell(spellId) || ai::spell::HasSpellOrCategoryCooldown(bot, spellId))
        return nullptr;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    return ai::pvp::HasPowerForSpell(bot, info) ? info : nullptr;
}

bool ArmsPvpActive(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return ai::pvp::IsInPvpCombat(bot) && !botAI->IsLegacyPvp();
}

// Current target: a living player in melee reach.
Unit* MeleePlayerTarget(PlayerbotAI* botAI)
{
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsPlayer() || !target->IsAlive() || !target->IsInWorld() ||
        !botAI->GetBot()->IsWithinMeleeRange(target))
        return nullptr;

    return target;
}
}  // namespace

bool PvpRendTrigger::IsActive()
{
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    // Rend: Battle or Defensive Stance (Arms lives in Battle Stance in PvP).
    if (!botAI->HasAura("battle stance", bot) && !botAI->HasAura("defensive stance", bot))
        return false;

    Unit* target = MeleePlayerTarget(botAI);
    if (!target || target->GetHealthPct() < EXECUTE_RANGE_PCT || botAI->GetAura("rend", target, true))
        return false;

    SpellInfo const* info = ReadyPvpSpell(botAI, "rend");
    return info && !target->IsImmunedToSpell(info);
}

bool PvpOverpowerTrigger::IsActive()
{
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || !botAI->HasAura("battle stance", bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive() || !bot->IsWithinMeleeRange(target) || !ReadyPvpSpell(botAI, "overpower"))
        return false;

    // The core cast check: the dodge / Taste for Blood window (aura state), immunity, line of sight.
    return botAI->CanCastSpell("overpower", target);
}

bool PvpRetaliationWanted(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    // Retaliation: Battle Stance only; not while one is already up.
    if (!botAI->HasAura("battle stance", bot) || botAI->HasAura("retaliation", bot) ||
        !ReadyPvpSpell(botAI, "retaliation"))
        return false;

    uint8 meleePlayers = 0;
    for (Unit* attacker : bot->getAttackers())
    {
        Player* player = attacker ? attacker->ToPlayer() : nullptr;
        if (!player || !player->IsAlive() || player->GetVictim() != bot || !player->IsHostileTo(bot) ||
            ai::pvp::IsHardControlled(player) || !PlayerbotAI::IsMelee(player, true) ||
            !player->IsWithinMeleeRange(bot))
            continue;

        ++meleePlayers;
    }

    return meleePlayers >= 2 || (meleePlayers == 1 && bot->GetHealthPct() < RETALIATION_SOLO_HEALTH);
}

bool PvpBerserkerRageBreaksControl(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "berserker rage")->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info)
        return false;

    // Spell::CheckCasterAuras: a stunned / confused / feared caster may cast a spell whose immunity covers every
    // control on it (SPELL_ATTR1_IMMUNITY_PURGES_EFFECT); a fear alone is also fine with ALLOW_WHILE_FLEEING.
    uint64 mask = 0;
    if (info->HasAttribute(SPELL_ATTR1_IMMUNITY_PURGES_EFFECT))
    {
        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        {
            if (info->Effects[i].ApplyAuraName == SPELL_AURA_MECHANIC_IMMUNITY)
                mask |= 1ULL << uint32(info->Effects[i].MiscValue);
            else if (info->Effects[i].ApplyAuraName == SPELL_AURA_MECHANIC_IMMUNITY_MASK)
                mask |= uint64(uint32(info->Effects[i].MiscValue));
        }
    }

    bool const fleeingOk = info->HasAttribute(SPELL_ATTR5_ALLOW_WHILE_FLEEING);
    bool controlled = false;
    for (AuraType type : { SPELL_AURA_MOD_STUN, SPELL_AURA_MOD_CONFUSE, SPELL_AURA_MOD_FEAR })
    {
        for (AuraEffect const* effect : bot->GetAuraEffectsByType(type))
        {
            controlled = true;
            if (effect->GetSpellInfo()->GetAllEffectsMechanicMask() & mask)
                continue;

            if (type == SPELL_AURA_MOD_FEAR && fleeingOk)
                continue;

            return false;  // a control Berserker Rage does not break: the cast would fail
        }
    }

    return controlled;
}

bool PvpBerserkerRageTrigger::IsActive()
{
    if (!ArmsPvpActive(botAI) || botAI->HasAura("berserker rage", bot) || ai::pvp::SapMustBeSatOut(bot))
        return false;

    // No rage cost; known and off cooldown. ReadyPvpSpell checks no control state.
    return ReadyPvpSpell(botAI, "berserker rage") && PvpBerserkerRageBreaksControl(botAI);
}

Unit* FindPvpShatteringThrowTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !botAI->HasAura("battle stance", bot) || !ReadyPvpSpell(botAI, "shattering throw"))
        return nullptr;

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = botAI->GetUnit(guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsHostileTo(bot) ||
            !bot->IsWithinDistInMap(enemy, SHATTERING_THROW_RANGE) || !HasShatterableImmunity(enemy) ||
            !bot->IsWithinLOSInMap(enemy))
            continue;

        return enemy;
    }

    return nullptr;
}

// ---- Arms PvP round 5 (owner's Arms PvP rotation) ------------------------------------------------------------------

namespace
{
// Offensive burst buffs worth a Disarm (spell ids checked against spell_names.tsv). Only weapon-melee players are
// considered: Berserk (50334) is left out (a druid in Cat Form does not use its weapon's damage, so Disarm does
// nothing), as are Bestial Wrath / The Beast Within (hunter pet / ranged hunter) and Summon Gargoyle (a summon, no
// aura on the Death Knight).
constexpr uint32 SPELL_OFFENSIVE_BURSTS[] = {
    1719,   // Recklessness
    12292,  // Death Wish
    46924,  // Bladestorm
    31884,  // Avenging Wrath (Retribution)
    51713,  // Shadow Dance
    13750,  // Adrenaline Rush
    51690,  // Killing Spree
    49016,  // Hysteria (Unholy Frenzy)
    2825,   // Bloodlust (Enhancement)
    32182,  // Heroism (Enhancement)
};
constexpr uint32 SPELL_STONEFORM = 20594;
constexpr float INTERCEPT_GAP_MIN_RANGE = 10.0f;
constexpr float CHARGE_MIN_RANGE = 8.0f;
constexpr float CHARGE_MAX_RANGE = 25.0f;
constexpr float SHOUT_SELF_PEEL_HEALTH = 40.0f;
constexpr float BLOODRAGE_MIN_HEALTH = 30.0f;
constexpr uint32 BLOODRAGE_MAX_RAGE = 200;  // 20 rage, stored x10
constexpr float STONEFORM_HEALTH = 50.0f;
constexpr float HEALING_POTION_HEALTH = 30.0f;

bool HasOffensiveBurst(Unit* unit)
{
    for (uint32 spellId : SPELL_OFFENSIVE_BURSTS)
        if (unit->HasAura(spellId))
            return true;

    return false;
}

// Rage left after swapping to `stance` (current rage when already there): the core (AuraEffect::HandleAuraModShapeshift)
// clamps rage to what Stance Mastery / Tactical Mastery keep (SpellIconID 139, spells and talents of the active spec).
// Defensive Tactics is ignored (it only adds), so this never overestimates.
int32 RageAfterStanceSwap(PlayerbotAI* botAI, std::string const& stance)
{
    Player* bot = botAI->GetBot();
    int32 const rage = int32(bot->GetPower(POWER_RAGE));
    if (botAI->HasAura(stance, bot))
        return rage;

    int32 kept = 0;
    auto addKept = [&](uint32 spellId)
    {
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        if (info && info->SpellFamilyName == SPELLFAMILY_WARRIOR && info->SpellIconID == 139)
            kept += bot->CalculateSpellDamage(bot, info, 0) * 10;
    };

    uint8 const spec = bot->GetActiveSpec();
    for (auto const& [spellId, spell] : bot->GetSpellMap())
        if (spell->State != PLAYERSPELL_REMOVED && spell->IsInSpec(spec))
            addKept(spellId);

    for (auto const& [spellId, talent] : bot->GetTalentMap())
        if (talent->State != PLAYERSPELL_REMOVED && talent->IsInSpec(spec))
            addKept(spellId);

    return std::min(rage, kept);
}

bool IsLivingEnemyPlayer(Player* bot, Unit* unit)
{
    return unit && unit->IsPlayer() && unit->IsAlive() && unit->IsInWorld() && unit->IsInMap(bot) &&
           unit->IsHostileTo(bot);
}

// Item spell `spellId` (item category `category`) still cooling down: own, spell-category or item-category cooldown.
bool ItemSpellOnCooldown(Player* bot, uint32 spellId, uint32 category)
{
    if (ai::spell::HasSpellOrCategoryCooldown(bot, spellId))
        return true;

    if (!category)
        return false;

    for (auto const& [cooldownSpellId, cooldown] : bot->GetSpellCooldownMap())
        if (cooldown.category == category && bot->GetSpellCooldownDelay(cooldownSpellId) > 0)
            return true;

    return false;
}
}  // namespace

Unit* FindPvpDisarmBurstTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return nullptr;

    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "disarm")->Get();
    if (!spellId || !bot->HasSpell(spellId) || ai::spell::HasSpellOrCategoryCooldown(bot, spellId))
        return nullptr;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!info)
        return nullptr;

    auto accept = [&](Unit* unit)
    {
        return IsLivingEnemyPlayer(bot, unit) && ai::warrior::IsWeaponMeleePlayer(unit) && HasOffensiveBurst(unit) &&
               !unit->HasAuraType(SPELL_AURA_MOD_DISARM) && !ai::pvp::IsHardControlled(unit) &&
               ai::pvp::DrAllows(unit, DIMINISHING_DISARM) && bot->IsWithinMeleeRange(unit) &&
               !unit->IsImmunedToSpell(info) && bot->IsWithinLOSInMap(unit);
    };

    Unit* found = nullptr;
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (accept(target))
        found = target;
    else
    {
        GuidVector const enemies =
            botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
        for (ObjectGuid const& guid : enemies)
        {
            Unit* enemy = botAI->GetUnit(guid);
            if (accept(enemy))
            {
                found = enemy;
                break;
            }
        }
    }

    // The swap to Defensive Stance clamps rage; the Disarm must still be affordable afterwards.
    if (!found || RageAfterStanceSwap(botAI, "defensive stance") < info->CalcPowerCost(bot, info->GetSchoolMask()))
        return nullptr;

    return found;
}

bool PvpInterceptGapCloserTrigger::IsActive()
{
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || bot->HasUnitState(UNIT_STATE_ROOT))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!IsLivingEnemyPlayer(bot, target))
        return false;

    float const distance = bot->GetDistance(target);
    if (distance <= INTERCEPT_GAP_MIN_RANGE || distance > INTERCEPT_MAX_RANGE)
        return false;

    // Known, cooldown, immunity, rage now, 10-25 yd and line of sight.
    if (!ai::warrior::CanUseIgnoringStance(botAI, "intercept", target, INTERCEPT_GAP_MIN_RANGE, INTERCEPT_MAX_RANGE))
        return false;

    // Charge first whenever it can go (no stance swap, generates rage): Battle Stance, in its range, and the core cast
    // check passing (cooldown; in combat it needs Juggernaut). CanCastSpell lets an out-of-range cast through, hence
    // the explicit range.
    if (botAI->HasAura("battle stance", bot) && distance >= CHARGE_MIN_RANGE && distance <= CHARGE_MAX_RANGE &&
        botAI->CanCastSpell("charge", target))
        return false;

    // Arena leash: do not jump onto a target our healer cannot reach.
    if (bot->InArena())
        if (Player* healer = ai::warrior::FindGroupHealer(bot))
            if (healer->GetDistance(target) > ai::warrior::PVP_HEALER_LEASH)
                return false;

    uint32 const spellId = AI_VALUE2(uint32, "spell id", "intercept");
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && !ai::spell::HasSpellOrCategoryCooldown(bot, spellId) &&
           RageAfterStanceSwap(botAI, "berserker stance") >= info->CalcPowerCost(bot, info->GetSchoolMask());
}

Unit* FindPvpIntimidatingShoutSelfTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        bot->GetHealthPct() >= SHOUT_SELF_PEEL_HEALTH)
        return nullptr;

    SpellInfo const* shout = ReadyPvpSpell(botAI, "intimidating shout");
    if (!shout)
        return nullptr;

    auto accept = [&](Unit* unit)
    {
        return IsLivingEnemyPlayer(bot, unit) && bot->IsWithinDistInMap(unit, INTIMIDATING_SHOUT_RANGE) &&
               !ai::pvp::IsHardControlled(unit) && ai::pvp::DrAllows(unit, DIMINISHING_FEAR) &&
               !unit->IsImmunedToSpell(shout) && bot->IsWithinLOSInMap(unit);
    };

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (accept(target))
        return target;

    Unit* attacker = ai::pvp::FindEnemyPlayerMeleeing(bot, bot, INTIMIDATING_SHOUT_RANGE);
    return accept(attacker) ? attacker : nullptr;
}

bool PvpBloodrageTrigger::IsActive()
{
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || !bot->IsInCombat() ||
        bot->GetHealthPct() < BLOODRAGE_MIN_HEALTH || bot->GetPower(POWER_RAGE) >= BLOODRAGE_MAX_RAGE ||
        botAI->HasAura("bloodrage", bot))
        return false;

    // Costs health, not rage (so no power check).
    uint32 const spellId = AI_VALUE2(uint32, "spell id", "bloodrage");
    return spellId && bot->HasSpell(spellId) && !ai::spell::HasSpellOrCategoryCooldown(bot, spellId);
}

bool PvpStoneformTrigger::IsActive()
{
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || !bot->IsInCombat() ||
        bot->GetHealthPct() >= STONEFORM_HEALTH)
        return false;

    return bot->HasSpell(SPELL_STONEFORM) && !bot->HasAura(SPELL_STONEFORM) &&
           !ai::spell::HasSpellOrCategoryCooldown(bot, SPELL_STONEFORM);
}

Item* FindPvpHealingPotion(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->GetLastPotionId())
        return nullptr;  // a potion already drunk this combat: all potions locked until the combat ends
    std::vector<Item*> const items =
        botAI->GetAiObjectContext()->GetValue<std::vector<Item*>>("inventory items", "healing potion")->Get();
    for (Item* item : items)
    {
        ItemTemplate const* proto = item ? item->GetTemplate() : nullptr;
        if (!proto || bot->CanUseItem(item) != EQUIP_ERR_OK)
            continue;

        // the server refuses consumables without the arena flag in arenas (all potions): the trigger fired every tick
        if (bot->InArena() && (proto->HasFlag(ITEM_FLAG_NOT_USEABLE_IN_ARENA) ||
                               (proto->Class == ITEM_CLASS_CONSUMABLE &&
                                !proto->HasFlag(ITEM_FLAG_IGNORE_DEFAULT_ARENA_RESTRICTIONS))))
            continue;

        bool usable = false;
        for (_Spell const& itemSpell : proto->Spells)
        {
            if (itemSpell.SpellId <= 0 || itemSpell.SpellTrigger != ITEM_SPELLTRIGGER_ON_USE)
                continue;

            SpellInfo const* info = sSpellMgr->GetSpellInfo(uint32(itemSpell.SpellId));
            if (!info || ItemSpellOnCooldown(bot, uint32(itemSpell.SpellId), itemSpell.SpellCategory) ||
                (bot->InArena() && info->HasAttribute(SPELL_ATTR4_NOT_IN_ARENA_OR_RATED_BATTLEGROUND)))
            {
                usable = false;
                break;
            }

            usable = true;
        }

        if (usable)
            return item;
    }

    return nullptr;
}

bool PvpHealingPotionTrigger::IsActive()
{
    if (!ArmsPvpActive(botAI) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || !bot->IsInCombat() ||
        bot->GetHealthPct() >= HEALING_POTION_HEALTH || bot->IsNonMeleeSpellCast(false))
        return false;

    return FindPvpHealingPotion(botAI) != nullptr;
}

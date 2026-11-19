/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PveInterrupt.h"

#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "Config.h"
#include "Log.h"
#include "Creature.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "StringConvert.h"
#include "Timer.h"
#include "Tokenize.h"

namespace ai::pve
{
namespace
{
// Must-interrupt casts of the level-80 content (Obsidian Sanctum, Naxxramas 10/25, Eye of Eternity, Vault of Archavon and
// the level-80 heroics): heals, mass shadow / arcane volleys, chain lightning, a sleep on a bot, and the flame orb that
// wipes the Sanctum trash pulls. Normal / heroic (10 / 25) ids sit side by side.
// Playerbots.PveInterruptSpells replaces this list ("" = none).
constexpr char DEFAULT_SPELLS[] =
    // Obsidian Sanctum: Onyx Blaze Mistress, Conjure Flame Orb
    "57753,"
    // Naxxramas: Mad Scientist Great Heal and Mana Burn, Living Monstrosity Chain Lightning, Naxxramas Acolyte / Shade of
    // Naxxramas / Vigilant Shade Shadow Bolt Volley, Naxxramas Cultist Shadow Burst
    "28306,54337,28301,54338,28293,54334,56064,56065,28407,55323,55850,55851,53850,53851,"
    // Eye of Eternity: Nexus Lord Arcane Shock, Scion of Eternity Arcane Barrage
    "57058,60073,56397,63934,"
    // Utgarde Pinnacle: Dragonflayer Seer Healing Wave, Ymirjar Dusk Shaman Dark Mending, Ymirjar Necromancer Shadow Bolt
    // Volley
    "48700,49204,59252,49205,59255,"
    // The Oculus: Azure Spellbinder Arcane Volley
    "50702,59212,"
    // Culling of Stratholme: High Elf Mage-Priest Heal
    "15586,"
    // Halls of Stone: Dark Rune Controller Domination, Lightning Construct Chain Lightning
    "51503,52383,61528,"
    // Halls of Lightning: Stormforged Mender Renew Steel, Stormforged Sentinel Sleep, Unbound Firestorm Lava Burst,
    // Stormfury Revenant Thunderbolt
    "52774,59160,53045,59165,53788,59182,52905,59167,"
    // Forge of Souls: Soulguard Adept Shadow Mend and Drain Life, Soulguard Bonecaster Bone Volley
    "69564,69066,69080";

// Onyx Blaze Mistress, 10 and 25 player.
constexpr char DEFAULT_PRIORITY[] = "30681,30998";

constexpr uint32 CLAIM_WINDOW_MS = 1200;  // one bot per cast; a failed attempt frees the cast after this
constexpr float MAX_RANGE = 30.0f;        // the interrupt range of "<spell> on enemy healer"

std::unordered_set<uint32> ParseIds(std::string const& list)
{
    std::unordered_set<uint32> ids;
    for (std::string_view token : Acore::Tokenize(list, ',', false))
        if (uint32 const id = Acore::StringTo<uint32>(token).value_or(0))
            ids.insert(id);
    return ids;
}

struct Settings
{
    bool enabled = true;
    std::unordered_set<uint32> spells;
    std::unordered_set<uint32> priority;
};

// Read once (no DB, no per-tick parsing); a changed config needs a restart.
Settings const& Conf()
{
    static Settings const settings = []
    {
        Settings s;
        s.enabled = sConfigMgr->GetOption<bool>("Playerbots.PveInterrupt.Enable", true, false);
        s.spells = ParseIds(sConfigMgr->GetOption<std::string>("Playerbots.PveInterruptSpells", DEFAULT_SPELLS, false));
        s.priority =
            ParseIds(sConfigMgr->GetOption<std::string>("Playerbots.PvePriorityTargets", DEFAULT_PRIORITY, false));
        return s;
    }();
    return settings;
}

bool PveBot(Player* bot)
{
    return bot && bot->IsAlive() && !bot->InArena() && !bot->InBattleground() && !ai::pvp::IsInPvpCombat(bot);
}

// One claim per caster guid: which bot answers the current cast, and since when (server ms).
struct Claim
{
    ObjectGuid bot;
    uint32 sinceMs;
};

std::mutex claimLock;  // bots of different maps run on different threads; taken only while a listed cast is up
std::unordered_map<ObjectGuid, Claim> claims;

bool TryClaim(Player* bot, Unit* caster)
{
    uint32 const now = getMSTime();
    std::lock_guard<std::mutex> guard(claimLock);

    if (claims.size() > 64)
        for (auto it = claims.begin(); it != claims.end();)
            it = getMSTimeDiff(it->second.sinceMs, now) > CLAIM_WINDOW_MS ? claims.erase(it) : std::next(it);

    auto it = claims.find(caster->GetGUID());
    if (it != claims.end() && it->second.bot != bot->GetGUID() && getMSTimeDiff(it->second.sinceMs, now) <= CLAIM_WINDOW_MS)
    {
        // The holder may have died or left since; then the cast is free again.
        Player* holder = ObjectAccessor::FindPlayer(it->second.bot);
        if (holder && holder->IsAlive() && holder->IsInWorld() && holder->GetMap() == caster->GetMap())
            return false;
    }

    // Re-claiming for the same bot keeps the original start, so a bot that keeps failing hands the cast on after the window.
    if (it == claims.end() || it->second.bot != bot->GetGUID() || getMSTimeDiff(it->second.sinceMs, now) > CLAIM_WINDOW_MS)
    {
        claims[caster->GetGUID()] = {bot->GetGUID(), now};
        Spell* cast = caster->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!cast)
            cast = caster->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        LOG_INFO("playerbots", "[PveInterrupt] {} claims {} casting {} ({} ms left, own target {}, interrupt flags {:#x})",
                 bot->GetName(), caster->GetName(), cast ? cast->GetSpellInfo()->Id : 0,
                 cast ? cast->GetCastTimeRemaining() : 0, bot->GetTarget() == caster->GetGUID(),
                 cast ? cast->GetSpellInfo()->InterruptFlags : 0);
    }
    return true;
}
}  // namespace

bool Enabled() { return Conf().enabled; }

bool IsDangerousCaster(Unit* caster)
{
    Settings const& conf = Conf();
    if (!conf.enabled || conf.spells.empty() || !caster || !caster->IsAlive() || !caster->IsCreature() ||
        caster->IsControlledByPlayer() || !caster->HasUnitState(UNIT_STATE_CASTING))
        return false;

    for (CurrentSpellTypes type : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
        if (Spell* spell = caster->GetCurrentSpell(type))
            if (spell->GetSpellInfo() && conf.spells.count(spell->GetSpellInfo()->Id))
                return true;

    return false;
}

namespace
{
// The bot can answer `unit`'s cast with `spell` right now: the interrupt is known, off cooldown, accepted for this cast,
// the caster is in line of sight and inside the spell's own range (a melee interrupt - Kick, Pummel, Mind Freeze - needs
// melee range). A bot that cannot must not hold the claim, or the bots that can would be told to stand down.
bool CanAnswer(PlayerbotAI* botAI, Unit* unit, std::string const& spell)
{
    Player* bot = botAI->GetBot();
    if (bot->GetDistance(unit) > MAX_RANGE || !botAI->IsInterruptableSpellCasting(unit, spell))
        return false;

    if (!bot->IsWithinLOSInMap(unit) || !botAI->CanCastSpell(spell, unit))
        return false;

    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    float const reach = info ? info->GetMaxRange(false, bot) : 0.0f;
    return reach <= 0.0f || (reach <= 6.0f ? bot->IsWithinMeleeRange(unit) : bot->GetDistance(unit) <= reach);
}
}  // namespace

Unit* FindInterruptTarget(PlayerbotAI* botAI, std::string const& spell)
{
    Settings const& conf = Conf();
    Player* bot = botAI->GetBot();
    if (!conf.enabled || conf.spells.empty() || !PveBot(bot))
        return nullptr;

    GuidVector const attackers = botAI->GetAiObjectContext()->GetValue<GuidVector>("attackers")->Get();
    for (ObjectGuid const guid : attackers)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (unit && IsDangerousCaster(unit) && CanAnswer(botAI, unit, spell) && TryClaim(bot, unit))
            return unit;
    }

    return nullptr;
}

bool ClaimCurrentTarget(PlayerbotAI* botAI, Unit* caster, std::string const& spell)
{
    Player* bot = botAI->GetBot();
    if (!PveBot(bot) || !IsDangerousCaster(caster))
        return true;

    return CanAnswer(botAI, caster, spell) && TryClaim(bot, caster);
}

bool IsPriorityTarget(Player* bot, Unit* unit)
{
    Settings const& conf = Conf();
    if (!conf.enabled || conf.priority.empty() || !unit || !unit->IsCreature() || !unit->IsAlive() || !PveBot(bot))
        return false;

    return conf.priority.count(unit->ToCreature()->GetEntry()) > 0;
}
}  // namespace ai::pve

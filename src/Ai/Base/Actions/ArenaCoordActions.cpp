/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ArenaCoordActions.h"

#include <algorithm>
#include <limits>

#include "ArenaCoordValues.h"
#include "Battleground.h"
#include "Event.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "Opcodes.h"
#include "Player.h"
#include "Playerbots.h"
#include "PvpTrinketHold.h"
#include "PvpUtils.h"
#include "SharedDefines.h"
#include "SpellAuraDefines.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "Timer.h"
#include "WorldPacket.h"

namespace
{
// "PvP Trinket" — the on-use spell shared by every season's Medallion of the Alliance/Horde
// in this DB (verified: all 28 medallion item_template rows carry spellid_1 = 42292).
constexpr uint32 PVP_TRINKET_SPELL = 42292;

// The equipped medallion, or nullptr if none is worn or the effect is on cooldown.
Item* FindPvpTrinket(Player* bot)
{
    for (uint8 slot : {EQUIPMENT_SLOT_TRINKET1, EQUIPMENT_SLOT_TRINKET2})
    {
        Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        if (!item)
            continue;

        for (uint8 i = 0; i < MAX_ITEM_PROTO_SPELLS; ++i)
        {
            _Spell const& itemSpell = item->GetTemplate()->Spells[i];
            if (itemSpell.SpellId == int32(PVP_TRINKET_SPELL) && itemSpell.SpellTrigger == ITEM_SPELLTRIGGER_ON_USE)
                return bot->HasSpellCooldown(PVP_TRINKET_SPELL) ? nullptr : item;
        }
    }

    return nullptr;
}

// Loss-of-control effects the medallion (42292) removes and that are worth breaking.
// Polymorph is matched via MECHANIC_POLYMORPH, NOT a bare HasAuraType(SPELL_AURA_TRANSFORM):
// TRANSFORM also matches non-CC self-forms (Warlock Metamorphosis, novelty transforms), which
// would burn the 2-min medallion for nothing. UNIT_STATE_LOST_CONTROL was considered and
// rejected as the umbrella — it is CONTROLLED|JUMPING|CHARGING (UnitDefines.h:219, CONTROLLED
// = confused|stunned|fleeing), so it false-positives on jumps/charges and misses charm.
bool IsCCd(Player* p)
{
    return p->HasAuraType(SPELL_AURA_MOD_FEAR) || p->HasAuraType(SPELL_AURA_MOD_STUN) ||
           p->HasAuraType(SPELL_AURA_MOD_CONFUSE) || p->HasAuraType(SPELL_AURA_MOD_CHARM) ||
           p->HasAuraWithMechanic(1ULL << MECHANIC_POLYMORPH);
}

constexpr int32 TRINKET_MIN_CC_LEFT_MS = 2000;  // shorter control runs out before the trinket would matter
constexpr float TRINKET_PARTNER_LOW_PCT = 40.0f;
constexpr uint8 TRINKET_BURST_ENEMIES = 2;      // enemy players aiming at the controlled bot: a kill attempt

// Longest remaining loss of control a player (or a player's pet / totem) holds the bot in, in ms; 0 when none.
int32 PlayerControlRemainingMs(Player* bot)
{
    int32 longest = 0;
    for (AuraType type : {SPELL_AURA_MOD_FEAR, SPELL_AURA_MOD_STUN, SPELL_AURA_MOD_CONFUSE, SPELL_AURA_MOD_CHARM})
    {
        for (AuraEffect const* eff : bot->GetAuraEffectsByType(type))
        {
            Unit* caster = eff ? eff->GetCaster() : nullptr;
            if (!caster || caster == bot || !caster->GetCharmerOrOwnerPlayerOrPlayerItself())
                continue;

            int32 const remaining = eff->GetBase()->GetDuration() < 0 ? std::numeric_limits<int32>::max()
                                                                        : eff->GetBase()->GetDuration();
            longest = std::max(longest, remaining);
        }
    }

    return longest;
}

// PvP trinket worth it now (not for legacy bots): a player control with more than 2 s left while the bot is being
// bursted (two+ enemy players on it, or under 50%) or a group member in range is low (under 40%).
bool TrinketBurstOrPartnerLow(PlayerbotAI* botAI, Player* bot)
{
    if (botAI->IsLegacyPvp() || PlayerControlRemainingMs(bot) <= TRINKET_MIN_CC_LEFT_MS)
        return false;

    if (bot->GetHealthPct() < 50.0f)
        return true;

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    if (ai::pvp::CountEnemiesTargeting(bot, bot, enemies) >= TRINKET_BURST_ENEMIES)
        return true;

    // v51: a trap / polymorph / fear is broken for a member under 55% (it keeps the bot out of the fight while nobody
    // hits it); any other control for a member under 40%.
    float const partnerLow =
        ai::pvp::InPreferredTrinketControl(bot) ? ai::pvp::TRINKET_PREFERRED_MEMBER_PCT : TRINKET_PARTNER_LOW_PCT;
    for (Player* member : ai::pvp::GroupMembersInRange(bot, ai::pvp::CURE_HOLD_RANGE, false))
        if (member->GetHealthPct() < partnerLow)
            return true;

    return false;
}
}  // namespace

bool ArenaPvpTrinketAction::isUseful()
{
    // Cheap-first: arena gate, then aura-type lookups, then the equipment scan.
    return bot->InArena() && IsCCd(bot) && FindPvpTrinket(bot) != nullptr;
}

bool ArenaPvpTrinketAction::Execute(Event /*event*/)
{
    Battleground* bg = bot->GetBattleground();
    if (!bg || !bg->isArena())
        return false;

    // v51 (PvP, not legacy): no medallion on Repentance, nor on a Cheap Shot with a full Kidney Shot ready behind it.
    if (ai::pvp::ShouldHoldPvpTrinket(botAI, bot))
        return false;

    // "Matters" check: don't burn the 2-min cooldown on throwaway CC. Break when the bot is
    // in danger (< 50% HP) or the team's healer is locked down alongside it (classic
    // cross-CC kill window).
    // v46: also a control with more than 2 s left while the bot is bursted (two+ enemy players on it) or a partner is
    // below 40% (telemetry: 13 long CC episodes, the trinket ready in 5, used in none).
    bool matters = bot->GetHealthPct() < 50.0f || TrinketBurstOrPartnerLow(botAI, bot);
    // v47 (not legacy): a Balance druid controlled while its Starfall runs trinkets to keep casting into it.
    if (!matters && !botAI->IsLegacyPvp() && botAI->HasAura("starfall", bot))
        matters = true;
    if (!matters)
    {
        for (auto const& itr : bg->GetPlayers())
        {
            Player* mate = itr.second;
            if (!mate || mate == bot || !mate->IsAlive() || mate->GetBgTeamId() != bot->GetBgTeamId())
                continue;

            if (ArenaKillTargetValue::IsHealerSpec(mate) && IsCCd(mate))
            {
                matters = true;
                break;
            }
        }
    }
    if (!matters)
        return false;

    // Sharpness reaction delay: this action is evaluated at ~1s cadence while the bot sits in
    // CC, so holding with probability (reactMs - 1000)/reactMs per evaluation makes the
    // EXPECTED wait ≈ reactMs — a probabilistic hold, not a scheduled timer. Full-sharp bots
    // (band 4, 300ms <= 1s) break instantly. This is the ReactMs mechanism Task 10 reserved;
    // it does NOT stack with the tunnel-chance decay. Latched at first use (ParseBands) —
    // restart the worldserver to apply conf edits.
    uint8 sharp = ArenaKillTargetValue::SharpnessFor(bot, bg->GetArenaType());
    static std::vector<uint32> const reactBands =
        ArenaKillTargetValue::ParseBands("ArenaCoord.ReactMs", {3000, 1800, 900, 300});
    uint32 reactMs = reactBands[std::min<size_t>(sharp >= 1 ? sharp - 1 : 0, reactBands.size() - 1)];
    if (reactMs > 1000 && urand(0, reactMs) > 1000)
        return false;

    Item* item = FindPvpTrinket(bot);
    if (!item)
        return false;

    // Use the item exactly the way a real client click does (mirrors UseTrinketAction's cast
    // path): a CMSG_USE_ITEM through HandleUseItemOpcode. The core's CheckCast honors the
    // medallion's usable-while-stunned/feared/confused spell attributes, so this is the one
    // path that provably works from inside CC — a plain CastSpell-style gate would refuse.
    uint8 bagIndex = item->GetBagSlot();
    uint8 slot = item->GetSlot();
    uint8 castCount = 1;
    ObjectGuid itemGuid = item->GetGUID();
    uint32 glyphIndex = 0;
    uint8 castFlags = 0;
    uint32 targetFlag = TARGET_FLAG_NONE;

    WorldPacket packet(CMSG_USE_ITEM);
    packet << bagIndex << slot << castCount << PVP_TRINKET_SPELL << itemGuid << glyphIndex << castFlags;
    packet << targetFlag << bot->GetPackGUID();

    bot->GetSession()->HandleUseItemOpcode(packet);

    LOG_DEBUG("playerbots", "[ArenaCoord] {} trinkets out of CC (sharp={})", bot->GetName(), sharp);
    return true;
}

namespace
{
// Battleground flag auras: Warsong Flag (23333, Horde flag held by Alliance), Silverwing Flag (23335), Netherstorm
// Flag (34976, Eye of the Storm).
bool CarriesFlag(Player* p) { return p->HasAura(23333) || p->HasAura(23335) || p->HasAura(34976); }

// Every Man for Himself shares its 2-min cooldown with the medallion. The core only mirrors category cooldowns onto
// spells the player knows, so the item spell (42292) never shows it: check EMFH itself.
constexpr uint32 SPELL_EVERY_MAN_FOR_HIMSELF = 59752;
}  // namespace

bool PvpTrinketAction::isUseful()
{
    // Arenas keep ArenaPvpTrinketAction's team-aware logic.
    return !bot->InArena() && IsCCd(bot) && FindPvpTrinket(bot) != nullptr;
}

bool PvpTrinketAction::Execute(Event /*event*/)
{
    if (bot->InArena())
        return false;

    if (bot->HasSpell(SPELL_EVERY_MAN_FOR_HIMSELF) && bot->HasSpellCooldown(SPELL_EVERY_MAN_FOR_HIMSELF))
        return false;

    // v51 (PvP, not legacy): no medallion on Repentance, nor on a Cheap Shot with a full Kidney Shot ready behind it.
    if (ai::pvp::ShouldHoldPvpTrinket(botAI, bot))
        return false;

    // A refused use (shared cooldown, CC the medallion cannot break) leaves nothing on the bot to see, so do not resend
    // the packet every tick.
    uint32 const now = getMSTime();
    if (lastAttemptMs && getMSTimeDiff(lastAttemptMs, now) < 2 * uint32(IN_MILLISECONDS))
        return false;

    // Only control applied by a player (or a player's pet, guardian or totem). Longest remaining duration decides.
    bool fromPlayer = false;
    int32 longestRemainingMs = 0;
    int32 heldMs = 0;
    for (AuraType type : {SPELL_AURA_MOD_FEAR, SPELL_AURA_MOD_STUN, SPELL_AURA_MOD_CONFUSE, SPELL_AURA_MOD_CHARM})
    {
        for (AuraEffect const* eff : bot->GetAuraEffectsByType(type))
        {
            Unit* caster = eff ? eff->GetCaster() : nullptr;
            if (!caster || caster == bot || !caster->GetCharmerOrOwnerPlayerOrPlayerItself())
                continue;

            fromPlayer = true;
            Aura const* aura = eff->GetBase();
            int32 const remaining = aura->GetDuration() < 0 ? std::numeric_limits<int32>::max() : aura->GetDuration();
            if (remaining >= longestRemainingMs)
            {
                longestRemainingMs = remaining;
                heldMs = aura->GetMaxDuration() > 0 ? aura->GetMaxDuration() - aura->GetDuration() : 0;
            }
        }
    }
    if (!fromPlayer)
        return false;

    bool const matters = bot->GetHealthPct() < 50.0f || CarriesFlag(bot) || longestRemainingMs >= 5 * IN_MILLISECONDS ||
                         TrinketBurstOrPartnerLow(botAI, bot);
    if (!matters)
        return false;

    // Human-like reaction: let the CC sit ~0.5 s before breaking it (unless the bot is about to die).
    if (heldMs < 500 && bot->GetHealthPct() >= 30.0f)
        return false;

    Item* item = FindPvpTrinket(bot);
    if (!item)
        return false;

    lastAttemptMs = now;

    // Same client-equivalent CMSG_USE_ITEM path as ArenaPvpTrinketAction: the core's CheckCast honours the
    // medallion's usable-while-controlled attributes.
    uint8 bagIndex = item->GetBagSlot();
    uint8 slot = item->GetSlot();
    uint8 castCount = 1;
    ObjectGuid itemGuid = item->GetGUID();
    uint32 glyphIndex = 0;
    uint8 castFlags = 0;
    uint32 targetFlag = TARGET_FLAG_NONE;

    WorldPacket packet(CMSG_USE_ITEM);
    packet << bagIndex << slot << castCount << PVP_TRINKET_SPELL << itemGuid << glyphIndex << castFlags;
    packet << targetFlag << bot->GetPackGUID();

    bot->GetSession()->HandleUseItemOpcode(packet);

    LOG_DEBUG("playerbots", "[PvP] {} trinkets out of player CC ({} ms left)", bot->GetName(), longestRemainingMs);
    return true;
}

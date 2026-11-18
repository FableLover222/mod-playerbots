/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PVPTRINKETHOLD_H
#define PLAYERBOTS_PVPTRINKETHOLD_H

#include "Item.h"
#include "ItemTemplate.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PvpUtils.h"
#include <algorithm>
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellMgr.h"

// v51 (hunter PvP video notes, PvP only, never for legacy bots): when the PvP medallion / Every Man for Himself is held
// although the bot is controlled, and which controls it prefers to break. Shared by every class: the rules are generic
// (trinketing a Cheap Shot hands the rogue a full Kidney Shot; Repentance breaks on the first damage tick anyway).
namespace ai::pvp
{
constexpr uint32 SPELL_PVP_MEDALLION = 42292;
constexpr uint32 SPELL_EMFH = 59752;
constexpr uint32 SPELL_CHEAP_SHOT = 1833;
constexpr uint32 SPELL_KIDNEY_SHOT_R1 = 408;
constexpr uint32 SPELL_REPENTANCE = 20066;
constexpr float TRINKET_HOLD_OVERRIDE_HEALTH = 30.0f;  // below this nothing is held
constexpr float TRINKET_PREFERRED_MEMBER_PCT = 55.0f;  // a member this low: break a trap / polymorph / fear
constexpr int32 TRINKET_SHORT_CONTROL_MS = 3000;     // a control with this little left is sat out (Pounce, short Maim)

// The highest rank of the spell chain starting at `firstRank` that `player` knows, 0 when none.
inline uint32 HighestKnownRank(Player* player, uint32 firstRank)
{
    uint32 known = 0;
    for (uint32 id = firstRank; id; id = sSpellMgr->GetNextSpellInChain(id))
        if (player->HasSpell(id))
            known = id;

    return known;
}

// `player` knows a rank of the chain starting at `firstRank` and it is off cooldown (perfect information).
inline bool PlayerSpellReady(Player* player, uint32 firstRank)
{
    if (!player)
        return false;

    uint32 const id = HighestKnownRank(player, firstRank);
    return id && !player->HasSpellCooldown(id);
}

// `player` can break a control right now: an equipped PvP medallion off cooldown, or Every Man for Himself ready
// (they share the cooldown).
inline bool PvpTrinketReady(Player* player)
{
    if (!player)
        return false;

    bool const emfhKnown = player->HasSpell(SPELL_EMFH);
    if (emfhKnown)
        return !player->HasSpellCooldown(SPELL_EMFH);

    for (uint8 slot : {EQUIPMENT_SLOT_TRINKET1, EQUIPMENT_SLOT_TRINKET2})
    {
        Item* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        if (!item)
            continue;

        for (uint8 i = 0; i < MAX_ITEM_PROTO_SPELLS; ++i)
        {
            _Spell const& spell = item->GetTemplate()->Spells[i];
            if (spell.SpellId == int32(SPELL_PVP_MEDALLION) && spell.SpellTrigger == ITEM_SPELLTRIGGER_ON_USE)
                return !player->HasSpellCooldown(SPELL_PVP_MEDALLION);
        }
    }

    return false;
}

// Visits every loss-of-control aura effect a player (or a player's pet / totem) holds `bot` in.
template <typename Visit>
inline void ForEachPlayerControl(Player* bot, Visit visit)
{
    for (AuraType type : {SPELL_AURA_MOD_FEAR, SPELL_AURA_MOD_STUN, SPELL_AURA_MOD_CONFUSE, SPELL_AURA_MOD_CHARM})
    {
        for (AuraEffect const* effect : bot->GetAuraEffectsByType(type))
        {
            Unit* caster = effect ? effect->GetCaster() : nullptr;
            if (!caster || caster == bot || !caster->GetCharmerOrOwnerPlayerOrPlayerItself())
                continue;

            visit(effect, caster);
        }
    }
}

// The medallion / Every Man for Himself should NOT be used on the controls `bot` is in now:
//  - Repentance (6 s, breaks on damage): never, unless the bot is a healer and a member is dying;
//  - Cheap Shot while the rogue holds a ready Kidney Shot that would land at full duration (no controlled-stun DR on
//    the bot): the trinket goes on the Kidney Shot instead.
// Nothing is held below 30% health, outside PvP or for legacy bots.
inline bool ShouldHoldPvpTrinket(PlayerbotAI* botAI, Player* bot)
{
    // Hotfix 2026-11-18 (owner): never against a Sap, any class, any state (legacy bots included)
    if (SapMustBeSatOut(bot))
        return true;

    if (!botAI || !bot || botAI->IsLegacyPvp() || !IsInPvpCombat(bot) ||
        bot->GetHealthPct() < TRINKET_HOLD_OVERRIDE_HEALTH)
        return false;

    bool other = false;        // a control that is neither Repentance nor a held Cheap Shot
    bool held = false;
    bool anyControl = false;
    int32 longestMs = 0;       // longest stun / fear / incapacitate / charm left on the bot (-1: no timer)
    bool const healerNeeded = [&]()
    {
        if (!PlayerbotAI::IsHeal(bot))
            return false;

        for (Player* member : GroupMembersInRange(bot, CURE_HOLD_RANGE, false))
            if (member->GetHealthPct() < 40.0f)
                return true;

        return false;
    }();

    ForEachPlayerControl(bot, [&](AuraEffect const* effect, Unit* caster)
    {
        anyControl = true;
        if (Aura const* aura = effect->GetBase())
        {
            int32 const left = aura->GetDuration();
            if (left < 0 || longestMs < 0)
                longestMs = -1;
            else
                longestMs = std::max(longestMs, left);
        }

        uint32 const first = sSpellMgr->GetFirstSpellInChain(effect->GetId());
        if (first == SPELL_REPENTANCE && !healerNeeded)
        {
            held = true;
            return;
        }

        if (first == SPELL_CHEAP_SHOT)
        {
            Player* rogue = caster->ToPlayer();
            if (rogue && PlayerSpellReady(rogue, SPELL_KIDNEY_SHOT_R1) &&
                bot->GetDiminishing(DIMINISHING_CONTROLLED_STUN) == DIMINISHING_LEVEL_1)
            {
                held = true;
                return;
            }
        }

        other = true;
    });

    // 2026-11-12 (bench5, feral vs frost mage, 32 old-AI duels): the mage spent Every Man for Himself / the medallion on a
    // 3 s Pounce, a short Maim or a Feral Charge / Nature's Grasp root (the "loss of control" trigger includes roots).
    // Held now: a root or snare alone for a non-melee bot (Blink / Frost Nova / range answer it), and any control with at
    // most TRINKET_SHORT_CONTROL_MS left. The 30% health override above still trinkets anything when it is lethal.
    if (!anyControl)
        return !PlayerbotAI::IsMelee(bot);

    if (longestMs >= 0 && longestMs <= TRINKET_SHORT_CONTROL_MS)
        return true;

    return held && !other;
}

// `bot` is in a control worth breaking when a member is low: a trap / polymorph / sheep-type incapacitate or a fear.
inline bool InPreferredTrinketControl(Player* bot)
{
    bool preferred = false;
    ForEachPlayerControl(bot, [&](AuraEffect const* effect, Unit* /*caster*/)
    {
        SpellInfo const* info = effect->GetSpellInfo();
        if (!info)
            return;

        if (effect->GetAuraType() == SPELL_AURA_MOD_FEAR ||
            (info->GetAllEffectsMechanicMask() & ((1ULL << MECHANIC_POLYMORPH) | (1ULL << MECHANIC_FREEZE))) ||
            (effect->GetAuraType() == SPELL_AURA_MOD_STUN && info->SpellFamilyName == SPELLFAMILY_HUNTER))
            preferred = true;
    });

    return preferred;
}
}  // namespace ai::pvp

#endif

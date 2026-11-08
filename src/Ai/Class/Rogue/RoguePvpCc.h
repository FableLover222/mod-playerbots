/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ROGUEPVPCC_H
#define PLAYERBOTS_ROGUEPVPCC_H

#include <algorithm>

#include "MovementActions.h"
#include "PvpCcTarget.h"

// ---- Rogue PvP crowd control from the shared finder (PvpCcTarget.h); never for legacy bots ---------------------------
//  - Blind on the enemy healer during our burst window (kill target under 50% / stunned, or a burst cooldown up).
//  - Blind on the enemy melee killing a member below 40% (the bot itself excluded: Evasion / Vanish cover that).
//  - Sap from stealth before combat: the enemy healer (walks up to him, 25 yd), else a stealthed enemy already inside
//    Sap range (the cheap re-Sap).
namespace ai::pvp::rogue
{
constexpr float SAP_APPROACH_RANGE = 25.0f;
constexpr float BLIND_PEEL_HEALTH = 40.0f;

inline PvpCcOptions BlindHealerOptions()
{
    PvpCcOptions options;
    options.pick = CC_PICK_HEALER;
    options.gate = &IsOurBurstWindow;
    return options;
}

inline PvpCcOptions BlindPeelOptions()
{
    PvpCcOptions options;
    options.pick = CC_PICK_PEEL;
    options.peelSelf = false;
    options.peelAnyMember = true;
    options.peelBelowPct = BLIND_PEEL_HEALTH;
    return options;
}

inline bool SapGate(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return IsStealthed(bot) && !bot->IsInCombat() && (bot->InArena() || bot->InBattleground() || bot->IsPvP());
}

inline Unit* FindPvpSapTarget(PlayerbotAI* botAI)
{
    PvpCcOptions options;
    options.pick = CC_PICK_HEALER;
    options.preCombat = true;
    options.maxRange = SAP_APPROACH_RANGE;
    options.gate = &SapGate;
    if (Unit* healer = FindPvpCcTarget(botAI, "sap", options))
        return healer;

    // Re-Sap: a stealthed enemy already inside Sap range (no walking for it).
    if (botAI->IsLegacyPvp() || !SapGate(botAI))
        return nullptr;

    Player* bot = botAI->GetBot();
    uint32 const sapId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "sap")->Get();
    SpellInfo const* sap = sapId ? sSpellMgr->GetSpellInfo(sapId) : nullptr;
    if (!sap)
        return nullptr;

    float const range = sap->GetMaxRange(false, bot);
    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get())
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (enemy && enemy->IsAlive() && IsStealthed(enemy) && !enemy->IsInCombat() && enemy->IsHostileTo(bot) &&
            bot->GetDistance(enemy) <= range && bot->CanSeeOrDetect(enemy) && bot->IsWithinLOSInMap(enemy) &&
            !IsUnderAnyControl(enemy) && !enemy->IsImmunedToSpell(sap) && DrAllowsSpell(enemy, sap))
            return enemy;
    }

    return nullptr;
}
}  // namespace ai::pvp::rogue

class PvpSapTrigger : public Trigger
{
public:
    PvpSapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "pvp sap") {}

    bool IsActive() override { return ai::pvp::rogue::FindPvpSapTarget(botAI) != nullptr; }
};

// Walks (stealthed) into Sap range of the target, then saps it.
class PvpSapAction : public MovementAction
{
public:
    PvpSapAction(PlayerbotAI* botAI) : MovementAction(botAI, "sap on pvp target") {}

    bool isUseful() override { return ai::pvp::rogue::FindPvpSapTarget(botAI) != nullptr; }

    bool Execute(Event /*event*/) override
    {
        Unit* target = ai::pvp::rogue::FindPvpSapTarget(botAI);
        if (!target)
            return false;

        uint32 const sapId = AI_VALUE2(uint32, "spell id", "sap");
        SpellInfo const* sap = sapId ? sSpellMgr->GetSpellInfo(sapId) : nullptr;
        if (!sap)
            return false;

        float const range = sap->GetMaxRange(false, bot);
        if (bot->GetDistance(target) > range - 1.0f)
            return MoveNear(target, std::max(1.0f, range - 3.0f));

        return botAI->CastSpell("sap", target);
    }
};

#endif

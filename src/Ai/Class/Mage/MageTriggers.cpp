/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MageTriggers.h"
#include "Bag.h"
#include "DynamicObject.h"
#include "Group.h"
#include "MageActions.h"
#include "Player.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "ServerFacade.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "TargetValue.h"
#include "Value.h"
#include "PvpBurst.h"
#include "PvpUtils.h"
#include <algorithm>
#include <cstring>
#include <mutex>
#include <unordered_map>

// Firestarter walks a mage to melee for Blast Wave and gives up Frost Nova and Blink Back for it.
static bool CanFirestarterUseBlastWave(PlayerbotAI* botAI)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    return !CastKnockbackSpellAction::IsBlocked(botAI->GetBot(), SPELL_GLYPH_OF_BLAST_WAVE) &&
           AI_VALUE2(uint32, "spell id", "blast wave") && AI_VALUE2(bool, "spell cast useful", "blast wave");
}

bool BlastWaveOffCdTrigger::IsActive()
{
    return CanFirestarterUseBlastWave(botAI) && SpellNoCooldownTrigger::IsActive();
}

bool NoFirestarterStrategyTrigger::IsActive()
{
    return !botAI->HasStrategy("firestarter", BOT_STATE_COMBAT) || !CanFirestarterUseBlastWave(botAI);
}

bool NoManaGemTrigger::IsActive()
{
    static const std::vector<uint32> gemIds = {
        33312,  // Mana Sapphire
        22044,  // Mana Emerald
        8008,   // Mana Ruby
        8007,   // Mana Citrine
        5513,   // Mana Jade
        5514    // Mana Agate
    };

    for (uint32 gemId : gemIds)
    {
        if (bot->GetItemCount(gemId, false) > 0)  // false = only in bags
            return false;
    }
    return true;
}

bool ArcaneIntellectTrigger::IsActive()
{
    return BuffTrigger::IsActive() && !botAI->HasAura("arcane brilliance", GetTarget());
}

bool MageArmorTrigger::IsActive()
{
    Unit* target = GetTarget();
    // Below level 34 there is no Mage Armor: the action falls back to Ice Armor, then Frost Armor.
    bool knowsArmor = botAI->HasSpell("mage armor") || botAI->HasSpell("ice armor") || botAI->HasSpell("frost armor");
    return knowsArmor && !botAI->HasAura("mage armor", target) &&
           !botAI->HasAura("ice armor", target) && !botAI->HasAura("frost armor", target) &&
           !botAI->HasAura("molten armor", target);
}

bool MoltenArmorTrigger::IsActive()
{
    Unit* target = GetTarget();
    // Below level 62 there is no Molten Armor: the action falls back to Mage, Ice, then Frost Armor.
    bool knowsArmor = botAI->HasSpell("molten armor") || botAI->HasSpell("mage armor") ||
                      botAI->HasSpell("ice armor") || botAI->HasSpell("frost armor");
    return knowsArmor && !botAI->HasAura("molten armor", target) &&
           !botAI->HasAura("ice armor", target) && !botAI->HasAura("frost armor", target) &&
           !botAI->HasAura("mage armor", target);
}

bool FrostNovaOnTargetTrigger::IsActive()
{
    Unit* target = GetTarget();
    if (!target || !target->IsAlive() || !target->IsInWorld())
        return false;

    return botAI->HasAura(spell, target);
}

bool FrostbiteOnTargetTrigger::IsActive()
{
    Unit* target = GetTarget();
    if (!target || !target->IsAlive() || !target->IsInWorld())
        return false;

    return botAI->HasAura(spell, target);
}

bool NoFocusMagicTrigger::IsActive()
{
    constexpr uint32 SPELL_FOCUS_MAGIC = 54646;
    if (!bot->HasSpell(SPELL_FOCUS_MAGIC))
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive())
            continue;

        if (member->HasAura(SPELL_FOCUS_MAGIC, bot->GetGUID()))
            return false;
    }
    return true;
}

bool DeepFreezeCooldownTrigger::IsActive()
{
    constexpr uint32 SPELL_DEEP_FREEZE = 44572;
    return !bot->HasSpell(SPELL_DEEP_FREEZE) ||
           SpellCooldownTrigger::IsActive();
}

const std::unordered_set<uint32> FlamestrikeNearbyTrigger::FLAMESTRIKE_SPELL_IDS = {
    2120, 2121, 8422, 8423, 10215, 10216, 27086, 42925, 42926
};

bool FlamestrikeNearbyTrigger::IsActive()
{
    for (uint32 spellId : FLAMESTRIKE_SPELL_IDS)
    {
        Aura* aura = bot->GetAura(spellId, bot->GetGUID());
        if (!aura)
            continue;

        DynamicObject* dynObj = aura->GetDynobjOwner();
        if (!dynObj)
            continue;

        float dist = bot->GetDistance2d(dynObj->GetPositionX(), dynObj->GetPositionY());
        if (dist <= radius)
            return true;
    }
    return false;
}

bool ImprovedScorchTrigger::IsActive()
{
    Unit* target = GetTarget();
    if (!target || !target->IsAlive() || !target->IsInWorld())
        return false;

    static const uint32 ImprovedScorchExclusiveDebuffs[] = {// Shadow Mastery
                                                            17794, 17797, 17798, 17799, 17800,
                                                            // Winter's Chill
                                                            12579,
                                                            // Improved Scorch
                                                            22959};

    for (uint32 spellId : ImprovedScorchExclusiveDebuffs)
    {
        if (target->HasAura(spellId))
            return false;
    }

    return DebuffTrigger::IsActive();
}

const std::unordered_set<uint32> BlizzardChannelCheckTrigger::BLIZZARD_SPELL_IDS = {
    10,     // Blizzard Rank 1
    6141,   // Blizzard Rank 2
    8427,   // Blizzard Rank 3
    10185,  // Blizzard Rank 4
    10186,  // Blizzard Rank 5
    10187,  // Blizzard Rank 6
    27085,  // Blizzard Rank 7
    42938,  // Blizzard Rank 8
    42939   // Blizzard Rank 9
};

bool BlizzardChannelCheckTrigger::IsActive()
{
    if (Spell* spell = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        spell && BLIZZARD_SPELL_IDS.count(spell->m_spellInfo->Id))
    {
        return !HasEnoughAoeTargets(botAI, bot->GetPosition(), sPlayerbotAIConfig.SightDistance, minEnemies);
    }

    return false;
}

namespace
{
constexpr float MAGE_PVP_MELEE_RANGE = 8.0f;   // Frost Nova radius is 10 yd (12 with Arctic Reach)
constexpr float MAGE_KITE_RANGE = 12.0f;       // walk out until the melee is this far away
constexpr uint8 SPELLSTEAL_PVP_MIN_MANA = 40;  // Spellsteal costs 20% base mana (was 25: the mage stole itself dry)
constexpr uint32 SPELLSTEAL_PVP_INTERVAL_MS = 8000;
constexpr float SPELLSTEAL_KILL_WINDOW_HEALTH = 35.0f;

// Cheap, instantly recast heals / absorbs: stealing them costs the mage far more mana than the caster loses.
bool IsCheapRecastBuff(SpellInfo const* info)
{
    static char const* const CHEAP[] = {"Power Word: Shield", "Renew", "Prayer of Mending", "Rejuvenation", "Regrowth",
                                        "Lifebloom", "Riptide", "Earth Shield", "Sacred Shield", "Ice Barrier",
                                        "Mana Shield", "Fire Ward", "Frost Ward", "Shadow Ward"};
    char const* name = info ? info->SpellName[0] : nullptr;
    if (!name)
        return false;

    for (char const* cheap : CHEAP)
        if (!std::strcmp(name, cheap))
            return true;

    return false;
}

// A stealable high-value magic buff on `target`; cheap recasts only when `killWindow`.
Aura* FindStealWorthyBuff(Unit* target, bool killWindow)
{
    for (auto const& applied : target->GetAppliedAuras())
    {
        AuraApplication const* app = applied.second;
        Aura* aura = app && app->IsPositive() ? app->GetBase() : nullptr;
        SpellInfo const* info = aura ? aura->GetSpellInfo() : nullptr;
        if (!info || aura->IsPassive() || aura->IsRemoved() || info->Dispel != DISPEL_MAGIC ||
            info->HasAttribute(SPELL_ATTR4_CANNOT_BE_STOLEN))
            continue;

        int32 const duration = aura->GetDuration();
        if (duration >= 0 && duration < 3000)
            continue;

        if (ai::pvp::IsHighValueBuff(info) && (killWindow || !IsCheapRecastBuff(info)))
            return aura;
    }

    return nullptr;
}

std::mutex g_spellstealLock;
std::unordered_map<uint64, uint32> g_lastSpellstealMs;  // raw bot guid -> getMSTime() of the last PvP Spellsteal
}  // namespace

bool SpellstealPvpReady(Player* bot)
{
    std::lock_guard<std::mutex> lock(g_spellstealLock);
    auto it = g_lastSpellstealMs.find(bot->GetGUID().GetRawValue());
    return it == g_lastSpellstealMs.end() || getMSTimeDiff(it->second, getMSTime()) >= SPELLSTEAL_PVP_INTERVAL_MS;
}

void MarkSpellstealPvp(Player* bot)
{
    std::lock_guard<std::mutex> lock(g_spellstealLock);
    g_lastSpellstealMs[bot->GetGUID().GetRawValue()] = getMSTime();
}

bool SpellstealTrigger::IsActive()
{
    if (botAI->IsLegacyPvp())
        return TargetAuraDispelTrigger::IsActive();

    if (!ai::pvp::IsInPvpCombat(bot))
        return TargetAuraDispelTrigger::IsActive();

    Unit* target = GetTarget();
    if (!target || !target->IsPlayer() || AI_VALUE2(uint8, "mana", "self target") < SPELLSTEAL_PVP_MIN_MANA)
        return false;

    // Bench (frost mage vs disc priest duels, old AI): 10 of 16 and 11 of 32 rounds were 150 s draws. The mage cast
    // Spellsteal 17 times a round (20% base mana each) on the priest's Renew / Power Word: Shield / Prayer of Mending,
    // which the priest recast at once, went out of mana by ~90 s with the priest at 40-90% and wanded on. Frost mirror:
    // the same Ice Barrier / Mana Shield ping-pong. Now only a buff that is not a cheap recast (cooldowns, Pain
    // Suppression, Power Infusion, Icy Veins, Innervate...) is worth it - a shield / HoT only on a target in its kill
    // window - and at most one Spellsteal per SPELLSTEAL_PVP_INTERVAL_MS.
    if (!SpellstealPvpReady(bot))
        return false;

    return FindStealWorthyBuff(target, target->GetHealthPct() < SPELLSTEAL_KILL_WINDOW_HEALTH) != nullptr;
}

bool MagePvpMeleeTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, MAGE_PVP_MELEE_RANGE);
    return melee && !ai::pvp::IsHardControlled(melee);
}

bool MageKiteTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasRootAura() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    return ai::pvp::FindEnemyPlayerOnBot(bot, MAGE_KITE_RANGE, true) != nullptr;
}

bool IceLanceFrozenPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive() || !target->IsPlayer() || !target->isFrozen())
        return false;

    if (bot->isMoving())
        return true;

    // Longest freeze (Frost Nova, Freeze, Frostbite, Shattered Barrier) still on the target.
    int32 remaining = 0;
    for (AuraEffect const* effect : target->GetAuraEffectsByType(SPELL_AURA_MOD_ROOT))
        if (Aura const* aura = effect->GetBase())
            remaining = std::max(remaining, aura->GetDuration());

    return remaining < FROSTBOLT_WINDOW_MS;
}

bool IceBarrierPvpTrigger::IsActive()
{
    return ai::pvp::IsInPvpCombat(bot) && bot->IsInCombat() && botAI->HasSpell("ice barrier") &&
           !botAI->HasAura("ice barrier", bot);
}

bool BlinkStunnedTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !bot->HasAuraType(SPELL_AURA_MOD_STUN))
        return false;

    // Only worth the cooldown when someone is actually on the mage.
    for (Unit* attacker : bot->getAttackers())
    {
        if (attacker && attacker->IsAlive() && bot->GetExactDist2d(attacker) <= BLINK_STUNNED_ATTACKER_RANGE)
            return true;
    }

    return false;
}

// ---- PvP round 2 ---------------------------------------------------------------------------------------------------

namespace
{
constexpr float MAGE_SLOW_RANGE = 30.0f;
}  // namespace

Unit* FindMageSlowTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || !botAI->HasSpell("slow"))
        return nullptr;

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    return ai::pvp::FindEnemyPlayerInRange(bot, enemies, MAGE_SLOW_RANGE,
                                           [botAI, bot](Player* enemy)
                                           {
                                               return PlayerbotAI::IsMelee(enemy, true) &&
                                                      ai::pvp::IsTargeting(enemy, bot) &&
                                                      !ai::pvp::IsMovementImpaired(enemy) &&
                                                      !enemy->IsImmunedToDamage(SPELL_SCHOOL_MASK_ARCANE) &&
                                                      !botAI->HasAura("slow", enemy);
                                           });
}

bool ArcanePresenceOfMindPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !botAI->HasAura("arcane power", bot) ||
        botAI->HasAura("presence of mind", bot))
        return false;

    uint32 const spellId = AI_VALUE2(uint32, "spell id", "presence of mind");
    if (!spellId || bot->HasSpellCooldown(spellId))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    return target && target->IsAlive() && target->IsPlayer();
}

// ---- v47 Icy Veins audit (PvP only, not legacy) ------------------------------------------------------------------

bool IcyVeinsTrigger::IsActive() { return BoostTrigger::IsActive() && ai::pvp::BurstWindowOpen(botAI); }

bool ArcanePowerTrigger::IsActive() { return BoostTrigger::IsActive() && ai::pvp::BurstWindowOpen(botAI); }

bool PvpIceArmorTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !(bot->InArena() || bot->InBattleground() || ai::pvp::IsInPvpCombat(bot)) ||
        !botAI->HasSpell("ice armor") || botAI->HasAura("ice armor", bot))
        return false;

    // Mid-fight only while nobody is on the mage: the armor swap costs a global cooldown.
    if (bot->IsInCombat() && (ai::pvp::FindEnemyPlayerOnBot(bot, 30.0f) || bot->GetHealthPct() < 70.0f))
        return false;

    uint8 melee = 0;
    uint8 others = 0;
    for (ObjectGuid const& guid : AI_VALUE(GuidVector, "nearest enemy players"))
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsInMap(bot) || !enemy->IsHostileTo(bot))
            continue;

        if (PlayerbotAI::IsMelee(enemy, true))
            ++melee;
        else
            ++others;
    }

    return melee >= 2 || (melee && !others);
}
// ---- end v47 Icy Veins audit ---------------------------------------------------------------------------------------

namespace MageFood
{
    uint32 CountConjured(Player* player)
    {
        uint32 count = 0;
        for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
            if (Item* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
                if (item->GetTemplate()->IsConjuredConsumable())
                    count += item->GetCount();
        for (uint8 bag = INVENTORY_SLOT_BAG_START; bag < INVENTORY_SLOT_BAG_END; ++bag)
            if (Bag* pBag = player->GetBagByPos(bag))
                for (uint32 slot = 0; slot < pBag->GetBagSize(); ++slot)
                    if (Item* item = pBag->GetItemByPos(slot))
                        if (item->GetTemplate()->IsConjuredConsumable())
                            count += item->GetCount();
        return count;
    }

    Player* FindHungryRealPlayer(Player* bot)
    {
        Group* group = bot->GetGroup();
        if (!group)
            return nullptr;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == bot || GET_PLAYERBOT_AI(member) || !member->IsAlive() || member->IsInCombat() ||
                !member->IsInMap(bot) || bot->GetExactDist(member) > 30.0f)
                continue;
            if (CountConjured(member) < 10)
                return member;
        }
        return nullptr;
    }
}

bool PartyNeedsConjuredFoodTrigger::IsActive()
{
    return !bot->IsInCombat() && !bot->IsMounted() && MageFood::FindHungryRealPlayer(bot) != nullptr;
}

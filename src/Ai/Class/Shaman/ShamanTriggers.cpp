/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ShamanTriggers.h"
#include "Creature.h"
#include "InstanceScript.h"
#include "ItemTemplate.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PvpBurst.h"
#include "PvpOffensiveDispel.h"
#include "PvpUtils.h"
#include "TotemsShamanStrategy.h"
#include "Unit.h"
#include <ctime>
#include <mutex>
#include <set>
#include <unordered_map>

bool MainHandWeaponNoImbueTrigger::IsActive()
{
    Item* const itemForSpell = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    if (!itemForSpell || itemForSpell->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT))
        return false;

    return true;
}

bool OffHandWeaponNoImbueTrigger::IsActive()
{
    Item* const itemForSpell = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    if (!itemForSpell)
        return false;

    uint32 invType = itemForSpell->GetTemplate()->InventoryType;
    bool allowedType = (invType == INVTYPE_WEAPON) || (invType == INVTYPE_WEAPONOFFHAND);
    if (itemForSpell->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT) || !allowedType)
        return false;

    return true;
}

bool ShockTrigger::IsActive()
{
    return SpellTrigger::IsActive() &&
        !botAI->HasAura("flame shock", GetTarget(), false, true) &&
        !botAI->HasAura("frost shock", GetTarget(), false, true);
}

// Checks if the target's health is above 25%/1500 hp. Returns false if either are true.
// This logic exists to prevent the use of Earth Shock on bosses as an Elemental Shaman.
bool EarthShockExecuteTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    float percent = 100.0f * target->GetHealth() / target->GetMaxHealth();
    if (percent >= 25.0f)
        return false;

    if (target->GetHealth() >= 1500)
        return false;

    return true;
}

bool TotemTrigger::IsActive()
{
    return AI_VALUE(uint8, "attacker count") >= attackerCount &&
        !AI_VALUE2(bool, "has totem", name) &&
        !botAI->HasAura(name, bot);
}

bool WaterWalkingTrigger::IsActive()
{
    return BuffTrigger::IsActive() && AI_VALUE2(bool, "swimming", "self target");
}

bool WaterBreathingTrigger::IsActive()
{
    return BuffTrigger::IsActive() && AI_VALUE2(bool, "swimming", "self target");
}

bool WaterWalkingOnPartyTrigger::IsActive()
{
    return BuffOnPartyTrigger::IsActive() && AI_VALUE2(bool, "swimming", "self target");
}

bool WaterBreathingOnPartyTrigger::IsActive()
{
    return BuffOnPartyTrigger::IsActive() && AI_VALUE2(bool, "swimming", "self target");
}

// Checks if Chain Lightning is on Cooldown, and prevents activation if it is.
// This is to ensure that Elemental Mastery is used on Lava Burst (2.0 second cast),
// and not on Chain Lightning (1.5 second cast with talents).
bool ElementalMasteryTrigger::IsActive()
{
    // v47 PvP (not legacy): Elemental Mastery opens the burst - Flame Shock ticking on the kill target, Lava Burst
    // ready (EM makes it instant), and the burst window open (enemy healer locked out, target below 50% or 20 s in).
    if (!botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot))
        return IsPvpElementalMasteryReady(botAI);

    // The cooldown sits on the rank actually cast (highest known), not on rank 1 (421).
    uint32 const chainLightningId = AI_VALUE2(uint32, "spell id", "chain lightning");
    return chainLightningId && bot->HasSpellCooldown(chainLightningId);
}

// Checks if Sprit Wolves are out/if Spirit Walk buff is not on the bot/if the cooldown for Spirit Walk is ready.
// There is custom code for the Spirit Walk cooldown (32 seconds), since no working
// code exists in the AC/Playerbots repo for checking if a guardian's spell is on cooldown.
bool SpiritWalkTrigger::IsActive()
{
    constexpr uint32 SPIRIT_WOLF = 29264u;
    constexpr uint32 SPIRIT_WALK_SPELL_ID = 58875u;
    constexpr int COOLDOWN_IN_SECONDS = 32;

    time_t now = time(nullptr);

    if ((now - lastSpiritWalkTime) < COOLDOWN_IN_SECONDS)
        return false;

    for (Unit* unit : bot->m_Controlled)
    {
        Creature* wolf = dynamic_cast<Creature*>(unit);
        if (wolf && wolf->GetEntry() == SPIRIT_WOLF && wolf->IsAlive())
        {
            if (!bot->HasAura(SPIRIT_WALK_SPELL_ID))
            {
                lastSpiritWalkTime = now;
                return true;
            }
        }
    }

    return false;
}

// Checks if the bot knows Call of the Elements, and prevents the trigger firing if it doesn't.
// Fires the trigger if at least 2 of the totem slots are empty or out of range.
bool CallOfTheElementsTrigger::IsActive()
{
    if (!botAI->CanCastSpell(SPELL_CALL_OF_THE_ELEMENTS, bot, true))
    {
        return false;
    }

    int emptyCount = 0;
    static const uint8 slots[] = {
        SUMMON_SLOT_TOTEM_EARTH, SUMMON_SLOT_TOTEM_FIRE,
        SUMMON_SLOT_TOTEM_WATER, SUMMON_SLOT_TOTEM_AIR
    };

    for (uint8 slot : slots)
    {
        ObjectGuid guid = bot->m_SummonSlot[slot];
        bool possibleEmpty = false;

        if (guid.IsEmpty())
        {
            possibleEmpty = true;
        }
        else
        {
            Creature* totem = bot->GetMap()->GetCreature(guid);
            if (!totem || totem->GetDistance(bot) > 30.0f)
            {
                possibleEmpty = true;
            }
        }

        if (!possibleEmpty)
        {
            continue;
        }

        if ((slot == SUMMON_SLOT_TOTEM_EARTH && bot->HasSpell(SPELL_STONESKIN_TOTEM_RANK_1)) ||
            (slot == SUMMON_SLOT_TOTEM_FIRE && bot->HasSpell(SPELL_SEARING_TOTEM_RANK_1)) ||
            (slot == SUMMON_SLOT_TOTEM_WATER && bot->HasSpell(SPELL_HEALING_STREAM_TOTEM_RANK_1)) ||
            (slot == SUMMON_SLOT_TOTEM_AIR && bot->HasSpell(SPELL_NATURE_RESISTANCE_TOTEM_RANK_1)))
        {
            emptyCount++;
        }
    }

    return emptyCount >= 2;
}

// Totemic Recall - Prevents the trigger firing under the following circumstances:
// 1. The bot does not have Totemic Recall (level 30).
// 2. The bot is in an instance and any boss encounter is in progress.
// 3. Any group member or their pet is in combat.
// 4. If Mana Tide Totem or Fire Elemental Totem is active and within 30 yards of the bot.
// 5. Finally, if any totem summon slot is not empty, the trigger will fire.
bool TotemicRecallTrigger::IsActive()
{
    if (!bot->HasSpell(SPELL_TOTEMIC_RECALL))
        return false;

    Map* map = bot->GetMap();
    if (map && map->IsDungeon())
    {
        InstanceScript* instance = ((InstanceMap*)map)->GetInstanceScript();
        if (instance)
        {
            for (uint32 i = 0; i < instance->GetEncounterCount(); ++i)
            {
                if (instance->GetBossState(i) == IN_PROGRESS)
                    return false;
            }
        }
    }

    Group* group = bot->GetGroup();
    if (group)
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member)
                continue;

            if (member->IsInCombat())
                return false;

            Pet* pet = member->GetPet();
            if (pet && pet->IsInCombat())
                return false;
        }
    }

    ObjectGuid guid = bot->m_SummonSlot[SUMMON_SLOT_TOTEM_WATER];
    if (!guid.IsEmpty())
    {
        Creature* totem = bot->GetMap()->GetCreature(guid);
        uint32 currentSpell = 0;
        if (totem)
        {
            currentSpell = totem->GetUInt32Value(UNIT_CREATED_BY_SPELL);
        }

        for (size_t i = 0; i < MANA_TIDE_TOTEM_COUNT; ++i)
        {
            if (currentSpell == MANA_TIDE_TOTEM[i] && totem && totem->GetDistance(bot) <= 30.0f)
                return false;
        }
    }

    guid = bot->m_SummonSlot[SUMMON_SLOT_TOTEM_FIRE];
    if (!guid.IsEmpty())
    {
        Creature* totem = bot->GetMap()->GetCreature(guid);
        uint32 currentSpell = 0;
        if (totem)
        {
            currentSpell = totem->GetUInt32Value(UNIT_CREATED_BY_SPELL);
        }

        for (size_t i = 0; i < FIRE_ELEMENTAL_TOTEM_COUNT; ++i)
        {
            if (currentSpell == FIRE_ELEMENTAL_TOTEM[i] && totem && totem->GetDistance(bot) <= 30.0f)
                return false;
        }
    }

    return !bot->m_SummonSlot[SUMMON_SLOT_TOTEM_EARTH].IsEmpty() ||
           !bot->m_SummonSlot[SUMMON_SLOT_TOTEM_FIRE].IsEmpty() ||
           !bot->m_SummonSlot[SUMMON_SLOT_TOTEM_WATER].IsEmpty() ||
           !bot->m_SummonSlot[SUMMON_SLOT_TOTEM_AIR].IsEmpty();
}

// Find the active totem strategy for this slot, and return the highest-rank spellId the bot knows for it
static uint32 GetRequiredTotemSpellId(PlayerbotAI* botAI, char const* strategies[],
    uint32 const* spellList[], const size_t spellCounts[], size_t numStrategies)
{
    Player* bot = botAI->GetBot();
    for (size_t i = 0; i < numStrategies; ++i)
    {
        if (botAI->HasStrategy(strategies[i], BOT_STATE_COMBAT))
        {
            // Find the highest-rank spell the bot knows
            for (size_t j = 0; j < spellCounts[i]; ++j)
            {
                if (bot->HasSpell(spellList[i][j]))
                {
                    return spellList[i][j];
                }
            }
        }
    }

    return 0;  // No relevant strategy active, or bot doesn't know any rank
}

// PvP: a situational totem the PvP triggers just dropped (Tremor / Earthbind, Grounding) holds its slot while it is in
// range. Without this the slot's "no <element> totem" trigger saw the wrong totem and put the strategy totem back one
// GCD later: the v30 legacy A/B Resto shaman vs an Affliction warlock alternated Tremor / Stoneskin every ~1 s (11.6 +
// 10.6 casts/min, Riptide + Healing Wave 0.3/min vs 4.3/min legacy, heal per match 26k vs 45k) and every Grounding
// Totem was replaced by Wrath of Air within 3 s (25/25). Legacy (v22) bots keep the old behaviour.
static bool PvpSituationalTotemHoldsSlot(PlayerbotAI* botAI, Creature* totem, uint32 currentSpell,
                                         uint32 const* spells[], size_t const counts[], size_t n)
{
    Player* bot = botAI->GetBot();
    if (!totem || !currentSpell || botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) ||
        totem->GetDistance(bot) > 30.0f)
        return false;

    for (size_t s = 0; s < n; ++s)
        for (size_t i = 0; i < counts[s]; ++i)
            if (currentSpell == spells[s][i])
                return true;

    return false;
}

bool NoEarthTotemTrigger::IsActive()
{
    // Check if the bot has Stoneskin Totem (required level 4) and prevents the trigger firing if it doesn't
    if (!bot->HasSpell(SPELL_STONESKIN_TOTEM_RANK_1))
        return false;

    ObjectGuid guid = bot->m_SummonSlot[SUMMON_SLOT_TOTEM_EARTH];
    Creature* totem = nullptr;
    uint32 currentSpell = 0;
    if (!guid.IsEmpty())
    {
        totem = bot->GetMap()->GetCreature(guid);
        if (totem)
        {
            currentSpell = totem->GetUInt32Value(UNIT_CREATED_BY_SPELL);
        }
    }

    // Define supported earth totem strategies for this slot:
    static char const* names[] = {"strength of earth", "stoneskin", "tremor", "earthbind"};
    static uint32 const* spells[] = {STRENGTH_OF_EARTH_TOTEM, STONESKIN_TOTEM, TREMOR_TOTEM, EARTHBIND_TOTEM};
    static const size_t counts[] = {STRENGTH_OF_EARTH_TOTEM_COUNT, STONESKIN_TOTEM_COUNT, TREMOR_TOTEM_COUNT,
                                    EARTHBIND_TOTEM_COUNT};

    uint32 requiredSpell = GetRequiredTotemSpellId(botAI, names, spells, counts, 4);

    // EXCEPTION: If Stoneclaw Totem is out and in range, consider the slot "occupied" (do not fire the trigger)
    for (size_t i = 0; i < STONECLAW_TOTEM_COUNT; ++i)
    {
        if (currentSpell == STONECLAW_TOTEM[i] && totem && totem->GetDistance(bot) <= 30.0f)
            return false;
    }

    static uint32 const* pvpSpells[] = {TREMOR_TOTEM, EARTHBIND_TOTEM};
    static const size_t pvpCounts[] = {TREMOR_TOTEM_COUNT, EARTHBIND_TOTEM_COUNT};
    if (PvpSituationalTotemHoldsSlot(botAI, totem, currentSpell, pvpSpells, pvpCounts, 2))
        return false;

    // If no relevant strategy, only care if the slot is empty or totem is too far away
    if (!requiredSpell)
        return guid.IsEmpty() || !totem || totem->GetDistance(bot) > 30.0f;

    // Fire if slot is empty or wrong totem or totem is too far away
    return !currentSpell || currentSpell != requiredSpell || !totem || totem->GetDistance(bot) > 30.0f;
}

bool NoFireTotemTrigger::IsActive()
{
    // Check if the bot has Searing Totem (required level 10) and prevents the trigger firing if it doesn't
    if (!bot->HasSpell(SPELL_SEARING_TOTEM_RANK_1))
        return false;

    ObjectGuid guid = bot->m_SummonSlot[SUMMON_SLOT_TOTEM_FIRE];
    Creature* totem = nullptr;
    uint32 currentSpell = 0;
    if (!guid.IsEmpty())
    {
        totem = bot->GetMap()->GetCreature(guid);
        if (totem)
        {
            currentSpell = totem->GetUInt32Value(UNIT_CREATED_BY_SPELL);
        }
    }

    // Define supported fire totem strategies for this slot:
    static char const* names[] = {"searing", "magma", "flametongue", "wrath", "frost resistance"};
    static uint32 const* spells[] = {SEARING_TOTEM, MAGMA_TOTEM, FLAMETONGUE_TOTEM, TOTEM_OF_WRATH,
                                     FROST_RESISTANCE_TOTEM};
    static const size_t counts[] = {SEARING_TOTEM_COUNT, MAGMA_TOTEM_COUNT, FLAMETONGUE_TOTEM_COUNT, TOTEM_OF_WRATH_COUNT,
                                    FROST_RESISTANCE_TOTEM_COUNT};

    uint32 requiredSpell = GetRequiredTotemSpellId(botAI, names, spells, counts, 5);

    // EXCEPTION: If Fire Elemental is out and in range, consider the slot "occupied" (do not fire the trigger)
    for (size_t i = 0; i < FIRE_ELEMENTAL_TOTEM_COUNT; ++i)
    {
        if (currentSpell == FIRE_ELEMENTAL_TOTEM[i] && totem && totem->GetDistance(bot) <= 30.0f)
            return false;
    }

    // If no relevant strategy, only care if the slot is empty or totem is too far away
    if (!requiredSpell)
        return guid.IsEmpty() || !totem || totem->GetDistance(bot) > 30.0f;

    // Fire if slot is empty or wrong totem or totem is too far away
    return !currentSpell || currentSpell != requiredSpell || !totem || totem->GetDistance(bot) > 30.0f;
}

bool NoWaterTotemTrigger::IsActive()
{
    // Check if the bot has Healing Stream Totem (required level 20) and prevents the trigger firing if it doesn't
    if (!bot->HasSpell(SPELL_HEALING_STREAM_TOTEM_RANK_1))
        return false;

    ObjectGuid guid = bot->m_SummonSlot[SUMMON_SLOT_TOTEM_WATER];
    Creature* totem = nullptr;
    uint32 currentSpell = 0;
    if (!guid.IsEmpty())
    {
        totem = bot->GetMap()->GetCreature(guid);
        if (totem)
        {
            currentSpell = totem->GetUInt32Value(UNIT_CREATED_BY_SPELL);
        }
    }

    // Define supported water totem strategies for this slot:
    static char const* names[] = {"healing stream", "mana spring", "cleansing", "fire resistance"};
    static uint32 const* spells[] = {HEALING_STREAM_TOTEM, MANA_SPRING_TOTEM, CLEANSING_TOTEM, FIRE_RESISTANCE_TOTEM};
    static const size_t counts[] = {HEALING_STREAM_TOTEM_COUNT, MANA_SPRING_TOTEM_COUNT, CLEANSING_TOTEM_COUNT,
                                    FIRE_RESISTANCE_TOTEM_COUNT};

    uint32 requiredSpell = GetRequiredTotemSpellId(botAI, names, spells, counts, 4);

    // EXCEPTION: If Mana Tide is out and in range, consider the slot "occupied" (do not fire the trigger)
    for (size_t i = 0; i < MANA_TIDE_TOTEM_COUNT; ++i)
    {
        if (currentSpell == MANA_TIDE_TOTEM[i] && totem && totem->GetDistance(bot) <= 30.0f)
            return false;
    }

    // If no relevant strategy, only care if the slot is empty or totem is too far away
    if (!requiredSpell)
    {
        return guid.IsEmpty() || !totem || totem->GetDistance(bot) > 30.0f;
    }

    // Fire if slot is empty or wrong totem or totem is too far away
    return !currentSpell || currentSpell != requiredSpell || !totem || totem->GetDistance(bot) > 30.0f;
}

bool NoAirTotemTrigger::IsActive()
{
    // Check if the bot has Nature Resistance Totem (required level 30) and prevents the trigger firing if it doesn't
    if (!bot->HasSpell(SPELL_NATURE_RESISTANCE_TOTEM_RANK_1))
        return false;

    ObjectGuid guid = bot->m_SummonSlot[SUMMON_SLOT_TOTEM_AIR];
    Creature* totem = nullptr;
    uint32 currentSpell = 0;
    if (!guid.IsEmpty())
    {
        totem = bot->GetMap()->GetCreature(guid);
        if (totem)
        {
            currentSpell = totem->GetUInt32Value(UNIT_CREATED_BY_SPELL);
        }
    }

    // Define supported air totem strategies for this slot:
    static char const* names[] = {"wrath of air", "windfury", "nature resistance", "grounding"};
    static uint32 const* spells[] = {WRATH_OF_AIR_TOTEM, WINDFURY_TOTEM, NATURE_RESISTANCE_TOTEM, GROUNDING_TOTEM};
    static const size_t counts[] = {WRATH_OF_AIR_TOTEM_COUNT, WINDFURY_TOTEM_COUNT, NATURE_RESISTANCE_TOTEM_COUNT,
                                    GROUNDING_TOTEM_COUNT};

    uint32 requiredSpell = GetRequiredTotemSpellId(botAI, names, spells, counts, 4);

    static uint32 const* pvpSpells[] = {GROUNDING_TOTEM};
    static const size_t pvpCounts[] = {GROUNDING_TOTEM_COUNT};
    if (PvpSituationalTotemHoldsSlot(botAI, totem, currentSpell, pvpSpells, pvpCounts, 1))
        return false;

    // If no relevant strategy, only care if the slot is empty or totem is too far away
    if (!requiredSpell)
    {
        return guid.IsEmpty() || !totem || totem->GetDistance(bot) > 30.0f;
    }

    // Fire if slot is empty or wrong totem or totem is too far away
    return !currentSpell || currentSpell != requiredSpell || !totem || totem->GetDistance(bot) > 30.0f;
}

bool SetTotemTrigger::IsActive()
{
   uint32 highestKnownSpell = 0;
   for (size_t i = 0; i < totemSpellIdsCount; ++i)
   {
       const uint32 spellId = totemSpellIds[i];
       if (bot->HasSpell(spellId))
       {
           highestKnownSpell = spellId;
           break;
       }
   }

   if (!highestKnownSpell)
       return false;

   ActionButton const* button = bot->GetActionButton(actionButtonId);
   if (!button || button->GetType() != ACTION_BUTTON_SPELL || button->GetAction() == 0)
       return true;

   if (button->GetAction() != highestKnownSpell)
       return true;

   return false;
}

namespace
{
constexpr float EARTH_SHIELD_RANGE = 40.0f;
constexpr float EARTH_SHIELD_KEEP_HEALTH = 80.0f;
constexpr float EARTH_SHIELD_MOVE_HEALTH = 60.0f;
constexpr uint8 EARTH_SHIELD_REFRESH_CHARGES = 2;
constexpr float PURGE_RANGE = 30.0f;
constexpr uint8 PURGE_MIN_MANA = 20;
constexpr float FROST_SHOCK_RANGE = 20.0f;
constexpr float GROUNDING_PROTECT_RANGE = 20.0f;
constexpr int32 GROUNDING_NUKE_CAST_MS = 1500;
constexpr float TREMOR_RANGE = 25.0f;
constexpr float TREMOR_FEAR_CLASS_RANGE = 30.0f;

// High-value magic buffs worth a Purge on an enemy player (the aura's dispel type is checked as well).
char const* const PVP_PURGE_BUFFS[] = {
    "power word: shield", "ice barrier",    "hand of protection", "hand of freedom",    "hand of sacrifice",
    "innervate",          "divine plea",    "power infusion",     "icy veins",          "arcane power",
    "presence of mind",   "fear ward",      "heroism",            "bloodlust",          "nature's swiftness",
};

// The bot's spell `name`: known and off cooldown.
bool IsSpellReady(PlayerbotAI* botAI, std::string const& name)
{
    Player* bot = botAI->GetBot();
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    return spellId && bot->HasSpell(spellId) && !bot->HasSpellCooldown(spellId);
}

// `unit` is the bot or a living group member within `range` of it.
bool IsGroupMemberNear(Player* bot, Unit* unit, float range)
{
    if (unit == bot)
        return true;

    Player* player = unit ? unit->ToPlayer() : nullptr;
    return player && player->IsAlive() && player->IsInSameGroupWith(bot) && bot->GetExactDist2d(player) <= range;
}

bool IsWeaponMeleePlayer(Unit* unit)
{
    Player* player = unit ? unit->ToPlayer() : nullptr;
    if (!player)
        return false;

    switch (player->getClass())
    {
        case CLASS_WARRIOR:
        case CLASS_ROGUE:
        case CLASS_DEATH_KNIGHT:
            return true;
        case CLASS_PALADIN:
        case CLASS_SHAMAN:
        case CLASS_DRUID:
            return PlayerbotAI::IsMelee(player, true);
        default:
            return false;
    }
}

Player* FindLowestPartner(Player* bot, float range)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Player* partner = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !member->IsInMap(bot) ||
            bot->GetExactDist2d(member) > range)
            continue;

        if (!partner || member->GetHealthPct() < partner->GetHealthPct())
            partner = member;
    }

    return partner;
}

bool GroupHasTank(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && member->IsInMap(bot) && PlayerbotAI::IsTank(member))
            return true;
    }

    return false;
}

// The group member (the bot included) carrying the bot's Earth Shield.
Unit* FindEarthShieldHolder(PlayerbotAI* botAI, float range)
{
    Player* bot = botAI->GetBot();
    if (botAI->GetAura("earth shield", bot, true))
        return bot;

    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && member->IsInMap(bot) &&
            bot->GetExactDist2d(member) <= range && botAI->GetAura("earth shield", member, true))
            return member;
    }

    return nullptr;
}
}  // namespace

Unit* FindPvpEarthShieldTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || !IsSpellReady(botAI, "earth shield") || GroupHasTank(bot))
        return nullptr;

    // Round 3: never the shaman itself. Earth Shield and Water Shield are both elemental shields (one per target), so
    // a self Earth Shield removed Water Shield, the "water shield" trigger put it back and removed Earth Shield, and
    // the v24 bench Resto shaman spent every global cooldown on that loop (ES, WS, ES, WS... ~1/s) until it died.
    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    Unit* desired = ai::pvp::FindMostTargetedMember(bot, enemies, EARTH_SHIELD_RANGE, false);
    if (!desired)
        desired = FindLowestPartner(bot, EARTH_SHIELD_RANGE);
    if (!desired)
        return nullptr;

    Unit* holder = FindEarthShieldHolder(botAI, EARTH_SHIELD_RANGE);
    // Focused and low: the shaman keeps its own Earth Shield until it is out of danger.
    if (holder == bot && IsPvpShamanSelfPreservation(botAI))
        return nullptr;

    if (!holder || holder == bot)
        return desired;

    if (holder != desired && holder->GetHealthPct() > EARTH_SHIELD_KEEP_HEALTH &&
        desired->GetHealthPct() < EARTH_SHIELD_MOVE_HEALTH)
        return desired;

    Aura* shield = botAI->GetAura("earth shield", holder, true);
    if (shield && shield->GetCharges() <= EARTH_SHIELD_REFRESH_CHARGES)
        return holder;

    return nullptr;
}

Unit* FindPvpPurgeTarget(PlayerbotAI* botAI) { return FindPvpPurgeTarget(botAI, nullptr, nullptr); }

Unit* FindPvpPurgeTarget(PlayerbotAI* botAI, ai::pvp::OffensiveDispelMemory const* memory, uint32* buffSpellId)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || !IsSpellReady(botAI, "purge") ||
        botAI->GetAiObjectContext()->GetValue<uint8>("mana", "self target")->Get() < PURGE_MIN_MANA)
        return nullptr;

    // v54 (not legacy): healing first, strict buff list, kill-target-only shields, random-pick odds, per-buff backoff
    // (PvpOffensiveDispel.h).
    if (!botAI->IsLegacyPvp())
        return ai::pvp::FindOffensiveDispelTarget(botAI, "purge", PURGE_RANGE, memory, buffSpellId);

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = botAI->GetUnit(guid);
        if (!enemy || !enemy->IsAlive() || bot->GetDistance(enemy) > PURGE_RANGE || !bot->IsWithinLOSInMap(enemy))
            continue;

        for (char const* buff : PVP_PURGE_BUFFS)
        {
            Aura* aura = botAI->GetAura(buff, enemy);
            if (aura && aura->GetSpellInfo()->Dispel == DISPEL_MAGIC)
                return enemy;
        }
    }

    return nullptr;
}

Unit* FindPvpFrostShockTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || !IsSpellReady(botAI, "frost shock"))
        return nullptr;

    for (Unit* attacker : bot->getAttackers())
    {
        if (!attacker || !attacker->IsAlive() || !IsWeaponMeleePlayer(attacker) ||
            bot->GetDistance(attacker) > FROST_SHOCK_RANGE || !bot->IsWithinLOSInMap(attacker))
            continue;

        if (attacker->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED) || attacker->HasAuraType(SPELL_AURA_MOD_ROOT) ||
            attacker->HasAuraType(SPELL_AURA_MOD_STUN))
            continue;

        return attacker;
    }

    return nullptr;
}

bool PvpGroundingTotemTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !IsSpellReady(botAI, "grounding totem") || AI_VALUE2(bool, "has totem", "grounding totem"))
        return false;

    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");
    for (ObjectGuid const& guid : enemies)
    {
        Unit* enemy = botAI->GetUnit(guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsNonMeleeSpellCast(false))
            continue;

        for (CurrentSpellTypes type : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
        {
            Spell* spell = enemy->GetCurrentSpell(type);
            if (!spell || spell->m_spellInfo->IsPositive() ||
                !(spell->m_spellInfo->GetSchoolMask() & SPELL_SCHOOL_MASK_MAGIC))
                continue;

            if (!IsGroupMemberNear(bot, spell->m_targets.GetUnitTarget(), GROUNDING_PROTECT_RANGE))
                continue;

            // Focused and low: any magic cast at the shaman itself (an instant cast cannot be seen coming).
            if (spell->m_targets.GetUnitTarget() == bot && IsPvpShamanSelfPreservation(botAI))
                return true;

            if (ai::pvp::IsLossOfControlSpell(spell->m_spellInfo) || spell->GetCastTime() >= GROUNDING_NUKE_CAST_MS)
                return true;
        }
    }

    return false;
}

bool PvpTremorTotemTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !bot->IsInCombat() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !IsSpellReady(botAI, "tremor totem") || AI_VALUE2(bool, "has totem", "tremor totem"))
        return false;

    constexpr uint64 TREMOR_MECHANICS = (1ULL << MECHANIC_FEAR) | (1ULL << MECHANIC_CHARM) | (1ULL << MECHANIC_SLEEP);
    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && member != bot && IsGroupMemberNear(bot, member, TREMOR_RANGE) &&
                (member->HasAuraType(SPELL_AURA_MOD_FEAR) || member->HasAuraWithMechanic(TREMOR_MECHANICS)))
                return true;
        }
    }

    // Pre-place: the bot cannot drop the totem once it is feared itself.
    GuidVector const enemies = AI_VALUE(GuidVector, "nearest enemy players");
    for (ObjectGuid const& guid : enemies)
    {
        Player* enemy = ObjectAccessor::GetPlayer(*bot, guid);
        if (enemy && enemy->IsAlive() && bot->GetDistance(enemy) <= TREMOR_FEAR_CLASS_RANGE &&
            (enemy->getClass() == CLASS_WARLOCK || enemy->getClass() == CLASS_PRIEST))
            return true;
    }

    return false;
}

// ---- PvP round 2 ---------------------------------------------------------------------------------------------------

namespace
{
constexpr float EARTHBIND_PEEL_RANGE = 9.0f;  // Earthbind pulses in a 10 yd radius around the totem
constexpr float MAELSTROM_HEAL_RANGE = 40.0f;
constexpr float MAELSTROM_HEAL_HEALTH = 45.0f;
constexpr uint8 MAELSTROM_INSTANT_STACKS = 5;
constexpr float SHAMANISTIC_RAGE_PVP_HEALTH = 75.0f;
}  // namespace

bool PvpEarthbindTotemTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !IsSpellReady(botAI, "earthbind totem") || AI_VALUE2(bool, "has totem", "earthbind totem") ||
        AI_VALUE2(bool, "has totem", "tremor totem"))
        return false;

    for (Unit* attacker : bot->getAttackers())
    {
        if (attacker && attacker->IsAlive() && attacker->GetVictim() == bot && IsWeaponMeleePlayer(attacker) &&
            bot->GetDistance(attacker) <= EARTHBIND_PEEL_RANGE && !ai::pvp::IsMovementImpaired(attacker))
            return true;
    }

    return false;
}

bool PvpMaelstromHealTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Aura* maelstrom = botAI->GetAura("maelstrom weapon", bot);
    if (!maelstrom || maelstrom->GetStackAmount() < MAELSTROM_INSTANT_STACKS)
        return false;

    for (Player* member : ai::pvp::GroupMembersInRange(bot, MAELSTROM_HEAL_RANGE, true))
        if (member->GetHealthPct() < MAELSTROM_HEAL_HEALTH && (member == bot || bot->IsWithinLOSInMap(member)))
            return true;

    return false;
}

bool PvpShamanisticRageTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->GetHealthPct() >= SHAMANISTIC_RAGE_PVP_HEALTH ||
        botAI->HasAura("shamanistic rage", bot) || !IsSpellReady(botAI, "shamanistic rage"))
        return false;

    return ai::pvp::CountPlayerMeleeOn(bot) > 0;
}

// ---- PvP round 3 -------------------------------------------------------------------------------------------------

bool WaterShieldTrigger::IsActive()
{
    if (botAI->IsLegacyPvp())
        return BuffTrigger::IsActive();

    if (!BuffTrigger::IsActive())
        return false;

    // Focused and low the shaman shields itself with Earth Shield (one elemental shield per target): no loop back.
    if (ai::pvp::IsInPvpCombat(bot) && botAI->GetAura("earth shield", bot, true))
        return false;

    if (!ai::pvp::IsInPvpCombat(bot) || AI_VALUE2(uint8, "mana", "self target") < sPlayerbotAIConfig.LowMana)
        return true;

    for (Player* member : ai::pvp::GroupMembersInRange(bot, ai::pvp::CURE_HOLD_RANGE, true))
        if (member->GetHealthPct() < sPlayerbotAIConfig.LowHealth)
            return false;

    return true;
}

// ---- Caster comp fixes (5v5 telemetry: Resto 2.5 heals vs 6.7 Purges per match, Mana Tide 0.08 per match) ------

namespace
{
constexpr float SELF_PRESERVATION_HEALTH = 60.0f;
constexpr uint8 PVP_MANA_TIDE_MANA = 50;
}  // namespace

bool HasPvpPurgeBuff(PlayerbotAI* botAI, Unit* unit)
{
    if (!unit)
        return false;

    // v54 (not legacy): the same rules as the "pvp purge" finder (PvpOffensiveDispel.h).
    if (!botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(botAI->GetBot()))
        return !ai::pvp::OffensiveDispelHeld(botAI) && ai::pvp::FindOffensiveDispelBuff(botAI, unit, "purge");

    for (char const* buff : PVP_PURGE_BUFFS)
    {
        Aura* aura = botAI->GetAura(buff, unit);
        if (aura && aura->GetSpellInfo()->Dispel == DISPEL_MAGIC)
            return true;
    }

    return false;
}

bool IsPvpShamanSelfPreservation(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (botAI->IsLegacyPvp() || !PlayerbotAI::IsHeal(bot) || bot->GetHealthPct() >= SELF_PRESERVATION_HEALTH ||
        !ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();
    return ai::pvp::CountPlayerMeleeOn(bot) > 0 || ai::pvp::CountEnemiesTargeting(bot, bot, enemies) > 0;
}

bool PurgeTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
        return TargetAuraDispelTrigger::IsActive();

    // Healers: ACTION_DISPEL (50) sat above every heal; "pvp healer purge" purges below the medium heals instead.
    if (PlayerbotAI::IsHeal(bot))
        return false;

    return TargetAuraDispelTrigger::IsActive() && HasPvpPurgeBuff(botAI, GetTarget());
}

bool PvpPurgeTrigger::IsActive()
{
    if (!botAI->IsLegacyPvp() && PlayerbotAI::IsHeal(bot))
        return false;

    return FindPvpPurgeTarget(botAI) != nullptr;
}

bool PvpHealerPurgeTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !PlayerbotAI::IsHeal(bot) || !ai::pvp::IsInPvpCombat(bot))
        return false;

    // The cure hold: a group member in range below 60% gets the global cooldown (the bot cannot be in a magic
    // control and cast anyway, so passing itself only leaves the health check).
    if (ai::pvp::ShouldHoldCure(bot, bot, DISPEL_MAGIC))
        return false;

    return FindPvpPurgeTarget(botAI) != nullptr;
}

bool PvpShamanFocusedSwiftnessTrigger::IsActive()
{
    return IsPvpShamanSelfPreservation(botAI) && botAI->HasAura("nature's swiftness", bot);
}

bool PvpShamanSelfEarthShieldTrigger::IsActive()
{
    return IsPvpShamanSelfPreservation(botAI) && IsSpellReady(botAI, "earth shield") &&
           !botAI->GetAura("earth shield", bot, true);
}

bool PvpManaTideTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !PlayerbotAI::IsHeal(bot) || !ai::pvp::IsInPvpCombat(bot) || !bot->IsInCombat() ||
        bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    return AI_VALUE2(uint8, "mana", "self target") < PVP_MANA_TIDE_MANA && IsSpellReady(botAI, "mana tide totem") &&
           !AI_VALUE2(bool, "has totem", "mana tide totem");
}
// ---- end caster comp fixes ------------------------------------------------------------------------------------------

// ---- v47 Icy Veins audit, Elemental (PvP only, not legacy) ---------------------------------------------------

namespace
{
constexpr uint32 ELEMENTAL_MASTERY_HASTE_AURA = 64701;  // 15 s haste left by Elemental Mastery
constexpr float ELEMENTAL_FROST_SHOCK_RANGE = 20.0f;
constexpr float ELEMENTAL_SELF_HEAL_HEALTH = 40.0f;
constexpr float ELEMENTAL_SELF_HEAL_ALONE_HEALTH = 30.0f;  // below this the shaman heals itself even with a healer
constexpr float ELEMENTAL_MELEE_RANGE = 8.0f;
constexpr float ELEMENTAL_HEALER_RANGE = 40.0f;

bool KnowsReadyShamanSpell(PlayerbotAI* botAI, std::string const& name)
{
    Player* bot = botAI->GetBot();
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    return spellId && bot->HasSpell(spellId) && !bot->HasSpellCooldown(spellId);
}
}  // namespace

bool IsPvpElementalMasteryReady(PlayerbotAI* botAI)
{
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsAlive() || !target->IsPlayer() ||
        !botAI->HasAura("flame shock", target, false, true) || !KnowsReadyShamanSpell(botAI, "lava burst") ||
        !KnowsReadyShamanSpell(botAI, "elemental mastery"))
        return false;

    return ai::pvp::BurstWindowOpen(botAI);
}

namespace
{
// Hotfix 2026-11-18 (owner): in the open world (non-instanced map) and in duels Heroism / Bloodlust only when the group
// faces at least BotTactics.Heroism.WorldMinEnemies (default 3; 0 = off) hostile units in combat with the bot or its group
// within 40 yd (players and mobs). Dungeons, raids, battlegrounds and arenas are unchanged.
bool HeroismEnoughEnemies(Player* bot)
{
    if (!bot->duel && (!bot->GetMap() || bot->GetMap()->Instanceable()))
        return true;

    uint32 const minEnemies = sConfigMgr->GetOption<uint32>("BotTactics.Heroism.WorldMinEnemies", 3, false);
    if (!minEnemies)
        return true;

    if (bot->duel)
        return false;  // one opponent

    std::set<ObjectGuid> seen;
    auto add = [&](Player* member)
    {
        for (Unit* attacker : member->getAttackers())
            if (attacker && attacker->IsAlive() && bot->IsWithinDist(attacker, 40.0f))
                seen.insert(attacker->GetGUID());
    };
    add(bot);
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource(); member && member != bot && member->IsAlive() && bot->IsWithinDist(member, 40.0f))
                add(member);

    return seen.size() >= minEnemies;
}
}  // namespace

bool HeroismTrigger::IsActive()
{
    return BoostTrigger::IsActive() && !botAI->HasAura("exhaustion", bot) && ai::pvp::BurstWindowOpen(botAI) &&
           HeroismEnoughEnemies(bot);
}

bool BloodlustTrigger::IsActive()
{
    return BoostTrigger::IsActive() && !botAI->HasAura("sated", bot) && ai::pvp::BurstWindowOpen(botAI) &&
           HeroismEnoughEnemies(bot);
}


bool PvpElementalFrostShockFollowUpTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || !bot->HasAura(ELEMENTAL_MASTERY_HASTE_AURA) ||
        !KnowsReadyShamanSpell(botAI, "frost shock"))
        return false;

    uint32 const lavaBurst = AI_VALUE2(uint32, "spell id", "lava burst");
    if (!lavaBurst || !bot->HasSpellCooldown(lavaBurst))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    return target && target->IsAlive() && target->IsPlayer() &&
           bot->GetDistance(target) <= ELEMENTAL_FROST_SHOCK_RANGE &&
           bot->IsWithinLOSInMap(target) && !ai::pvp::IsPoorPvpTarget(bot, target, true);
}

bool PvpElementalSelfHealTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || bot->GetHealthPct() >= ELEMENTAL_SELF_HEAL_HEALTH ||
        !botAI->HasSpell("lesser healing wave") || ai::pvp::IsCastLockedOut(bot) || ai::pvp::IsHealImmune(bot))
        return false;

    if (ai::pvp::FindEnemyPlayerOnBot(bot, ELEMENTAL_MELEE_RANGE) ||
        ai::pvp::FindEnemyMeleePlayerNear(bot, AI_VALUE(GuidVector, "nearest enemy players"), ELEMENTAL_MELEE_RANGE))
        return false;

    if (bot->GetHealthPct() < ELEMENTAL_SELF_HEAL_ALONE_HEALTH)
        return true;

    for (Player* member : ai::pvp::GroupMembersInRange(bot, ELEMENTAL_HEALER_RANGE, false))
        if (PlayerbotAI::IsHeal(member, true) && !ai::pvp::IsCastLockedOut(member) && member->IsWithinLOSInMap(bot))
            return false;

    return true;
}
// ---- end v47 Icy Veins audit ---------------------------------------------------------------------------------------

namespace
{
constexpr uint32 PVP_TOTEM_MAINTENANCE_MS = 12000;
std::mutex g_pvpTotemLock;
std::unordered_map<uint64, uint32> g_pvpTotemLastMs;  // raw bot guid -> last maintenance drop allowed
}  // namespace

bool PvpTotemMaintenanceAllowed(Player* bot)
{
    if (!bot || !ai::pvp::IsInPvpCombat(bot))
        return true;

    uint32 const now = getMSTime();
    std::lock_guard<std::mutex> guard(g_pvpTotemLock);
    if (g_pvpTotemLastMs.size() > 8192)
        g_pvpTotemLastMs.clear();
    auto const it = g_pvpTotemLastMs.find(bot->GetGUID().GetRawValue());
    if (it != g_pvpTotemLastMs.end() && getMSTimeDiff(it->second, now) < PVP_TOTEM_MAINTENANCE_MS)
        return false;
    g_pvpTotemLastMs[bot->GetGUID().GetRawValue()] = now;
    return true;
}

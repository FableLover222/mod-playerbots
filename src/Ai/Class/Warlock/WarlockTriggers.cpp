/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "WarlockTriggers.h"
#include "GenericTriggers.h"
#include "Pet.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "TargetValue.h"

static const uint32 SOUL_SHARD_ITEM_ID = 6265;

uint32 GetSoulShardCount(Player* bot)
{
    return bot->GetItemCount(SOUL_SHARD_ITEM_ID, false);  // false = only bags
}

// List of all Soulstone item IDs
static const std::vector<uint32> soulstoneItemIds = {
    5232,   // Minor Soulstone
    16892,  // Lesser Soulstone
    16893,  // Soulstone
    16895,  // Greater Soulstone
    16896,  // Major Soulstone
    22116,  // Master Soulstone
    36895   // Demonic Soulstone
};

uint32 GetSoulstoneCount(Player* bot)
{
    uint32 count = 0;
    for (uint32 id : soulstoneItemIds)
        count += bot->GetItemCount(id, false);  // false = only bags
    return count;
}

bool SpellstoneTrigger::IsActive() { return BuffTrigger::IsActive() && AI_VALUE2(uint32, "item count", getName()) > 0; }

bool FirestoneTrigger::IsActive() { return BuffTrigger::IsActive() && AI_VALUE2(uint32, "item count", getName()) > 0; }

bool WarlockConjuredItemTrigger::IsActive()
{
    return ItemCountTrigger::IsActive() && AI_VALUE2(uint32, "item count", "soul shard") > 0;
}

bool OutOfSoulShardsTrigger::IsActive() { return GetSoulShardCount(botAI->GetBot()) == 0; }

bool TooManySoulShardsTrigger::IsActive() { return GetSoulShardCount(botAI->GetBot()) >= 26; }

bool OutOfSoulstoneTrigger::IsActive() { return GetSoulstoneCount(botAI->GetBot()) == 0; }

bool DemonArmorTrigger::IsActive()
{
    Unit* target = GetTarget();
    return !botAI->HasAura("demon skin", target) && !botAI->HasAura("demon armor", target) &&
           !botAI->HasAura("fel armor", target);
}

bool SoulLinkTrigger::IsActive()
{
    Unit* target = GetTarget();
    return !botAI->HasAura("soul link", target);
}

bool UnendingBreathTrigger::IsActive()
{
    return BuffTrigger::IsActive() && AI_VALUE2(bool, "swimming", "self target");
}

bool UnendingBreathOnPartyTrigger::IsActive()
{
    return BuffOnPartyTrigger::IsActive() && AI_VALUE2(bool, "swimming", "self target");
}

bool DemonicEmpowermentTrigger::IsActive()
{
    Pet* pet = bot->GetPet();
    if (!pet)
        return false;
    return !botAI->HasAura("demonic empowerment", pet);
}

bool DecimationTrigger::IsActive()
{
    Aura* aura = botAI->GetAura(getName(), GetTarget(), false, true);
    return aura && aura->GetDuration() > 3000;
}

// Checks if the bot's mana is below 85% and health is above a low health threshold
bool LifeTapTrigger::IsActive()
{
    if (AI_VALUE2(uint8, "health", "self target") <= sPlayerbotAIConfig.LowHealth)
        return false;

    if (!AI_VALUE2(bool, "has mana", "self target"))
        return false;
    if (AI_VALUE2(uint8, "mana", "self target") >= 85)
        return false;

    return true;
}

// Checks if the Life Tap Glyph buff is active
bool LifeTapGlyphBuffTrigger::IsActive()
{
    constexpr uint32 SPELL_LIFE_TAP_GLYPH = 63320;
    return bot->HasAura(SPELL_LIFE_TAP_GLYPH) && BuffTrigger::IsActive();
}

// Checks if the target has a conflicting debuff that is equal to Curse of the Elements
bool CurseOfTheElementsTrigger::IsActive()
{
    Unit* target = GetTarget();
    if (!target || !target->IsAlive() || !target->IsInWorld())
        return false;

    // List of all spell IDs for Ebon Plague, Earth and Moon, and Curse of the Elements
    static const uint32 CurseOfTheElementsExclusiveDebuffs[] = {// Ebon Plague
                                                                51735, 51734, 51726,
                                                                // Earth and Moon
                                                                48511, 48513, 48514,
                                                                // Curse of the Elements
                                                                1490, 11721, 11722, 27228, 47865};

    // Check if target has any of the exclusive debuffs
    for (uint32 spellId : CurseOfTheElementsExclusiveDebuffs)
    {
        if (target->HasAura(spellId))
            return false;
    }

    // Use default BuffTrigger logic for the rest (only trigger if debuff is missing or expiring)
    return BuffTrigger::IsActive();
}

// Checks if the target has a conflicting debuff that is equal to Curse of Weakness
bool CurseOfWeaknessTrigger::IsActive()
{
    Unit* target = GetTarget();
    if (!target || !target->IsAlive() || !target->IsInWorld())
        return false;
    // List of all spell IDs for Curse of Weakness, Demoralizing Roar, Demoralizing Shout, and Vindication
    static const uint32 CurseOfWeaknessExclusiveDebuffs[] = {// Curse of Weakness
                                                             702, 1108, 6205, 7646, 11707, 11708, 27224, 30909, 50511,
                                                             // Demoralizing Roar
                                                             99, 1735, 9490, 9747, 9898, 26998, 48559, 48560,
                                                             // Demoralizing Shout
                                                             1160, 6190, 11554, 11555, 11556, 25202, 25203, 47437,
                                                             // Vindication
                                                             67, 26017};

    // Check if target has any of the exclusive debuffs
    for (uint32 spellId : CurseOfWeaknessExclusiveDebuffs)
    {
        if (target->HasAura(spellId))
            return false;
    }
    // Use default BuffTrigger logic for the rest (only trigger if debuff is missing or expiring)
    return BuffTrigger::IsActive();
}

struct WarlockPetDef
{
    char const* strategy;  // The strategy string as recognized by the AI (e.g., "imp", "voidwalker", etc.)
    uint32 spellId;        // The spell ID required to summon this pet
    uint32 npcEntry;       // The NPC entry ID for the summoned pet creature
};

// Static array with all relevant Warlock pets and their data
static const WarlockPetDef pets[] = {{"imp", 688, 416},
                                     {"voidwalker", 697, 1860},
                                     {"succubus", 712, 1863},
                                     {"felhunter", 691, 417},
                                     {"felguard", 30146, 17252}};

bool WrongPetTrigger::IsActive()
{
    // Retrieve the bot player and its current pet (if any)
    Player* bot = botAI->GetBot();
    Pet* pet = bot->GetPet();

    // Step 1: Count how many pet strategies are currently enabled for this bot.
    //         While doing so, also remember which pet strategy is the only enabled one (if that's the case).
    int enabledCount = 0;
    WarlockPetDef const* enabledPet =
        nullptr;  // Pointer to the pet definition of the enabled strategy, if only one is enabled
    for (WarlockPetDef const& pd : pets)
    {
        if (botAI->HasStrategy(pd.strategy, BOT_STATE_NON_COMBAT))
        {
            enabledCount++;
            enabledPet = &pd;  // Save the pointer to last enabled pet
        }
    }

    // Step 2: If not exactly one pet strategy is enabled, we should not trigger.
    //         This prevents ambiguous or conflicting situations.
    if (enabledCount != 1)
        return false;

    // Step 3: If there is no pet, do not trigger.
    if (!pet)
        return false;

    // Step 4: At this point, we know only one pet strategy is enabled.
    //         We check if the currently summoned pet matches the enabled strategy.
    bool correctPet = false;
    if (pet)
    {
        CreatureTemplate const* ct = pet->GetCreatureTemplate();
        // Check if the pet's NPC entry matches the expected one for the enabled strategy
        if (ct && ct->Entry == enabledPet->npcEntry)
            correctPet = true;
    }

    // Step 5: If the correct pet is already summoned, the trigger should not activate.
    if (correctPet)
        return false;

    // Step 6: Finally, check if the bot actually knows the spell to summon the desired pet.
    //         If so, the trigger is active (bot should summon the correct pet).
    if (bot->HasSpell(enabledPet->spellId))
        return true;

    // Step 7: If we get here, the bot doesn't know the spell required to support the active pet strategy
    return false;
}

const std::set<uint32> RainOfFireChannelCheckTrigger::RAIN_OF_FIRE_SPELL_IDS = {
    5740,   // Rain of Fire Rank 1
    6219,   // Rain of Fire Rank 2
    11677,  // Rain of Fire Rank 3
    11678,  // Rain of Fire Rank 4
    27212,  // Rain of Fire Rank 5
    47819,  // Rain of Fire Rank 6
    47820   // Rain of Fire Rank 7
};

bool RainOfFireChannelCheckTrigger::IsActive()
{
    Player* bot = botAI->GetBot();

    // Check if the bot is channeling a spell
    if (Spell* spell = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
    {
        // Only trigger if the spell being channeled is Rain of Fire
        if (RAIN_OF_FIRE_SPELL_IDS.count(spell->m_spellInfo->Id))
            return !HasEnoughAoeTargets(botAI, bot->GetPosition(), sPlayerbotAIConfig.SightDistance, minEnemies);
    }

    // Not channeling Rain of Fire
    return false;
}

bool HowlOfTerrorTrigger::IsActive()
{
    if (botAI->IsLegacyPvp())
    {
        // v22: any living attacker within Howl range.
        if (!ai::pvp::IsInPvpCombat(bot))
            return false;
        for (Unit* attacker : bot->getAttackers())
            if (attacker && attacker->IsAlive() && bot->GetExactDist2d(attacker) <= HOWL_OF_TERROR_RADIUS)
                return true;
        return false;
    }

    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    // Skip attackers already controlled or immune to another fear (DR): Howl would only spend its cooldown.
    for (Unit* attacker : bot->getAttackers())
    {
        if (attacker && attacker->IsAlive() && bot->GetExactDist2d(attacker) <= HOWL_OF_TERROR_RADIUS &&
            !ai::pvp::IsHardControlled(attacker) && ai::pvp::DrAllows(attacker, DIMINISHING_FEAR))
            return true;
    }

    return false;
}

// ---- PvP (Affliction focus) ----------------------------------------------------------------------------------------

namespace
{
constexpr float WARLOCK_MELEE_RANGE = 8.0f;
constexpr float WARLOCK_KITE_RANGE = 10.0f;
constexpr float CURSE_OF_EXHAUSTION_CHASE_RANGE = 20.0f;
constexpr float WARLOCK_DOT_RANGE = 36.0f;
constexpr float DRAIN_LIFE_RANGE = 30.0f;

// Enemy player in melee on the warlock that is not already controlled.
Unit* FindWarlockMeleeThreat(Player* bot)
{
    Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, WARLOCK_MELEE_RANGE);
    return melee && !ai::pvp::IsHardControlled(melee) ? melee : nullptr;
}
}  // namespace

bool WarlockPvpKillTargetNeedsDots(PlayerbotAI* botAI)
{
    if (botAI->IsLegacyPvp())
        return false;

    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsAlive() || !target->IsPlayer() || bot->GetDistance(target) > WARLOCK_DOT_RANGE ||
        !bot->IsWithinLOSInMap(target) || target->IsImmunedToDamage(SPELL_SCHOOL_MASK_SHADOW))
        return false;

    for (char const* dot : {"corruption", "unstable affliction"})
        if (botAI->HasSpell(dot) && !botAI->HasAura(dot, target, false, true))
            return true;

    return false;
}

bool WarlockPvpKeepsExhaustion(PlayerbotAI* botAI, Unit* target)
{
    if (botAI->IsLegacyPvp())
        return false;

    return target && ai::pvp::IsInPvpCombat(botAI->GetBot()) &&
           botAI->HasAura("curse of exhaustion", target, false, true);
}

Unit* FindWarlockDeathCoilMeleeTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || bot->GetHealthPct() >= sPlayerbotAIConfig.MediumHealth)
        return nullptr;

    Unit* melee = FindWarlockMeleeThreat(bot);
    return melee && ai::pvp::DrAllows(melee, DIMINISHING_HORROR) ? melee : nullptr;
}

Unit* FindWarlockFearMeleeTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot))
        return nullptr;

    // Any damage-over-time on it (ours or a teammate's) breaks Fear within a tick or two.
    Unit* melee = FindWarlockMeleeThreat(bot);
    if (!melee || melee->HasAuraType(SPELL_AURA_PERIODIC_DAMAGE) || !ai::pvp::DrAllows(melee, DIMINISHING_FEAR))
        return nullptr;

    return melee;
}

Unit* FindCurseOfExhaustionTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || !botAI->HasSpell("curse of exhaustion"))
        return nullptr;

    Unit* melee = ai::pvp::FindEnemyPlayerOnBot(bot, CURSE_OF_EXHAUSTION_CHASE_RANGE);
    if (!melee || ai::pvp::IsHardControlled(melee) || botAI->HasAura("curse of exhaustion", melee, false, true))
        return nullptr;

    // Only a chaser: a hunter shooting from range is not kited with a snare.
    Player* enemy = melee->ToPlayer();
    if (!enemy || (!PlayerbotAI::IsMelee(enemy) && bot->GetDistance(melee) > WARLOCK_MELEE_RANGE))
        return nullptr;

    return melee;
}

bool WarlockMeleePressureTrigger::IsActive() { return FindWarlockDeathCoilMeleeTarget(botAI) != nullptr; }

bool WarlockFearMeleeTrigger::IsActive() { return FindWarlockFearMeleeTarget(botAI) != nullptr; }

bool CurseOfExhaustionOnMeleeTrigger::IsActive() { return FindCurseOfExhaustionTarget(botAI) != nullptr; }

bool WarlockKiteTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasRootAura() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    return ai::pvp::FindEnemyPlayerOnBot(bot, WARLOCK_KITE_RANGE, true) != nullptr;
}

bool DrainLifePvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->GetHealthPct() >= healthBelow || bot->isMoving() ||
        ai::pvp::FindEnemyPlayerOnBot(bot, WARLOCK_MELEE_RANGE))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive() || bot->GetDistance(target) > DRAIN_LIFE_RANGE ||
        !bot->IsWithinLOSInMap(target))
        return false;

    // Worth the channel only while our DoTs keep the pressure on.
    return botAI->HasAura("corruption", target, false, true) ||
           botAI->HasAura("unstable affliction", target, false, true);
}

bool WarlockArmorPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !bot->IsInCombat())
        return false;

    if (!botAI->HasSpell("fel armor") && !botAI->HasSpell("demon armor"))
        return false;

    return !botAI->HasAura("fel armor", bot) && !botAI->HasAura("demon armor", bot) &&
           !botAI->HasAura("demon skin", bot);
}

// ---- PvP round 2 ---------------------------------------------------------------------------------------------------

namespace
{
constexpr float WARLOCK_CURSE_RANGE = 30.0f;
constexpr float WARLOCK_PET_SAFE_RANGE = 8.0f;

char const* const WARLOCK_CURSES[] = {"curse of agony",   "curse of the elements", "curse of tongues",
                                      "curse of exhaustion", "curse of weakness",  "curse of doom"};

bool HasOwnCurse(PlayerbotAI* botAI, Unit* unit)
{
    for (char const* curse : WARLOCK_CURSES)
        if (botAI->HasAura(curse, unit, false, true))
            return true;

    return false;
}
}  // namespace

Unit* FindWarlockTonguesTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || !bot->IsInCombat() || !botAI->HasSpell("curse of tongues"))
        return nullptr;

    Unit* killTarget = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    GuidVector const enemies = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest enemy players")->Get();

    // Healers first (longer casts, the cast-time increase hurts most), then the other casters.
    for (bool healersOnly : {true, false})
    {
        Player* target = ai::pvp::FindEnemyPlayerInRange(
            bot, enemies, WARLOCK_CURSE_RANGE,
            [botAI, killTarget, healersOnly](Player* enemy)
            {
                if (enemy == killTarget || enemy->IsImmunedToDamage(SPELL_SCHOOL_MASK_SHADOW))
                    return false;

                bool const healer = PlayerbotAI::IsHeal(enemy, true);
                if (healersOnly ? !healer : (healer || !PlayerbotAI::IsCaster(enemy, true)))
                    return false;

                return !HasOwnCurse(botAI, enemy) && !botAI->HasAura("curse of tongues", enemy);
            });

        if (target)
            return target;
    }

    return nullptr;
}

bool DestroCorruptionPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !botAI->HasSpell("corruption") || !botAI->HasSpell("incinerate"))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive() || !target->IsPlayer() || bot->GetDistance(target) > WARLOCK_CURSE_RANGE + 6.0f ||
        !bot->IsWithinLOSInMap(target) || target->IsImmunedToDamage(SPELL_SCHOOL_MASK_SHADOW))
        return false;

    return botAI->HasAura("immolate", target, false, true) && !botAI->HasAura("corruption", target, false, true) &&
           !botAI->HasAura("seed of corruption", target, false, true);
}

std::string WarlockPreferredSummon(PlayerbotAI* botAI)
{
    for (char const* pet : {"felhunter", "felguard", "succubus", "voidwalker", "imp"})
    {
        std::string const summon = std::string("summon ") + pet;
        if (botAI->HasStrategy(pet, BOT_STATE_NON_COMBAT) && botAI->HasSpell(summon))
            return summon;
    }

    return botAI->HasSpell("summon felhunter") ? "summon felhunter" : "summon imp";
}

bool WarlockPetDeadPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !bot->IsInCombat() || !botAI->HasSpell("fel domination"))
        return false;

    Pet* pet = bot->GetPet();
    if (pet && pet->IsAlive())
        return false;

    // Fel Domination is what makes the summon short enough to risk mid-fight; without it keep casting.
    uint32 const felDomination = AI_VALUE2(uint32, "spell id", "fel domination");
    if (!botAI->HasAura("fel domination", bot) && (!felDomination || bot->HasSpellCooldown(felDomination)))
        return false;

    if (ai::pvp::FindEnemyPlayerOnBot(bot, WARLOCK_PET_SAFE_RANGE))
        return false;

    std::string const summon = WarlockPreferredSummon(botAI);
    return summon == "summon imp" || AI_VALUE2(uint32, "item count", "soul shard") > 0;
}

bool SoulLinkPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !botAI->HasSpell("soul link"))
        return false;

    Pet* pet = bot->GetPet();
    return pet && pet->IsAlive() && !botAI->HasAura("soul link", bot);
}

// ---- v47 Icy Veins audit (PvP only, not legacy) ------------------------------------------------------------------

bool WarlockPvpWantsElements(PlayerbotAI* botAI, Unit* target)
{
    Player* bot = botAI->GetBot();
    if (botAI->IsLegacyPvp() || !target || !target->IsPlayer() || !ai::pvp::IsInPvpCombat(bot) ||
        !botAI->HasSpell("unstable affliction") || !botAI->HasSpell("curse of the elements") ||
        target != botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() ||
        WarlockPvpKeepsExhaustion(botAI, target))
        return false;

    for (Player* member : ai::pvp::GroupMembersInRange(bot, 40.0f, false))
        if (PlayerbotAI::IsCaster(member, true) && !PlayerbotAI::IsHeal(member, true))
            return true;

    return false;
}
// ---- end v47 Icy Veins audit ---------------------------------------------------------------------------------------

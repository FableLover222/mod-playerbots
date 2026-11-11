/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PaladinTriggers.h"
#include "AiFactory.h"
#include "GenericBuffUtils.h"
#include "PaladinHelper.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "SpellMgr.h"
#include <algorithm>

namespace
{
constexpr float HAND_OF_SACRIFICE_TARGET_HEALTH = 45.0f;
constexpr float HAND_OF_SACRIFICE_SELF_HEALTH = 60.0f;
constexpr float HAND_RANGE = 30.0f;
constexpr float BEACON_RANGE = 40.0f;
constexpr uint8 DIVINE_SHIELD_STUNNED_HEALTH = 40;
constexpr float AURA_MASTERY_HEAL_PUSH_HEALTH = 40.0f;
constexpr float SACRED_SHIELD_KEEP_HEALTH = 80.0f;
constexpr float SACRED_SHIELD_MOVE_HEALTH = 50.0f;
}  // namespace

Unit* FindHandOfSacrificeTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot->IsInCombat() || bot->GetHealthPct() < HAND_OF_SACRIFICE_SELF_HEALTH)
        return nullptr;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get();
    if (!target || target == bot || !target->IsPlayer() || !target->IsAlive() ||
        target->GetHealthPct() >= HAND_OF_SACRIFICE_TARGET_HEALTH || bot->GetExactDist2d(target) > HAND_RANGE)
        return nullptr;

    if (!ai::pvp::IsInPvpCombat(bot) && !PlayerbotAI::IsTank(target->ToPlayer()))
        return nullptr;

    if (ai::paladin::HasHandFromCaster(target, bot, {ai::paladin::SPELL_HAND_OF_SACRIFICE}) ||
        botAI->HasAura("hand of protection", target) || botAI->HasAura("divine shield", target))
        return nullptr;

    return target;
}

Unit* FindPvpBeaconTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) ||
        ai::paladin::FindGroupMemberWithAuraFromCaster(bot, ai::paladin::SPELL_BEACON_OF_LIGHT, false))
        return nullptr;

    return ai::paladin::FindPvpPartner(bot, BEACON_RANGE);
}

Unit* FindPvpSacredShieldTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot))
        return nullptr;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get();
    if (!target || !target->IsAlive() || bot->GetExactDist2d(target) > BEACON_RANGE)
        return nullptr;

    // One Sacred Shield per paladin: keep it up, and move it only when its holder is healthy and someone is focused.
    Player* holder = ai::paladin::FindGroupMemberWithAuraFromCaster(bot, ai::paladin::SPELL_SACRED_SHIELD, true);
    if (!holder)
        return target;

    if (holder != target && holder->GetHealthPct() > SACRED_SHIELD_KEEP_HEALTH &&
        target->GetHealthPct() < SACRED_SHIELD_MOVE_HEALTH)
        return target;

    return nullptr;
}

bool HandOfSacrificeOnPartyTrigger::IsActive() { return FindHandOfSacrificeTarget(botAI) != nullptr; }

bool DivineShieldStunnedTrigger::IsActive()
{
    return bot->IsInCombat() && bot->HasAuraType(SPELL_AURA_MOD_STUN) &&
           AI_VALUE2(uint8, "health", "self target") < DIVINE_SHIELD_STUNNED_HEALTH &&
           !(botAI->IsLegacyPvp() ? botAI->HasAura("forbearance", bot) : ai::paladin::HasImmunityLockout(bot));
}

bool DivineProtectionPressureTrigger::IsActive()
{
    if (!bot->IsInCombat() || AI_VALUE2(uint8, "health", "self target") >= sPlayerbotAIConfig.LowHealth)
        return false;

    if (!ai::pvp::IsInPvpCombat(bot) && bot->getAttackers().empty())
        return false;

    if ((botAI->IsLegacyPvp() ? botAI->HasAura("forbearance", bot) : ai::paladin::HasImmunityLockout(bot)) || botAI->HasAura("divine shield", bot) ||
        botAI->HasAura("divine protection", bot))
        return false;

    uint32 divineShieldId = AI_VALUE2(uint32, "spell id", "divine shield");
    return !divineShieldId || bot->HasSpellCooldown(divineShieldId);
}

bool AuraMasteryTrigger::IsActive()
{
    if (!bot->IsInCombat() || !ai::pvp::IsInPvpCombat(bot) || !botAI->HasAura("concentration aura", bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "party member to heal");
    return target && target->IsAlive() && target->GetHealthPct() < AURA_MASTERY_HEAL_PUSH_HEALTH;
}

bool SealTrigger::IsActive()
{
    Unit* target = GetTarget();
    return !botAI->HasAura("seal of justice", target) && !botAI->HasAura("seal of command", target) &&
           !botAI->HasAura("seal of vengeance", target) && !botAI->HasAura("seal of corruption", target) &&
           !botAI->HasAura("seal of righteousness", target) && !botAI->HasAura("seal of light", target) &&
           (!botAI->HasAura("seal of wisdom", target) || AI_VALUE2(uint8, "mana", "self target") > 70);
}

bool CrusaderAuraTrigger::IsActive()
{
    Unit* target = GetTarget();
    return AI_VALUE2(bool, "mounted", "self target") && !botAI->HasAura("crusader aura", target);
}

bool DivineShieldLowHealthTrigger::IsActive()
{
    return botAI->HasAura("divine shield", bot) && AI_VALUE2(uint8, "health", "self target") < 80;
}

Unit* HandOfFreedomOnPartyTrigger::GetTarget()
{
    bool const selfImpaired = botAI->IsMovementImpaired(bot);
    bool const hasSelfHand = selfImpaired && ai::paladin::HasAnyPaladinHandFromCaster(bot, bot);

    if (!bot->GetGroup())
    {
        if (selfImpaired && !hasSelfHand)
            return bot;

        return nullptr;
    }

    if (selfImpaired && !hasSelfHand)
        return bot;

    return Trigger::GetTarget();
}

bool HandOfFreedomOnPartyTrigger::IsActive()
{
    Unit* target = GetTarget();
    if (!target)
        return false;

    if (target != bot &&
        bot->GetExactDist2dSq(target->GetPositionX(), target->GetPositionY()) > 30.0f * 30.0f)
        return false;

    if (!botAI->CanCastSpell("hand of freedom", target))
        return false;

    return !ai::paladin::HasAnyPaladinHandFromCaster(target, bot) && botAI->IsMovementImpaired(target);
}

bool NotSensingUndeadTrigger::IsActive()
{
    return !botAI->HasAura("sense undead", bot);
}

namespace
{
constexpr float AVENGING_WRATH_KEEP_BUBBLE_HEALTH = 50.0f;
constexpr float ART_OF_WAR_HEAL_HEALTH = 50.0f;
constexpr float CLEANSE_RANGE = 30.0f;
constexpr float DIVINE_FAVOR_EMERGENCY_HEALTH = 35.0f;
}  // namespace

bool AvengingWrathTrigger::IsActive()
{
    if (botAI->IsLegacyPvp())
        return BoostTrigger::IsActive();

    if (!BoostTrigger::IsActive())
        return false;

    if (!ai::pvp::IsInPvpCombat(bot) || bot->GetHealthPct() >= AVENGING_WRATH_KEEP_BUBBLE_HEALTH ||
        ai::paladin::HasImmunityLockout(bot))
        return true;

    uint32 divineShieldId = AI_VALUE2(uint32, "spell id", "divine shield");
    return !divineShieldId || bot->HasSpellCooldown(divineShieldId);
}

bool ArtOfWarHealTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || !botAI->HasAura("the art of war", bot, false, false, -1, true))
        return false;

    Unit* target = AI_VALUE(Unit*, "party member to heal");
    return target && target->IsAlive() && target->GetHealthPct() < ART_OF_WAR_HEAL_HEALTH &&
           bot->GetExactDist2d(target) <= BEACON_RANGE;
}

bool SacredShieldOnSelfTrigger::IsActive()
{
    return ai::pvp::IsInPvpCombat(bot) && bot->IsInCombat() &&
           !ai::paladin::FindGroupMemberWithAuraFromCaster(bot, ai::paladin::SPELL_SACRED_SHIELD, true);
}

bool RepentanceOnHealerPvpTrigger::IsActive()
{
    // Stand down when mod-bot-tactics "bt pvp" runs (arena / war-bands): its team CC chain owns healer CC
    // timing, and an uncoordinated Repentance would overlap or waste DR.
    if (botAI->HasStrategy("bt pvp", BOT_STATE_COMBAT))
        return false;
    return ai::pvp::IsInPvpCombat(bot) && InterruptEnemyHealerTrigger::IsActive();
}

Unit* FindCleanseControlTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group || !ai::pvp::IsInPvpCombat(bot))
        return nullptr;

    uint32 const dispelMask = SpellInfo::GetDispelMask(DISPEL_MAGIC) | SpellInfo::GetDispelMask(DISPEL_POISON);
    Player* best = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !member->IsInMap(bot) ||
            bot->GetExactDist2d(member) > CLEANSE_RANGE || !bot->IsWithinLOSInMap(member))
            continue;

        // Unstable Affliction: Cleanse could land on it (silence + backlash damage on the paladin).
        if (!ai::pvp::HasDispellableControl(member, dispelMask) || ai::pvp::HasUnstableAffliction(member))
            continue;

        // A controlled healer first, then the lowest member.
        if (!best || (PlayerbotAI::IsHeal(member) && !PlayerbotAI::IsHeal(best)) ||
            (PlayerbotAI::IsHeal(member) == PlayerbotAI::IsHeal(best) && member->GetHealthPct() < best->GetHealthPct()))
            best = member;
    }

    return best;
}

bool DivineFavorEmergencyTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->HasAura("divine favor", bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "party member to heal");
    return target && target->IsAlive() && target->GetHealthPct() < DIVINE_FAVOR_EMERGENCY_HEALTH &&
           bot->GetExactDist2d(target) <= BEACON_RANGE;
}

bool SealOfRighteousnessPvpTrigger::IsActive()
{
    return ai::pvp::IsInPvpCombat(bot) && !botAI->HasAura("seal of righteousness", bot) &&
           AI_VALUE2(uint8, "mana", "self target") >= sPlayerbotAIConfig.LowMana &&
           // Hysteresis: back from Seal of Wisdom only once mana is comfortable again.
           (!botAI->HasAura("seal of wisdom", bot) || AI_VALUE2(uint8, "mana", "self target") >= sPlayerbotAIConfig.MediumMana);
}

bool HolyShockPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "party member to heal");
    return target && target->IsAlive() && target->GetHealthPct() < 70.0f && bot->GetExactDist2d(target) <= BEACON_RANGE;
}

// ---- PvP round 2 (Holy) --------------------------------------------------------------------------------------------

namespace
{
constexpr float HOLY_HEAL_RANGE = 40.0f;
constexpr float HOJ_PEEL_RANGE = 10.0f;
constexpr float HOJ_PEEL_HEALTH = 60.0f;
constexpr float DIVINE_PLEA_SAFE_HEALTH = 60.0f;

bool IsHolyPaladinInPvp(Player* bot)
{
    return ai::pvp::IsInPvpCombat(bot) && AiFactory::GetPlayerSpecTab(bot) == PALADIN_TAB_HOLY;
}
}  // namespace

Unit* FindHolyHojPeelTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!IsHolyPaladinInPvp(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return nullptr;

    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "hammer of justice")->Get();
    SpellInfo const* hoj = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!hoj || bot->HasSpellCooldown(spellId))
        return nullptr;

    // The most hurt member under melee first.
    std::vector<Player*> members = ai::pvp::GroupMembersInRange(bot, HOLY_HEAL_RANGE, true);
    std::sort(members.begin(), members.end(),
              [](Player* a, Player* b) { return a->GetHealthPct() < b->GetHealthPct(); });

    for (Player* member : members)
    {
        if (member->GetHealthPct() >= HOJ_PEEL_HEALTH)
            break;

        for (Unit* attacker : member->getAttackers())
        {
            if (!attacker || !attacker->IsAlive() || !attacker->IsPlayer() || attacker->GetVictim() != member ||
                bot->GetDistance(attacker) > HOJ_PEEL_RANGE || !bot->IsWithinLOSInMap(attacker))
                continue;

            if (ai::pvp::IsHardControlled(attacker) || attacker->IsImmunedToDamage(SPELL_SCHOOL_MASK_HOLY) ||
                !ai::pvp::DrAllowsSpell(attacker, hoj))
                continue;

            return attacker;
        }
    }

    return nullptr;
}

bool HolyPvpDivinePleaSafe(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!IsHolyPaladinInPvp(bot))
        return true;

    if (ai::pvp::CountPlayerMeleeOn(bot))
        return false;

    for (Player* member : ai::pvp::GroupMembersInRange(bot, HOLY_HEAL_RANGE, true))
        if (member->GetHealthPct() < DIVINE_PLEA_SAFE_HEALTH)
            return false;

    return true;
}

// ---- Retribution PvP round 2 -------------------------------------------------------------------------------------

namespace
{
constexpr float RET_PVP_RANGED_REACH = 30.0f;  // Hammer of Wrath / Exorcism
constexpr float HAMMER_OF_WRATH_HEALTH = 20.0f;

// The current target when it is a living enemy player within `range` and line of sight.
Unit* GetRetPvpTarget(PlayerbotAI* botAI, float range)
{
    Player* bot = botAI->GetBot();
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsPlayer() || !target->IsAlive() || bot->GetDistance(target) > range ||
        !bot->IsWithinLOSInMap(target))
        return nullptr;

    return target;
}

bool IsPaladinSpellReady(PlayerbotAI* botAI, std::string const& name)
{
    Player* bot = botAI->GetBot();
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    return spellId && bot->HasSpell(spellId) && !bot->HasSpellCooldown(spellId) &&
           ai::pvp::HasPowerForSpell(bot, sSpellMgr->GetSpellInfo(spellId));
}
}  // namespace

bool RetAvengingWrathTrigger::IsActive()
{
    // Legacy: the v22 "avenging wrath" node (plain boost trigger, no melee-reach wait).
    if (botAI->IsLegacyPvp())
        return AvengingWrathTrigger::IsActive();

    if (!AvengingWrathTrigger::IsActive())
        return false;

    if (!ai::pvp::IsInPvpCombat(bot))
        return true;

    Unit* target = AI_VALUE(Unit*, "current target");
    return target && target->IsAlive() && bot->IsWithinMeleeRange(target);
}

bool HammerOfWrathPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    Unit* target = GetRetPvpTarget(botAI, RET_PVP_RANGED_REACH);
    return target && target->GetHealthPct() < HAMMER_OF_WRATH_HEALTH && IsPaladinSpellReady(botAI, "hammer of wrath");
}

bool ArtOfWarExorcismPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !botAI->HasAura("the art of war", bot, false, false, -1, true))
        return false;

    return GetRetPvpTarget(botAI, RET_PVP_RANGED_REACH) && IsPaladinSpellReady(botAI, "exorcism");
}
// ---- end Retribution PvP round 2 ---------------------------------------------------------------------------------

// ---- PvP round 3 -------------------------------------------------------------------------------------------------

namespace
{
constexpr float LAY_ON_HANDS_SELF_HEALTH = 30.0f;
constexpr float LAY_ON_HANDS_SELF_LAST_HEALTH = 20.0f;
constexpr float LAY_ON_HANDS_PARTY_HEALTH = 25.0f;
constexpr float LAY_ON_HANDS_RANGE = 40.0f;
constexpr uint32 SPELL_IMMUNE_SHIELD_MARKER = 61988;

// spell_pal_lay_on_hands::CheckCast refuses a self-cast under any of these.
bool HasSelfLayOnHandsLockout(Player* bot)
{
    return ai::paladin::HasImmunityLockout(bot) || bot->HasAura(SPELL_IMMUNE_SHIELD_MARKER);
}

bool KnowsReadyPaladinSpell(PlayerbotAI* botAI, std::string const& name)
{
    Player* bot = botAI->GetBot();
    uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    return spellId && bot->HasSpell(spellId) && !bot->HasSpellCooldown(spellId);
}

bool DivineShieldReady(PlayerbotAI* botAI)
{
    return KnowsReadyPaladinSpell(botAI, "divine shield") && !ai::paladin::HasImmunityLockout(botAI->GetBot());
}
}  // namespace

Unit* FindPvpLayOnHandsTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !KnowsReadyPaladinSpell(botAI, "lay on hands"))
        return nullptr;

    // Divine Shield keeps the paladin alive 12 s to heal itself: it goes first while ready ("critical health", 25%).
    // Still below 20% and unshielded means it did not come: Lay on Hands anyway.
    float const health = bot->GetHealthPct();
    if (health < LAY_ON_HANDS_SELF_HEALTH && !HasSelfLayOnHandsLockout(bot) &&
        (!DivineShieldReady(botAI) || health < LAY_ON_HANDS_SELF_LAST_HEALTH))
        return bot;

    Player* lowest = nullptr;
    for (Player* member : ai::pvp::GroupMembersInRange(bot, LAY_ON_HANDS_RANGE, false))
    {
        if (member->GetHealthPct() >= LAY_ON_HANDS_PARTY_HEALTH || !bot->IsWithinLOSInMap(member))
            continue;

        if (!lowest || member->GetHealthPct() < lowest->GetHealthPct())
            lowest = member;
    }

    return lowest;
}

bool PaladinPvpStrongerSaveReady(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ai::pvp::IsInPvpCombat(bot))
        return false;

    return DivineShieldReady(botAI) ||
           (KnowsReadyPaladinSpell(botAI, "lay on hands") && !HasSelfLayOnHandsLockout(bot));
}
// ---- end PvP round 3 ---------------------------------------------------------------------------------------------

// ---- Hammer of Justice / Repentance as interrupts and CC (PvE + PvP) -------------------------------------------------

namespace
{
constexpr float RET_HOJ_STUN_TARGET_HEALTH = 50.0f;
constexpr float RET_HOJ_STUN_SELF_HEALTH = 35.0f;

// The spell the unit is casting or channeling (cast bar or channel; delayed projectiles and auto-repeat excluded).
Spell* CurrentCastOf(Unit* unit)
{
    if (!unit->IsNonMeleeSpellCast(false, false, true))
        return nullptr;

    if (Spell* channel = unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        return channel;

    return unit->GetCurrentSpell(CURRENT_GENERIC_SPELL);
}
}  // namespace

Unit* ai::paladin::FindControlInterruptTarget(PlayerbotAI* botAI, std::string const& spell, uint8 pick)
{
    Player* bot = botAI->GetBot();
    if (!bot->IsInCombat() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return nullptr;

    AiObjectContext* context = botAI->GetAiObjectContext();
    uint32 const spellId = context->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || !bot->HasSpell(spellId) || bot->HasSpellCooldown(spellId))
        return nullptr;

    float const range = info->GetMaxRange(false, bot);
    bool const legacy = botAI->IsLegacyPvp();
    Unit* current = context->GetValue<Unit*>("current target")->Get();

    auto valid = [&](Unit* unit, bool healOnly) -> bool
    {
        if (!unit || !unit->IsAlive() || !unit->IsInWorld() || !unit->IsInMap(bot) || !bot->IsValidAttackTarget(unit))
            return false;

        Spell* cast = CurrentCastOf(unit);
        if (!cast || (healOnly && !cast->m_spellInfo->IsPositive()))
            return false;

        if (bot->GetDistance(unit) > range || !bot->IsWithinLOSInMap(unit))
            return false;

        if (!info->CheckTargetCreatureType(unit) || unit->IsImmunedToSpell(info))
            return false;

        if (unit->GetCharmerOrOwnerPlayerOrPlayerItself() && !legacy &&
            (ai::pvp::IsDamageImmuneTurtle(unit) || !ai::pvp::DrAllowsSpell(unit, info) ||
             !ai::pvp::InterruptTimingAllows(unit)))
            return false;

        return true;
    };

    GuidVector candidates = context->GetValue<GuidVector>("attackers")->Get();
    if (ai::pvp::IsInPvpCombat(bot))
        for (ObjectGuid const& guid : context->GetValue<GuidVector>("nearest enemy players")->Get())
            if (std::find(candidates.begin(), candidates.end(), guid) == candidates.end())
                candidates.push_back(guid);

    if (pick & CONTROL_PICK_HEALER)
        for (ObjectGuid const& guid : candidates)
        {
            Unit* unit = botAI->GetUnit(guid);
            if (unit && (unit != current || (pick & CONTROL_PICK_CURRENT)) && valid(unit, true))
                return unit;
        }

    if ((pick & CONTROL_PICK_CURRENT) && valid(current, false))
        return current;

    if (pick & CONTROL_PICK_ATTACKER)
        for (ObjectGuid const& guid : candidates)
        {
            Unit* unit = botAI->GetUnit(guid);
            if (unit && unit != current && valid(unit, false))
                return unit;
        }

    return nullptr;
}

bool PaladinControlInterruptTrigger::IsActive()
{
    return ai::paladin::FindControlInterruptTarget(botAI, controlSpell, pick) != nullptr;
}

uint8 RepentanceInterruptPick(PlayerbotAI* botAI)
{
    if (ai::pvp::IsInPvpCombat(botAI->GetBot()) && !botAI->IsLegacyPvp())
        return ai::paladin::CONTROL_PICK_HEALER | ai::paladin::CONTROL_PICK_ATTACKER;

    return ai::paladin::CONTROL_PICK_CURRENT | ai::paladin::CONTROL_PICK_HEALER | ai::paladin::CONTROL_PICK_ATTACKER;
}

bool RepentanceInterruptPaladinTrigger::IsActive()
{
    if (!ai::paladin::FindControlInterruptTarget(botAI, "repentance", RepentanceInterruptPick(botAI)))
        return false;

    // Hammer of Justice (shorter cooldown) answers first when it can reach a cast.
    return !ai::paladin::FindControlInterruptTarget(botAI, "hammer of justice",
                                                     ai::paladin::CONTROL_PICK_CURRENT |
                                                         ai::paladin::CONTROL_PICK_HEALER |
                                                         ai::paladin::CONTROL_PICK_ATTACKER);
}

bool RetHojStunPvpTrigger::IsActive()
{
    if (!ai::pvp::IsInPvpCombat(bot) || botAI->IsLegacyPvp() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        botAI->HasStrategy("bt pvp", BOT_STATE_COMBAT))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive() || !target->IsPlayer())
        return false;

    uint32 const spellId = AI_VALUE2(uint32, "spell id", "hammer of justice");
    SpellInfo const* hoj = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!hoj || bot->HasSpellCooldown(spellId) || bot->GetDistance(target) > hoj->GetMaxRange(false, bot) ||
        !bot->IsWithinLOSInMap(target))
        return false;

    if (ai::pvp::IsHardControlled(target) || ai::pvp::IsDamageImmuneTurtle(target) || target->IsImmunedToSpell(hoj) ||
        !ai::pvp::DrAllowsSpell(target, hoj))
        return false;

    return target->GetHealthPct() < RET_HOJ_STUN_TARGET_HEALTH || botAI->HasAura("avenging wrath", bot) ||
           bot->GetHealthPct() < RET_HOJ_STUN_SELF_HEALTH;
}

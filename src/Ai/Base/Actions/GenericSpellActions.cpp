/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GenericSpellActions.h"
#include "Chat.h"
#include "Config.h"
#include "Engine.h"
#include "Event.h"
#include "GenericBuffUtils.h"
#include "Group.h"
#include "ItemTemplate.h"
#include "ObjectDefines.h"
#include "Opcodes.h"
#include "Pet.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PvpCastGate.h"
#include "PvpTrinketHold.h"
#include "PvpUtils.h"
#include "Playerbots.h"
#include "ServerFacade.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "WorldPacket.h"
#include <ctime>
#include <unordered_set>

using ai::buff::BuffBelowRefreshTarget;
using ai::buff::MakeAuraQualifierForBuff;
using ai::spell::HasSpellOrCategoryCooldown;

namespace
{
    // PvP reflexes: no cast bar into Spell Reflection / an enemy Grounding Totem, and none that an incoming
    // polymorph / fear / hex / cyclone would cut; the instants of the rotation take the global cooldown instead.
    bool IsLostPvpCastBar(PlayerbotAI* botAI, std::string const& spell, Unit* spellTarget)
    {
        Player* bot = botAI->GetBot();
        if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
            return false;

        AiObjectContext* context = botAI->GetAiObjectContext();
        SpellInfo const* info = sSpellMgr->GetSpellInfo(context->GetValue<uint32>("spell id", spell)->Get());
        if (!ai::pvp::HasCastBar(bot, info))
            return false;

        // Deadlock breakers (live 2026-11-08: a warlock idled ~15 s under Grounding): see PvpCastGate.h.
        if (ai::pvp::castgate::BlockedByReflectOrGrounding(bot, spellTarget, info))
            return true;

        return !ai::pvp::castgate::ControlAbandonExhausted(bot) &&
               ai::pvp::CastLostToIncomingControl(bot, info,
                                                  context->GetValue<GuidVector>("nearest enemy players")->Get());
    }

    // PvP (live 2026-11-08: Chain Lightning broke the party mage's Polymorph): no chain / area damage that can reach
    // an enemy held in our side's breakable control or fear. Fails isPossible only, so the engine takes the next
    // (single-target) action in the same tick; see PvpCastGate.h.
    bool BreaksPvpTeamControl(PlayerbotAI* botAI, std::string const& spell, Unit* spellTarget)
    {
        Player* bot = botAI->GetBot();
        if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
            return false;

        AiObjectContext* context = botAI->GetAiObjectContext();
        SpellInfo const* info = sSpellMgr->GetSpellInfo(context->GetValue<uint32>("spell id", spell)->Get());
        if (!info)
            return false;

        // v52 (hunter; bench v48: 2.4 hits a match into the priest's Psychic Scream): no damaging shot at an enemy our
        // side holds in a breakable control / fear unless it is low enough to finish (IsPoorPvpTarget's 25% exception);
        // the engine falls through to a non-damaging action (Hunter's Mark, Tranquilizing Shot, Concussive Shot...).
        if (bot->getClass() == CLASS_HUNTER && spellTarget && spellTarget != bot && ai::pvp::IsDamagingSpell(info) &&
            ai::pvp::HasTeamBreakableControl(bot, spellTarget) &&
            spellTarget->GetHealthPct() >= ai::pvp::BREAKABLE_CC_FINISH_HEALTH)
            return true;

        // Own-CC window (2026-11-12, live: a warlock feared a paladin and idled the whole fear): every class keeps a
        // target our side holds in a breakable control / fear (InvalidTargetValue) and holds back damage that would
        // land before the control ends; a nuke whose cast + travel reaches it as the control ends goes (the precast).
        // The engine falls through to self-buffs, heals, Life Tap, mana / health potions meanwhile.
        if (spellTarget && spellTarget != bot && ai::pvp::castgate::BreaksOwnControlEarly(bot, spellTarget, info))
            return true;

        // v55 (hunter, Jess guide): no shot wasted into Dispersion, magic shots into Anti-Magic Shell, Aimed / Steady
        // Shot into Shield Block - the engine takes the next action (a physical shot, Hunter's Mark, a switch...).
        if (bot->getClass() == CLASS_HUNTER && spellTarget && spellTarget != bot &&
            ai::pvp::IsHunterShotWasted(spellTarget, info))
            return true;

        return ai::pvp::castgate::BreaksTeamControl(bot, spellTarget, info,
                                                    context->GetValue<GuidVector>("possible targets")->Get());
    }

    std::unordered_set<uint32> const& GetMixedTriggerTrinketSpellIds()
    {
        static std::unordered_set<uint32> const mixedTriggerSpellIds = []()
        {
            std::unordered_set<uint32> onUseSpellIds;
            std::unordered_set<uint32> onEquipSpellIds;
            std::unordered_set<uint32> mixedSpellIds;

            auto const* itemTemplates = sObjectMgr->GetItemTemplateStore();
            if (!itemTemplates)
                return mixedSpellIds;

            auto const markSpellId = [&](int32 spellId, uint8 spellTrigger)
            {
                if (spellId <= 0)
                    return;

                if (spellTrigger == ITEM_SPELLTRIGGER_ON_USE)
                {
                    if (onEquipSpellIds.find(spellId) != onEquipSpellIds.end())
                        mixedSpellIds.insert(spellId);

                    onUseSpellIds.insert(spellId);
                }
                else if (spellTrigger == ITEM_SPELLTRIGGER_ON_EQUIP)
                {
                    if (onUseSpellIds.find(spellId) != onUseSpellIds.end())
                        mixedSpellIds.insert(spellId);

                    onEquipSpellIds.insert(spellId);
                }
            };

            for (auto const& itr : *itemTemplates)
            {
                ItemTemplate const& proto = itr.second;
                if (proto.InventoryType != INVTYPE_TRINKET)
                    continue;

                for (uint8 spellIndex = 0; spellIndex < MAX_ITEM_PROTO_SPELLS; ++spellIndex)
                {
                    auto const& spellData = proto.Spells[spellIndex];
                    markSpellId(spellData.SpellId, spellData.SpellTrigger);
                }
            }

            return mixedSpellIds;
        }();

        return mixedTriggerSpellIds;
    }

    bool IsManaRestoreEffect(SpellEffectInfo const& effectInfo)
    {
        return (effectInfo.Effect == SPELL_EFFECT_ENERGIZE &&
                effectInfo.MiscValue == POWER_MANA) ||
               (effectInfo.Effect == SPELL_EFFECT_APPLY_AURA &&
                effectInfo.ApplyAuraName == SPELL_AURA_PERIODIC_ENERGIZE &&
                effectInfo.MiscValue == POWER_MANA);
    }

    bool IsManaEfficiencyEffect(SpellEffectInfo const& effectInfo)
    {
        return effectInfo.Effect == SPELL_EFFECT_APPLY_AURA &&
               (((effectInfo.ApplyAuraName == SPELL_AURA_MOD_POWER_REGEN ||
                  effectInfo.ApplyAuraName == SPELL_AURA_MOD_POWER_REGEN_PERCENT) &&
                 effectInfo.MiscValue == POWER_MANA) ||
                effectInfo.ApplyAuraName == SPELL_AURA_MOD_POWER_COST_SCHOOL ||
                effectInfo.ApplyAuraName == SPELL_AURA_MOD_POWER_COST_SCHOOL_PCT ||
                effectInfo.ApplyAuraName == SPELL_AURA_MOD_MANA_REGEN_INTERRUPT);
    }

    bool IsDefensiveTankEffect(SpellEffectInfo const& effectInfo)
    {
        if (effectInfo.Effect != SPELL_EFFECT_APPLY_AURA)
            return false;

        uint32 const tankRatingsMask =
            (1u << CR_DEFENSE_SKILL) |
            (1u << CR_DODGE) |
            (1u << CR_PARRY) |
            (1u << CR_BLOCK) |
            (1u << CR_HIT_TAKEN_MELEE) |
            (1u << CR_HIT_TAKEN_RANGED) |
            (1u << CR_HIT_TAKEN_SPELL) |
            (1u << CR_CRIT_TAKEN_MELEE) |
            (1u << CR_CRIT_TAKEN_RANGED) |
            (1u << CR_CRIT_TAKEN_SPELL);

        switch (effectInfo.ApplyAuraName)
        {
            case SPELL_AURA_MOD_RESISTANCE:
                return (effectInfo.MiscValue & SPELL_SCHOOL_MASK_NORMAL) != 0;
            case SPELL_AURA_MOD_RATING:
                return (effectInfo.MiscValue & tankRatingsMask) != 0;
            case SPELL_AURA_MOD_INCREASE_HEALTH:
            case SPELL_AURA_MOD_INCREASE_HEALTH_PERCENT:
            case SPELL_AURA_MOD_PARRY_PERCENT:
            case SPELL_AURA_MOD_DODGE_PERCENT:
            case SPELL_AURA_MOD_BLOCK_PERCENT:
            case SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN:
                return true;
            default:
                return false;
        }
    }

    // Not enough mana / rage / energy / runic power for the spell's cost (spell mods included, no charge consumed):
    // CanCastSpell checks with TRIGGERED_IGNORE_POWER_AND_REAGENT_COST, so such casts were tried and FAILED NO_POWER.
    bool IsShortOfPower(Player* bot, uint32 spellId)
    {
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (!info || info->PowerType >= MAX_POWERS || info->PowerType == POWER_RUNE ||
            info->PowerType == POWER_HAPPINESS)
            return false;

        int32 const cost = info->CalcPowerCost(bot, info->GetSchoolMask());
        return cost > 0 && int32(bot->GetPower(Powers(info->PowerType))) < cost;
    }

    // A melee-range spell ("Combat Range") on a unit out of the server's melee reach: the same test as
    // Spell::CheckRange(strict), leeway included, so it is true exactly when the cast would fail OUT_OF_RANGE.
    bool IsMeleeSpellOutOfReach(Player* bot, uint32 spellId, Unit* target)
    {
        if (!spellId || !target || target == bot || bot->GetVehicleBase() == target)
            return false;

        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        if (!info || !info->RangeEntry || info->RangeEntry->ID == 1 || !(info->RangeEntry->Flags & SPELL_RANGE_MELEE))
            return false;

        float maxRange = bot->GetSpellMaxRangeForTarget(target, info);
        bot->ApplySpellMod(info->Id, SPELLMOD_RANGE, maxRange);
        maxRange -= bot->GetLeewayBonusRange(target) > 0.0f ? MIN_MELEE_REACH : 2 * MIN_MELEE_REACH;
        return !bot->IsWithinMeleeRange(target, std::max(maxRange, 0.0f));
    }

    // A non-melee spell on a unit beyond its max range: Spell::CheckRange(strict) for ranged / spell ranges
    // (IsWithinCombatRange, range mods, no leeway). Rogue-agent trace (bench2, old AI, gate on): Judgement of Wisdom /
    // Light ~900 OUT_OF_RANGE fails a run (Ret on a kiting target), Icy Touch 110, Savage Roar 103 (its range is
    // checked against the current target), Death Coil 14, Faerie Fire (Feral) 9.
    bool IsRangedSpellOutOfRange(Player* bot, uint32 spellId, Unit* target)
    {
        if (!spellId || !target || target == bot || bot->GetVehicleBase() == target || !target->IsInWorld() ||
            !target->IsInMap(bot))
            return false;

        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        if (!info || !info->RangeEntry || info->RangeEntry->ID == 1 || (info->RangeEntry->Flags & SPELL_RANGE_MELEE))
            return false;

        float maxRange = bot->GetSpellMaxRangeForTarget(target, info);
        if (maxRange <= 0.0f)
            return false;

        bot->ApplySpellMod(info->Id, SPELLMOD_RANGE, maxRange);
        return !bot->IsWithinCombatRange(target, maxRange);
    }

    // A death knight rune spell without the ready runes (Spell::CheckRuneCost, spell mods included; a ready death rune
    // covers any missing blood / frost / unholy rune). CanCastSpell skips every power check, so Icy Touch / Scourge
    // Strike / Plague Strike / Blood Strike / Bone Shield were cast and FAILED NO_POWER (rogue-agent trace: ~40 a run).
    bool IsShortOfRunes(Player* bot, uint32 spellId)
    {
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (!info || info->PowerType != POWER_RUNE || !info->RuneCostID || bot->getClass() != CLASS_DEATH_KNIGHT ||
            bot->GetCommandStatus(CHEAT_POWER))
            return false;

        SpellRuneCostEntry const* src = sSpellRuneCostStore.LookupEntry(info->RuneCostID);
        if (!src || src->NoRuneCost())
            return false;

        int32 runeCost[NUM_RUNE_TYPES];
        for (uint32 i = 0; i < RUNE_DEATH; ++i)
        {
            runeCost[i] = src->RuneCost[i];
            bot->ApplySpellMod(info->Id, SPELLMOD_COST, runeCost[i]);
        }
        runeCost[RUNE_DEATH] = MAX_RUNES;

        for (uint32 i = 0; i < MAX_RUNES; ++i)
        {
            RuneType const rune = bot->GetCurrentRune(i);
            if (bot->GetRuneCooldown(i) == 0 && runeCost[rune] > 0)
                --runeCost[rune];
        }

        for (uint32 i = 0; i < RUNE_DEATH; ++i)
            if (runeCost[i] > 0)
                runeCost[RUNE_DEATH] += runeCost[i];

        return runeCost[RUNE_DEATH] > MAX_RUNES;
    }

    // A harmful spell Shadowform forbids (SpellInfo::CheckShapeshift): Smite (the alternative of Mind Flay) failed
    // NOT_SHAPESHIFT ~150 times a Shadow priest bench run. CanCastSpell accepts NOT_SHAPESHIFT on purpose - druid
    // spells and the priest's heals / buffs reach their form via a "caster form" / "remove shadowform" prerequisite,
    // which needs isPossible - so only harmful spells in Shadowform are gated (they have no such prerequisite).
    bool IsWrongShapeshift(Player* bot, uint32 spellId)
    {
        if (bot->GetShapeshiftForm() != FORM_SHADOW)
            return false;
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        return info && !info->IsPositive() && info->CheckShapeshift(FORM_SHADOW) != SPELL_CAST_OK;
    }

    // A pet spell the pet cannot cast now: on the pet's cooldown, pet stunned / feared / confused, silenced (for a
    // silenceable spell) or short of the spell's power. Returns the trace reason or nullptr.
    char const* PetSpellBlocked(Pet* pet, uint32 spellId)
    {
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        if (!info)
            return nullptr;
        if (!pet->IsAlive() || pet->HasUnitState(UNIT_STATE_CONTROLLED) || pet->HasUnitState(UNIT_STATE_STUNNED))
            return " pet controlled";
        if (pet->HasSpellCooldown(spellId))
            return " pet cooldown";
        if ((info->PreventionType & SPELL_PREVENTION_TYPE_SILENCE) && pet->HasUnitFlag(UNIT_FLAG_SILENCED))
            return " pet silenced";
        if (info->PowerType < MAX_POWERS)
        {
            int32 const cost = info->CalcPowerCost(pet, info->GetSchoolMask());
            if (cost > 0 && int32(pet->GetPower(Powers(info->PowerType))) < cost)
                return " pet no power";
        }
        return nullptr;
    }
}

CastSpellAction::CastSpellAction(PlayerbotAI* botAI, std::string const spell)
    : Action(botAI, spell), spell(spell), range(botAI->GetRange("spell")) {}

bool CastSpellAction::Execute(Event /*event*/)
{
    if (spell == "conjure food" || spell == "conjure water")
    {
        // uint32 id = AI_VALUE2(uint32, "spell id", spell);
        // if (!id)
        //     return false;

        uint32 castId = 0;

        for (PlayerSpellMap::iterator itr = bot->GetSpellMap().begin(); itr != bot->GetSpellMap().end(); ++itr)
        {
            uint32 spellId = itr->first;

            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
            if (!spellInfo)
                continue;

            std::string const namepart = spellInfo->SpellName[0];
            std::wstring wnamepart;
            if (!Utf8toWStr(namepart, wnamepart))
                return false;

            wstrToLower(wnamepart);

            if (!Utf8FitTo(spell, wnamepart) || spellInfo->Effects[0].Effect != SPELL_EFFECT_CREATE_ITEM)
                continue;

            uint32 itemId = spellInfo->Effects[0].ItemType;
            ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemId);
            if (!proto || bot->CanUseItem(proto) != EQUIP_ERR_OK)
                continue;

            if (spellInfo->Id > castId)
                castId = spellInfo->Id;
        }

        return botAI->CastSpell(castId, bot);
    }

    return botAI->CastSpell(spell, GetTarget());
}

bool CastKnockbackSpellAction::IsBlocked(Player* bot, uint32 noKnockbackGlyph)
{
    return bot->GetMap()->IsDungeon() && !bot->HasAura(noKnockbackGlyph);
}

bool CastKnockbackSpellAction::isUseful()
{
    return !IsBlocked(bot, _noKnockbackGlyph) && CastSpellAction::isUseful();
}

bool CastSpellAction::isUseful()
{
    if (botAI->IsInVehicle() && !botAI->IsInVehicle(false, false, true))
        return false;

    if (spell == "mount" && !bot->IsMounted() && !bot->IsInCombat())
        return true;

    if (spell == "mount" && bot->IsInCombat())
    {
        bot->Dismount();
        return false;
    }

    Unit* spellTarget = GetTarget();
    if (!spellTarget || !spellTarget->IsInWorld() || spellTarget->GetMapId() != bot->GetMapId())
        return false;

    // float combatReach = bot->GetCombatReach() + target->GetCombatReach();
    // if (!PlayerbotAI::IsRanged(bot))
    //     combatReach += 4.0f / 3.0f;

    return AI_VALUE2(bool, "spell cast useful", spell);
           // && ServerFacade::instance().GetDistance2d(bot, target) <= (range + combatReach);
}

bool CastSpellAction::isPossible()
{
    if (botAI->IsInVehicle() && !botAI->IsInVehicle(false, false, true))
    {
        if (!sPlayerbotAIConfig.LogInGroupOnly || (bot->GetGroup() && botAI->HasGameClientMaster()))
            LOG_DEBUG("playerbots", "Can cast spell failed. Vehicle. - bot name: {}", bot->GetName());

        return false;
    }

    if (spell == "mount" && !bot->IsMounted() && !bot->IsInCombat())
        return true;

    if (spell == "mount" && bot->IsInCombat())
    {
        if (!sPlayerbotAIConfig.LogInGroupOnly || (bot->GetGroup() && botAI->HasGameClientMaster()))
            LOG_DEBUG("playerbots", "Can cast spell failed. Mount. - bot name: {}", bot->GetName());

        bot->Dismount();
        return false;
    }

    // Spell* currentSpell = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL); //not used, line marked for removal.
    Unit* spellTarget = GetTarget();
    if (!botAI->CanCastSpell(spell, spellTarget))
        return false;

    // CanCastSpell accepts SPELL_FAILED_OUT_OF_RANGE for every spell, so melee builders (rogue Sinister Strike /
    // Mutilate, ...) were cast and FAILED every tick while the bot was still closing in. Impossible instead: the engine
    // goes on to the alternatives / "reach melee" without a doomed cast (not for legacy bots, not for pet spells).
    // Likewise a spell the bot cannot pay for (CanCastSpell ignores the power cost): FAILED NO_POWER every tick.
    // Ranged / spell-range casts beyond max range and death knight rune spells without ready runes likewise (2026-11-12).
    // Playerbots.CastGate = 0 turns all these gates off, Playerbots.CastGateRange = 0 only the range + rune gates
    // (bench A/B only; default on).
    static bool const castGate = sConfigMgr->GetOption<bool>("Playerbots.CastGate", true, false);
    static bool const castGateRange = sConfigMgr->GetOption<bool>("Playerbots.CastGateRange", true, false);
    if (castGate && !botAI->IsLegacyPvp())
    {
        uint32 const spellId = AI_VALUE2(uint32, "spell id", spell);
        Pet* pet = bot->GetPet();
        if (pet && pet->HasSpell(spellId))
        {
            // Pet spells (Devour Magic, Spell Lock, ...) bypass CanCastSpell: cast while the pet's spell was on
            // cooldown, the pet silenced / controlled or short of mana they FAILED every tick (bench Affliction /
            // Demonology duels: Devour Magic 140 failures, Spell Lock 17 a run).
            // PlayerbotAI::CastSpell casts it as the bot, so the bot's own state counts too: Devour Magic failed
            // SILENCED (the warlock Counterspelled) and NOT_READY (the warlock's GCD) ~90 times a sweep run.
            SpellInfo const* petInfo = sSpellMgr->GetSpellInfo(spellId);
            char const* gate = !castGateRange ? nullptr
                               : PetSpellBlocked(pet, spellId) ? PetSpellBlocked(pet, spellId)
                               : ai::spell::CasterAurasBlock(bot, spellId) ? " caster controlled"
                               : (ai::spell::HasSpellOrCategoryCooldown(bot, spellId) ||
                                  (petInfo && bot->GetGlobalCooldownMgr().HasGlobalCooldown(petInfo))) ? " not ready"
                                                                                                         : nullptr;
            if (gate)
            {
                if (EngineTraceWants(bot))
                    EngineTraceWrite(bot, ("GATE " + spell + gate).c_str());
                return false;
            }
        }
        else
        {
            char const* gate = IsMeleeSpellOutOfReach(bot, spellId, spellTarget)  ? " melee out of reach"
                               : castGateRange && !ReachesTargetFirst() &&
                                         IsRangedSpellOutOfRange(bot, spellId, spellTarget) ? " out of range"
                               : IsShortOfPower(bot, spellId)                     ? " no power"
                               : castGateRange && IsShortOfRunes(bot, spellId)    ? " no runes"
                               : castGateRange && IsWrongShapeshift(bot, spellId) ? " wrong form"
                                                                                  : nullptr;
            if (gate)
            {
                if (EngineTraceWants(bot))
                    EngineTraceWrite(bot, ("GATE " + spell + gate).c_str());
                return false;
            }
        }
    }

    if (BreaksPvpTeamControl(botAI, spell, spellTarget))
        return false;

    if (IsWastedPvpControl(spellTarget))
        return false;

    return !IsLostPvpCastBar(botAI, spell, spellTarget);
}

bool CastSpellAction::IsWastedPvpControl(Unit* spellTarget)
{
    if (!spellTarget || spellTarget == bot || botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot))
        return false;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(AI_VALUE2(uint32, "spell id", spell));
    return info && ai::pvp::castgate::WastesHardControl(bot, spellTarget, info);
}

CastMeleeSpellAction::CastMeleeSpellAction(
    PlayerbotAI* botAI, std::string const spell) : CastSpellAction(botAI, spell)
{
    range = ATTACK_DISTANCE;
}

bool CastMeleeSpellAction::isUseful()
{
    Unit* target = GetTarget();
    if (!target || !bot->IsWithinMeleeRange(target))
        return false;

    return CastSpellAction::isUseful();
}

CastMeleeDebuffSpellAction::CastMeleeDebuffSpellAction(
    PlayerbotAI* botAI, std::string const spell, bool isOwner, float needLifeTime) :
    CastDebuffSpellAction(botAI, spell, isOwner, needLifeTime)
{
    range = ATTACK_DISTANCE;
}

bool CastMeleeDebuffSpellAction::isUseful()
{
    Unit* target = GetTarget();
    if (!target || !bot->IsWithinMeleeRange(target))
        return false;

    return CastDebuffSpellAction::isUseful();
}

bool CastAuraSpellAction::isUseful()
{
    if (!GetTarget() || !CastSpellAction::isUseful())
        return false;

    Aura* aura = botAI->GetAura(spell, GetTarget(), isOwner, checkDuration);
    return BuffBelowRefreshTarget(botAI, aura, beforeDuration);
}

bool CastBuffSpellAction::isUseful()
{
    Unit* target = GetTarget();
    if (!target || !CastSpellAction::isUseful())
        return false;

    Aura* aura = botAI->GetAura(spell, target, isOwner, checkDuration);
    return BuffBelowRefreshTarget(botAI, aura, beforeDuration);
}

bool CastBuffSpellAction::Execute(Event /*event*/)
{
    botAI->forceRebuff.NoteBuffWork();

    return botAI->CastSpell(spell, GetTarget());
}

bool GroupBuffSpellAction::isUseful()
{
    Unit* target = GetTarget();
    if (!target || !CastSpellAction::isUseful())
        return false;

    if (ai::buff::IsGroupVariantEnabled(bot, spell))
    {
        std::string const groupVariant = ai::buff::GroupVariantFor(spell);
        if (!groupVariant.empty() && !BuffBelowRefreshTarget(
                botAI, botAI->GetAura(groupVariant, target, isOwner, checkDuration), beforeDuration))
            return false;
    }

    Aura* aura = botAI->GetAura(spell, target, isOwner, checkDuration);
    return BuffBelowRefreshTarget(botAI, aura, beforeDuration);
}

bool GroupBuffSpellAction::Execute(Event /*event*/)
{
    botAI->forceRebuff.NoteBuffWork();

    std::string missingReagentGroupName;
    std::string const castName = ai::buff::UpgradeToGroupIfAppropriate(
        bot, botAI, spell, &missingReagentGroupName);

    if (!botAI->CastSpell(castName, GetTarget()))
        return false;

    if (!missingReagentGroupName.empty())
        ai::buff::TryAnnounceMissingBuffReagents(botAI, spell, missingReagentGroupName);

    return true;
}

CastEnchantItemMainHandAction::CastEnchantItemMainHandAction(
    PlayerbotAI* botAI, std::string const spell) : CastSpellAction(botAI, spell) {}

bool CastEnchantItemMainHandAction::Execute(Event /*event*/)
{
    Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    return item && botAI->CastSpell(spell, bot, item);
}

bool CastEnchantItemMainHandAction::isPossible()
{
    Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    if (!item || item->GetTemplate()->SubClass == ITEM_SUBCLASS_WEAPON_MISC ||
        item->GetTemplate()->SubClass == ITEM_SUBCLASS_WEAPON_FISHING_POLE ||
        item->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT))
    {
        return false;
    }

    return botAI->CanCastSpell(spell, bot, item);
}

CastEnchantItemOffHandAction::CastEnchantItemOffHandAction(
    PlayerbotAI* botAI, std::string const spell) : CastSpellAction(botAI, spell) {}

bool CastEnchantItemOffHandAction::Execute(Event /*event*/)
{
    Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    return item && botAI->CastSpell(spell, bot, item);
}

bool CastEnchantItemOffHandAction::isPossible()
{
    Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    if (!item || item->GetTemplate()->SubClass == ITEM_SUBCLASS_WEAPON_MISC ||
        item->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT))
    {
        return false;
    }

    return botAI->CanCastSpell(spell, bot, item);
}

CastHealingSpellAction::CastHealingSpellAction(PlayerbotAI* botAI, std::string const spell, uint8 estAmount,
                                               HealingManaEfficiency manaEfficiency, bool isOwner)
    : CastAuraSpellAction(botAI, spell, isOwner), manaEfficiency(manaEfficiency), estAmount(estAmount)
{
    range = botAI->GetRange("heal");
}

bool CastHealingSpellAction::isUseful() { return CastAuraSpellAction::isUseful(); }

bool CastAoeHealSpellAction::isUseful() { return CastSpellAction::isUseful(); }

CastCureSpellAction::CastCureSpellAction(
    PlayerbotAI* botAI, std::string const spell) : CastSpellAction(botAI, spell)
{
    range = botAI->GetRange("heal");
}

Value<Unit*>* CurePartyMemberAction::GetTargetValue()
{
    return context->GetValue<Unit*>("party member to dispel", dispelType);
}

Value<Unit*>* BuffOnPartyAction::GetTargetValue()
{
    return context->GetValue<Unit*>("party member without aura", spell);
}

Value<Unit*>* GroupBuffOnPartyAction::GetTargetValue()
{
    return context->GetValue<Unit*>("party member without aura", MakeAuraQualifierForBuff(spell));
}

CastShootAction::CastShootAction(
    PlayerbotAI* botAI) : CastSpellAction(botAI, "shoot"), shootSpellId(0)
{
    if (Item* const pItem = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED))
    {
        spell = "shoot";

        switch (pItem->GetTemplate()->SubClass)
        {
            case ITEM_SUBCLASS_WEAPON_GUN:
                spell += " gun";
                shootSpellId = 3018;
                break;
            case ITEM_SUBCLASS_WEAPON_BOW:
                spell += " bow";
                shootSpellId = 3018;
                break;
            case ITEM_SUBCLASS_WEAPON_CROSSBOW:
                spell += " crossbow";
                shootSpellId = 3018;
                break;
            case ITEM_SUBCLASS_WEAPON_THROWN:
                spell = "throw";
                shootSpellId = 2764;
                break;
        }
    }
}

bool CastShootAction::isPossible()
{
    if (shootSpellId)
        return botAI->CanCastSpell(shootSpellId, GetTarget(), false);

    return CastSpellAction::isPossible();
}

bool CastShootAction::Execute(Event /*event*/)
{
    if (shootSpellId)
        return botAI->CastSpell(shootSpellId, GetTarget());

    return botAI->CastSpell(spell, GetTarget());
}

Value<Unit*>* CastDebuffSpellOnAttackerAction::GetTargetValue()
{
    return context->GetValue<Unit*>("attacker without aura", spell);
}

Value<Unit*>* CastDebuffSpellOnMeleeAttackerAction::GetTargetValue()
{
    return context->GetValue<Unit*>("melee attacker without aura", spell);
}

CastBuffSpellAction::CastBuffSpellAction(
    PlayerbotAI* botAI, std::string const spell, bool checkIsOwner, uint32 beforeDuration)
    : CastAuraSpellAction(botAI, spell, checkIsOwner, false, beforeDuration)
{
    range = botAI->GetRange("spell");
}

Value<Unit*>* CastSpellOnEnemyHealerAction::GetTargetValue()
{
    return context->GetValue<Unit*>("enemy healer target", spell);
}

Value<Unit*>* CastSnareSpellAction::GetTargetValue() { return context->GetValue<Unit*>("snare target", spell); }

Value<Unit*>* CastCrowdControlSpellAction::GetTargetValue() { return context->GetValue<Unit*>("cc target", getName()); }

bool CastCrowdControlSpellAction::Execute(Event /*event*/) { return botAI->CastSpell(getName(), GetTarget()); }

bool CastCrowdControlSpellAction::isPossible() { return botAI->CanCastSpell(getName(), GetTarget()); }

bool CastCrowdControlSpellAction::isUseful() { return true; }

std::string const CastProtectSpellAction::GetTargetName() { return "party member to protect"; }

bool CastProtectSpellAction::isUseful() { return GetTarget() && !botAI->HasAura(spell, GetTarget()); }

bool CastVehicleSpellAction::isPossible()
{
    uint32 spellId = AI_VALUE2(uint32, "vehicle spell id", spell);
    return botAI->CanCastVehicleSpell(spellId, GetTarget());
}

bool CastVehicleSpellAction::isUseful() { return botAI->IsInVehicle(false, true); }

bool CastVehicleSpellAction::Execute(Event /*event*/)
{
    uint32 spellId = AI_VALUE2(uint32, "vehicle spell id", spell);
    return botAI->CastVehicleSpell(spellId, GetTarget());
}

bool CastEveryManForHimselfAction::isPossible()
{
    uint32 spellId = AI_VALUE2(uint32, "spell id", spell);
    return spellId && !HasSpellOrCategoryCooldown(bot, spellId) && !ai::spell::CasterAurasBlock(bot, spellId);
}

bool CastEveryManForHimselfAction::isUseful()
{
    // v51 (PvP, not legacy): EMFH shares the medallion's rules - no break of Repentance, nor of a Cheap Shot with a full
    // Kidney Shot ready behind it.
    return !ai::pvp::ShouldHoldPvpTrinket(botAI, bot) && CastSpellAction::isUseful();
}

bool CastWillOfTheForsakenAction::isPossible()
{
    uint32 spellId = AI_VALUE2(uint32, "spell id", spell);
    return spellId && !HasSpellOrCategoryCooldown(bot, spellId) && !ai::spell::CasterAurasBlock(bot, spellId);
}

bool CastBuffUsableWhileControlledAction::isPossible()
{
    if (!bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return CastBuffSpellAction::isPossible();

    uint32 spellId = AI_VALUE2(uint32, "spell id", spell);
    return spellId && !HasSpellOrCategoryCooldown(bot, spellId) && !ai::spell::CasterAurasBlock(bot, spellId);
}

bool UseTrinketAction::Execute(Event /*event*/)
{
    Item* trinket1 = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_TRINKET1);

    if (trinket1 && UseTrinket(trinket1))
        return true;

    Item* trinket2 = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_TRINKET2);
    if (trinket2 && UseTrinket(trinket2))
        return true;

    return false;
}

bool UseTrinketAction::UseTrinket(Item* item)
{
    if (bot->CanUseItem(item) != EQUIP_ERR_OK || bot->IsNonMeleeSpellCast(true))
        return false;

    uint8 bagIndex = item->GetBagSlot();
    uint8 slot = item->GetSlot();
    uint8 cast_count = 1;
    ObjectGuid item_guid = item->GetGUID();
    uint32 glyphIndex = 0;
    uint8 castFlags = 0;
    uint32 targetFlag = TARGET_FLAG_NONE;
    uint32 spellId = 0;
    int32 itemSpellCooldown = 0;
    uint32 itemSpellCategory = 0;
    int32 itemSpellCategoryCooldown = 0;

    for (uint8 i = 0; i < MAX_ITEM_PROTO_SPELLS; ++i)
    {
        if (item->GetTemplate()->Spells[i].SpellId > 0 &&
            item->GetTemplate()->Spells[i].SpellTrigger == ITEM_SPELLTRIGGER_ON_USE)
        {
            spellId = item->GetTemplate()->Spells[i].SpellId;
            // Local fix (bench telemetry 2026-11-08): the PvP medallion (42292, shares its cooldown with
            // Every Man for Himself / Will of the Forsaken) was burned as a "boost" trinket at the arena gates
            // (476 of 513 uses in the first 15 s, none while CC'd). It is a CC breaker: only the dedicated
            // PvP-trinket / cc-break actions may use it.
            if (spellId == 42292 && !botAI->IsLegacyPvp())
                return false;
            itemSpellCooldown = item->GetTemplate()->Spells[i].SpellCooldown;
            itemSpellCategory = item->GetTemplate()->Spells[i].SpellCategory;
            itemSpellCategoryCooldown = item->GetTemplate()->Spells[i].SpellCategoryCooldown;
            uint64 const itemCooldownKey = (static_cast<uint64>(item->GetEntry()) << 32) | spellId;
            uint32 const now = getMSTime();

            if (itemSpellCooldown > 0)
            {
                auto const itemCooldownItr = trinketItemCooldownExpiries.find(itemCooldownKey);
                if (itemCooldownItr != trinketItemCooldownExpiries.end())
                {
                    if (itemCooldownItr->second > now)
                        return false;

                    trinketItemCooldownExpiries.erase(itemCooldownItr);
                }
            }

            if (itemSpellCategory && itemSpellCategoryCooldown > 0)
            {
                auto const categoryCooldownItr = trinketCategoryCooldownExpiries.find(itemSpellCategory);
                if (categoryCooldownItr != trinketCategoryCooldownExpiries.end())
                {
                    if (categoryCooldownItr->second > now)
                        return false;

                    trinketCategoryCooldownExpiries.erase(categoryCooldownItr);
                }
            }

            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
            if (!spellInfo || !spellInfo->IsPositive())
                return false;

            bool applyAura = false;
            bool restoresMana = false;
            bool improvesManaEfficiency = false;
            bool defensiveTankEffect = false;
            for (int i = 0; i < MAX_SPELL_EFFECTS; i++)
            {
                SpellEffectInfo const& effectInfo = spellInfo->Effects[i];
                if (effectInfo.Effect == SPELL_EFFECT_APPLY_AURA)
                    applyAura = true;

                restoresMana = restoresMana || IsManaRestoreEffect(effectInfo);
                improvesManaEfficiency = improvesManaEfficiency || IsManaEfficiencyEffect(effectInfo);
                defensiveTankEffect = defensiveTankEffect || IsDefensiveTankEffect(effectInfo);
            }

            if (!applyAura && !restoresMana)
                return false;

            if (restoresMana || improvesManaEfficiency)
            {
                if (!AI_VALUE2(bool, "has mana", "self target"))
                    return false;

                uint8 const manaPct = AI_VALUE2(uint8, "mana", "self target");
                if ((restoresMana && manaPct >= sPlayerbotAIConfig.MediumMana) ||
                    manaPct >= sPlayerbotAIConfig.HighMana)
                {
                    return false;
                }
            }

            if (defensiveTankEffect)
            {
                uint8 const healthPct = AI_VALUE2(uint8, "health", "self target");
                if (healthPct > sPlayerbotAIConfig.LowHealth)
                    return false;
            }

            auto const& mixedTriggerTrinketSpellIds = GetMixedTriggerTrinketSpellIds();
            // Exclude trinkets that expose the same spell as both ON_EQUIP and ON_USE across
            // item templates. Those are equip/proc effects leaking into the active-use path,
            // as seen with the error versions of Oracle Talisman of Ablution (44870) and
            // Frenzyheart Insignia of Fury (44869).
            if (mixedTriggerTrinketSpellIds.find(spellId) != mixedTriggerTrinketSpellIds.end())
                return false;

            if (!botAI->CanCastSpell(spellId, bot, false, nullptr, item))
                return false;

            break;
        }
    }

    if (!spellId)
        return false;

    WorldPacket packet(CMSG_USE_ITEM);
    packet << bagIndex << slot << cast_count << spellId << item_guid << glyphIndex << castFlags;

    targetFlag = TARGET_FLAG_NONE;
    packet << targetFlag << bot->GetPackGUID();

    // HandleUseItemOpcode can destroy the trinket on its last charge.
    uint32 const itemId = item->GetEntry();
    bot->GetSession()->HandleUseItemOpcode(packet);

    uint32 const now = getMSTime();
    uint32 const cooldownDelay = bot->GetSpellCooldownDelay(spellId);
    if (cooldownDelay > 0)
    {
        if (itemSpellCooldown > 0)
        {
            uint64 const itemCooldownKey = (static_cast<uint64>(itemId) << 32) | spellId;
            trinketItemCooldownExpiries[itemCooldownKey] = now + static_cast<uint32>(itemSpellCooldown);
        }

        if (itemSpellCategory && itemSpellCategoryCooldown > 0)
        {
            trinketCategoryCooldownExpiries[itemSpellCategory] = now + static_cast<uint32>(itemSpellCategoryCooldown);
        }
    }

    return true;
}

Value<Unit*>* BuffOnMainTankAction::GetTargetValue() { return context->GetValue<Unit*>("main tank", spell); }

bool CastDebuffSpellAction::isUseful()
{
    Unit* target = GetTarget();
    if (!target || !target->IsAlive() || !target->IsInWorld())
        return false;

    // PvP: no lifetime gate on players (see DebuffTrigger::IsActive).
    if (target->IsPlayer() && !botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot))
        return CastAuraSpellAction::isUseful();

    return CastAuraSpellAction::isUseful() &&
           (target->GetHealth() / AI_VALUE(float, "estimated group dps")) >= needLifeTime;
}

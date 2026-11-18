/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ShamanActions.h"
#include "Action.h"
#include "AttackersValue.h"
#include "CellImpl.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "PlayerbotAI.h"
#include "PvpBurst.h"
#include "Playerbots.h"
#include "ShamanTriggers.h"
#include "TotemsShamanStrategy.h"
#include <list>

namespace
{
constexpr float STONECLAW_MELEE_RANGE = 8.0f;
constexpr float THUNDERSTORM_MELEE_RANGE = 10.0f;  // Thunderstorm radius
}  // namespace

bool CastTotemAction::isUseful()
{
    return CastBuffSpellAction::isUseful()
        && !AI_VALUE2(bool, "has totem", name)
        && !botAI->HasAura(buff, bot);
}

bool CastMagmaTotemAction::isUseful() {
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !bot->IsWithinMeleeRange(target))
        return false;

    return CastTotemAction::isUseful() && !AI_VALUE2(bool, "has totem", name);
}

bool CastFireNovaAction::isUseful() {
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    Creature* fireTotem = bot->GetMap()->GetCreature(bot->m_SummonSlot[1]);
    if (!fireTotem)
        return false;

    if (target->GetDistance(fireTotem) > 8.0f)
        return false;

    return CastMeleeSpellAction::isUseful();
}

bool CastCleansingTotemAction::isUseful()
{
    return CastTotemAction::isUseful() && !AI_VALUE2(bool, "has totem", "mana tide totem");
}

// Will only cast Stoneclaw Totem if low on health and not in a group; v47: in PvP (not legacy) also in a group while
// an enemy melee player is on the shaman (it soaks hits and, glyphed, shields the shaman).
bool CastStoneclawTotemAction::isUseful()
{
    if (!bot->GetGroup())
        return true;

    return !botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot) && CastTotemAction::isUseful() &&
           ai::pvp::FindEnemyPlayerOnBot(bot, STONECLAW_MELEE_RANGE) != nullptr;
}

bool CastThunderstormAction::isUseful()
{
    if (!CastSpellAction::isUseful())
        return false;

    // v47 PvP (not legacy): only to knock back an enemy melee player within 10 yd, never for mana.
    if (!botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot))
        return ai::pvp::FindEnemyMeleePlayerNear(bot, AI_VALUE(GuidVector, "nearest enemy players"),
                                                 THUNDERSTORM_MELEE_RANGE) != nullptr;

    if (!IsBlocked(bot, SPELL_GLYPH_OF_THUNDERSTORM))
        return true;

    uint32 const spellId = AI_VALUE2(uint32, "spell id", spell);
    if (!spellId || bot->HasSpellCooldown(spellId))
        return false;

    // With nothing in the 10 yard blast there is nothing to knock away, and the spell still gives its mana back.
    constexpr float blastRadius = 10.0f;
    std::list<Unit*> units;
    Acore::AnyUnfriendlyUnitInObjectRangeCheck check(bot, bot, blastRadius);
    Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(bot, units, check);
    Cell::VisitObjects(bot, searcher, blastRadius);
    for (Unit* unit : units)
    {
        if (AttackersValue::IsPossibleTarget(unit, bot, blastRadius))
            return false;
    }
    return true;
}

// Will only cast Lava Burst if Flame Shock is on the target
bool CastLavaBurstAction::isUseful()
{
    Unit* target = GetTarget();
    if (!target)
        return false;

    static const uint32 FLAME_SHOCK_SPELL_IDS[] =
        {8050, 8052, 8053, 10447, 10448, 29228, 25457, 49232, 49233};

    ObjectGuid botGuid = bot->GetGUID();
    for (uint32 spellId : FLAME_SHOCK_SPELL_IDS)
    {
        if (target->HasAura(spellId, botGuid))
            return true;
    }

    return false;
}

// Logic for making a guardian (spirit wolf) use a spell (spirit walk)
// There is no existing code for guardians casting spells in the AC/Playerbots repo.
bool CastSpiritWalkAction::Execute(Event /*event*/)
{
    constexpr uint32 SPIRIT_WOLF = 29264;
    constexpr uint32 SPIRIT_WALK_SPELL = 58875;

    for (Unit* unit : bot->m_Controlled)
    {
        if (unit->GetEntry() == SPIRIT_WOLF && unit->HasSpell(SPIRIT_WALK_SPELL))
        {
            unit->CastSpell(unit, SPIRIT_WALK_SPELL, false);
            return true;
        }
    }

    return false;
}

// Set Strategy Assigned Totems (Actions) - First, it checks
// the highest-rank spell the bot knows for each totem type,
// then adds it to the Call of the Elements bar.
bool SetTotemAction::Execute(Event /*event*/)
{
    uint32 totemSpell = 0;
    for (size_t i = 0; i < totemSpellIdsCount; ++i)
    {
        if (bot->HasSpell(totemSpellIds[i]))
        {
            totemSpell = totemSpellIds[i];
            break;
        }
    }

    if (!totemSpell)
        return false;

    if (ActionButton const* button = bot->GetActionButton(actionButtonId);
        button && button->GetType() == ACTION_BUTTON_SPELL &&
        button->GetAction() == totemSpell)
    {
        return false;
    }

    bot->addActionButton(actionButtonId, totemSpell, ACTION_BUTTON_SPELL);
    return true;
}

Unit* CastEarthShieldOnPvpTargetAction::GetTarget() { return FindPvpEarthShieldTarget(botAI); }

bool CastEarthShieldOnPvpTargetAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

Unit* CastPurgeOnPvpTargetAction::GetTarget() { return FindPvpPurgeTarget(botAI, &memory, nullptr); }

bool CastPurgeOnPvpTargetAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

bool CastPurgeOnPvpTargetAction::Execute(Event event)
{
    uint32 buffSpellId = 0;
    Unit* target = FindPvpPurgeTarget(botAI, &memory, &buffSpellId);
    if (!CastSpellAction::Execute(event))
        return false;

    memory.Note(target, buffSpellId);
    return true;
}

namespace
{
// v54: PvP (not legacy) against an enemy player - the generic "purge" goes through the offensive dispel rules.
bool IsPvpPurge(PlayerbotAI* botAI, Unit* target)
{
    return target && target->IsPlayer() && !botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(botAI->GetBot());
}
}  // namespace

bool CastPurgeAction::isUseful()
{
    if (!CastSpellAction::isUseful())
        return false;

    Unit* target = GetTarget();
    if (!IsPvpPurge(botAI, target))
        return true;

    return !ai::pvp::OffensiveDispelHeld(botAI) && ai::pvp::FindOffensiveDispelBuff(botAI, target, "purge", &memory);
}

bool CastPurgeAction::Execute(Event event)
{
    Unit* target = GetTarget();
    Aura* buff = IsPvpPurge(botAI, target) ? ai::pvp::FindOffensiveDispelBuff(botAI, target, "purge", &memory) : nullptr;
    uint32 const buffSpellId = buff ? buff->GetId() : 0;  // the aura may be gone once the cast lands
    if (!CastSpellAction::Execute(event))
        return false;

    if (buffSpellId)
        memory.Note(target, buffSpellId);
    return true;
}

Unit* CastFrostShockOnPvpMeleeAction::GetTarget() { return FindPvpFrostShockTarget(botAI); }

bool CastFrostShockOnPvpMeleeAction::isUseful() { return GetTarget() && CastSpellAction::isUseful(); }

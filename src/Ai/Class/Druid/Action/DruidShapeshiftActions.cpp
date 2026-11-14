/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DruidShapeshiftActions.h"
#include "Playerbots.h"
#include "PvpUtils.h"

bool CastBearFormAction::isUseful()
{
    return CastBuffSpellAction::isUseful() && !botAI->HasAura("dire bear form", GetTarget());
}

bool CastBearFormAction::isPossible()
{
    return CastBuffSpellAction::isPossible() && !botAI->HasAura("dire bear form", GetTarget());
}

std::vector<NextAction> CastDireBearFormAction::getAlternatives()
{
    return NextAction::merge({NextAction("bear form")}, CastSpellAction::getAlternatives());
}

bool CastTravelFormAction::isUseful()
{
    bool firstmount = bot->GetLevel() >= 20;

    // useful if no mount or with wsg flag
    return !bot->IsMounted() && (!firstmount || (bot->HasAura(23333) || bot->HasAura(23335) || bot->HasAura(34976))) &&
           !botAI->HasAura("dash", bot);
}

bool CastCasterFormAction::Execute(Event /*event*/)
{
    botAI->RemoveShapeshift();
    return true;
}

bool CastCasterFormAction::isUseful()
{
    return botAI->HasAnyAuraOf(GetTarget(), "dire bear form", "bear form", "cat form", "travel form", "aquatic form",
                               "flight form", "swift flight form", "moonkin form", nullptr) &&
           AI_VALUE2(uint8, "mana", "self target") > sPlayerbotAIConfig.MediumHealth;
}

bool CastCancelDruidAction::Execute(Event /*event*/)
{
    botAI->RemoveAura(auraName);
    return true;
}

bool CastCancelDruidAction::isUseful() { return bot->HasAura(auraId); }

bool CastTreeFormAction::isUseful()
{
    constexpr uint32 SPELL_TREE_OF_LIFE = 33891;
    // Solo PvP (not legacy, no group member near): the druid heals only itself and must also do damage - Tree of Life
    // forbids Wrath / Moonfire, so it was shifted on for a heal and cancelled for the next Wrath (bench Resto druid
    // duels: Tree of Life + cancel ~12 times a duel, a global cooldown each). Heals work in caster form.
    if (!botAI->IsLegacyPvp() && ai::pvp::IsInPvpCombat(bot) &&
        botAI->GetNearGroupMemberCount(sPlayerbotAIConfig.SightDistance) <= 1)
        return false;
    return GetTarget() && CastSpellAction::isUseful() && !bot->HasAura(SPELL_TREE_OF_LIFE);
}

bool CastPowershiftCatAction::isPossible()
{
    uint32 catFormId = AI_VALUE2(uint32, "spell id", "cat form");
    SpellInfo const* catForm = catFormId ? sSpellMgr->GetSpellInfo(catFormId) : nullptr;
    // Never leave the form when the shift back would wait on the global cooldown.
    return catForm && !bot->HasSpellCooldown(catFormId) && !bot->GetGlobalCooldownMgr().HasGlobalCooldown(catForm);
}

bool CastPowershiftCatAction::Execute(Event /*event*/)
{
    botAI->RemoveShapeshift();
    return botAI->CastSpell("cat form", bot);
}

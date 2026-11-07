/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Aq40Actions.h"

#include "Aq40ViscidusHelpers.h"
#include "Playerbots.h"

using namespace TempleOfAhnQirajHelpers;

bool Aq40ViscidusAvoidToxinAction::Execute(Event /*event*/)
{
    Unit* slime = GetViscidusToxinNearBot(bot);
    if (!slime || !botAI->CanMove())
        return false;

    return FleePosition(slime->GetPosition(), VISCIDUS_TOXIN_RADIUS + 1.0f);
}

bool Aq40ViscidusFrostAction::Execute(Event /*event*/)
{
    Creature* viscidus = FindViscidus(bot, botAI);
    if (!viscidus)
        return false;

    std::string const spell = PickViscidusFrostSpell(bot, botAI, viscidus);
    if (spell.empty())
        return false;

    return botAI->CastSpell(spell, viscidus);
}

bool Aq40ViscidusShatterAction::Execute(Event /*event*/)
{
    Creature* viscidus = FindViscidus(bot, botAI);
    if (!viscidus)
        return false;

    // Casting stalls the swing timer and wand/Auto Shot hits do not count: drop all of it.
    if (bot->IsNonMeleeSpellCast(false, false, false) || bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL))
        bot->InterruptNonMeleeSpells(true);

    if (!bot->IsWithinMeleeRange(viscidus))
    {
        // Select him first so the walk-in is not undone by a target change.
        context->GetValue<Unit*>("current target")->Set(viscidus);
        bot->SetSelection(viscidus->GetGUID());
        return ReachCombatTo(viscidus, sPlayerbotAIConfig.MeleeDistance);
    }

    // In range: Attack() picks melee mode because IsWithinMeleeRange() holds, even for casters.
    if (bot->GetVictim() == viscidus && bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
        return false;

    if (bot->GetVictim() == viscidus)
    {
        // Same target, ranged mode: restart as a melee attack.
        bot->AttackStop();
    }
    return Attack(viscidus);
}

bool Aq40ViscidusKillGlobsAction::Execute(Event /*event*/)
{
    Unit* glob = GetViscidusGlobTarget(bot, botAI);
    return glob && Attack(glob);
}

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

    return FleePosition(slime->GetPosition(), VISCIDUS_TOXIN_RADIUS + 2.0f);
}

bool Aq40ViscidusFrostAction::Execute(Event /*event*/)
{
    Creature* viscidus = FindViscidus(bot, botAI);
    if (!viscidus)
        return false;

    ViscidusFrostPick const pick = PickViscidusFrostSpell(bot, botAI, viscidus);
    if (!pick.spellId)
    {
        // Known frost spell out of range (e.g. a resto shaman parked 60y away with a 20y Frost Shock).
        if (pick.wantRange <= 0.0f || !botAI->CanMove())
            return false;
        bool const moved = MoveNear(viscidus, pick.wantRange, MovementPriority::MOVEMENT_COMBAT);
        ViscidusDiagMove(bot, "frost walk-in", viscidus, moved);
        return moved;
    }

    bool const ok = pick.ground
        ? botAI->CastSpell(pick.spellId, viscidus->GetPositionX(), viscidus->GetPositionY(), viscidus->GetPositionZ())
        : botAI->CastSpell(pick.spellId, viscidus);
    ViscidusDiagFrostCast(bot, pick, ok);
    return ok;
}

bool Aq40ViscidusShatterAction::Execute(Event /*event*/)
{
    Creature* viscidus = FindViscidus(bot, botAI);
    if (!viscidus)
        return false;

    bool const frozen = GetViscidusPhase(bot, botAI) == ViscidusPhase::FROZEN;
    char const* what = frozen ? "shatter" : "prestage";

    // Frozen: casting stalls the swing timer and wand/Auto Shot hits do not count - drop all of it.
    if (frozen && (bot->IsNonMeleeSpellCast(false, false, false) || bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL)))
        bot->InterruptNonMeleeSpells(true);

    context->GetValue<Unit*>("current target")->Set(viscidus);
    bot->SetSelection(viscidus->GetGUID());

    if (!bot->IsWithinMeleeRange(viscidus))
    {
        // A chase, not a one-shot MoveTo: ReachCombatTo/MoveTo refused most walk-ins in the first bench run
        // (duplicate-move / last-movement-priority guards), and the window is only 15 s.
        bool const moved = ChaseTo(viscidus, 0.0f);
        ViscidusDiagMove(bot, what, viscidus, moved);
        return moved;
    }

    // In range: Attack() picks melee mode because IsWithinMeleeRange() holds, even for casters.
    if (bot->GetVictim() == viscidus && bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
        return false;

    if (bot->GetVictim() == viscidus)
        bot->AttackStop();  // same target, ranged mode: restart as a melee attack

    bool ok = Attack(viscidus);
    if (!ok && bot->GetVictim() != viscidus)
        ok = bot->Attack(viscidus, true);
    ViscidusDiagMove(bot, frozen ? "shatter swing" : "prestage swing", viscidus, ok);
    return ok;
}

bool Aq40ViscidusKillGlobsAction::Execute(Event /*event*/)
{
    Unit* glob = GetViscidusGlobTarget(bot, botAI);
    bool const ok = glob && Attack(glob);
    ViscidusDiagGlob(bot, glob, ok);
    return ok;
}

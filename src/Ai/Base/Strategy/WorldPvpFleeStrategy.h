/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_WORLDPVPFLEESTRATEGY_H
#define PLAYERBOTS_WORLDPVPFLEESTRATEGY_H

#include "Action.h"
#include "CharmInfo.h"
#include "MovementActions.h"
#include "ObjectAccessor.h"
#include "Pet.h"
#include "PetDefines.h"
#include "Strategy.h"
#include "Trigger.h"
#include "WorldPvpOdds.h"

// Local change (owner request 2026-11-09): a free random bot badly outnumbered by enemy players in the open world
// disengages and runs (decision and stop rules: ai::pvp::worldodds::UpdateFlee in WorldPvpOdds.h). Added to the
// combat and non-combat engines of random bots outside battlegrounds (AiFactory); the trigger re-checks every
// exclusion (real-player group, war-band, BG / arena, duel) at run time.

// The bot decided to flee and has not got away yet. Cached: re-evaluated at most every FLEE_EVAL_MS.
class WorldPvpOutnumberedTrigger : public Trigger
{
public:
    WorldPvpOutnumberedTrigger(PlayerbotAI* botAI) : Trigger(botAI, "world pvp outnumbered") {}

    bool IsActive() override { return ai::pvp::worldodds::UpdateFlee(botAI, bot); }
};

// One class escape per second while fleeing (Vanish / Sprint, Ice Block / Frost Nova / Blink (melee or rooted),
// Feign Death / Disengage, Divine Shield / Hand of Freedom, Travel Form, Ghost Wolf, Psychic Scream, Howl of Terror /
// Death Coil, Intimidating Shout, Escape Artist), and the mount once out of combat with nobody close.
class WorldPvpEscapeAction : public Action
{
public:
    WorldPvpEscapeAction(PlayerbotAI* botAI) : Action(botAI, "world pvp escape") {}

    static constexpr uint32 ESCAPE_INTERVAL_MS = 1000;
    static constexpr uint32 SPELL_ICE_BLOCK = 45438;

    bool isUseful() override
    {
        ai::pvp::worldodds::FleeState const& state = ai::pvp::worldodds::StateOf(bot);
        return ai::pvp::worldodds::Cfg().fleeUseEscapes && state.active &&
               ai::pvp::worldodds::NowMs() >= state.nextEscapeMs && !bot->HasAura(SPELL_ICE_BLOCK);
    }

    bool Execute(Event /*event*/) override
    {
        using namespace ai::pvp::worldodds;
        FleeState& state = StateOf(bot);
        state.nextEscapeMs = NowMs() + ESCAPE_INTERVAL_MS;

        Unit* enemy = state.nearest ? ObjectAccessor::GetUnit(*bot, state.nearest) : nullptr;
        if (enemy && !enemy->IsInMap(bot))
            enemy = nullptr;
        float const health = bot->GetHealthPct();
        bool const combat = bot->IsInCombat();
        bool const melee = enemy && state.nearestDistance <= FLEE_CLOSE_RANGE;
        bool const crowd = state.closeEnemies >= 2;
        bool const slowed = bot->HasRootAura() || bot->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED);

        if (slowed && Cast("escape artist", bot))
            return true;

        switch (bot->getClass())
        {
            case CLASS_ROGUE:
                if (combat && health < 60.0f && Cast("vanish", bot))
                    return true;
                if (Cast("sprint", bot))
                    return true;
                break;
            case CLASS_MAGE:
                if (combat && health < 25.0f && Cast("ice block", bot))
                    return true;
                if (melee && Cast("frost nova", bot))
                    return true;
                // Blink only breaks a melee's reach or a root / snare (2026-11-16: it went out at 15 yd from any
                // enemy - a caster too - and the mage ran instead of fighting)
                if (enemy && (melee || (slowed && state.nearestDistance < 15.0f)))
                {
                    bot->SetFacingTo(enemy->GetAngle(bot));  // Blink goes the way the bot faces: away
                    if (Cast("blink", bot))
                        return true;
                }
                break;
            case CLASS_HUNTER:
                if (combat && health < 50.0f && Cast("feign death", bot))
                    return true;
                if (combat && melee)
                {
                    bot->SetFacingToObject(enemy);  // Disengage leaps backwards: away from the melee
                    if (Cast("disengage", bot))
                        return true;
                }
                break;
            case CLASS_PALADIN:
                if (combat && health < 40.0f && Cast("divine shield", bot))
                    return true;
                if (slowed && Cast("hand of freedom", bot))
                    return true;
                break;
            case CLASS_DRUID:
                if (bot->IsOutdoors() && bot->GetShapeshiftForm() != FORM_TRAVEL && Cast("travel form", bot))
                    return true;
                break;
            case CLASS_SHAMAN:
                // A cast without the talent: only with nobody on the bot.
                if (state.nearestDistance > 10.0f && bot->GetShapeshiftForm() != FORM_GHOSTWOLF &&
                    Cast("ghost wolf", bot))
                    return true;
                break;
            case CLASS_PRIEST:
                if (crowd && Cast("psychic scream", bot))
                    return true;
                break;
            case CLASS_WARLOCK:
                if (crowd && Cast("howl of terror", bot))
                    return true;
                if (melee && Cast("death coil", enemy))
                    return true;
                break;
            case CLASS_WARRIOR:
                if (crowd && Cast("intimidating shout", enemy))
                    return true;
                break;
            default:
                break;
        }

        if (Cfg().fleeMount && !combat && !bot->IsMounted() && bot->IsOutdoors() &&
            state.nearestDistance > FLEE_MOUNT_CLEARANCE)
        {
            context->GetValue<Unit*>("current target")->Set(nullptr);
            return botAI->DoSpecificAction("check mount state", Event(), true);
        }

        return false;
    }

private:
    bool Cast(std::string const& spell, Unit* target)
    {
        return target && botAI->CanCastSpell(spell, target) && botAI->CastSpell(spell, target);
    }
};

// Runs: drops the target (and calls the pet back), then validated retreat steps away from the nearest enemy player,
// round the others, towards a friendly guard when that is away from them. Holds the bot (returns true) between
// steps; gives the tick away while rooted / stunned / in Ice Block, so the bot can still act.
class WorldPvpFleeAction : public MovementAction
{
public:
    WorldPvpFleeAction(PlayerbotAI* botAI) : MovementAction(botAI, "world pvp flee") {}

    static constexpr float GUARD_MAX_ANGLE = 1.75f;  // ~100 degrees off straight-away

    bool isUseful() override { return ai::pvp::worldodds::StateOf(bot).active; }

    bool Execute(Event /*event*/) override
    {
        using namespace ai::pvp::worldodds;
        FleeState& state = StateOf(bot);
        uint64 const now = NowMs();

        if (bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || bot->HasRootAura() ||
            bot->HasAura(WorldPvpEscapeAction::SPELL_ICE_BLOCK))
        {
            state.targetDropped = false;  // it may fight back meanwhile: drop again before the next step
            return false;
        }
        if (bot->IsNonMeleeSpellCast(false, false, true))
            return true;  // an escape or the mount is being cast: keep the bot

        if (!state.targetDropped)
            DropTarget(state);

        Unit* enemy = state.nearest ? ObjectAccessor::GetUnit(*bot, state.nearest) : nullptr;
        if (!enemy || !enemy->IsInMap(bot))
            return false;

        if (bot->isMoving() && now < state.nextStepMs)
            return true;

        PvpStepOptions options;
        options.step = FLEE_STEP;
        options.preferLosBreak = true;
        options.avoidEnemies = true;
        if (Creature* guard = state.guard ? ObjectAccessor::GetCreature(*bot, state.guard) : nullptr)
        {
            float diff = std::fabs(Position::NormalizeOrientation(bot->GetAngle(guard) - enemy->GetAngle(bot)));
            if (diff > static_cast<float>(M_PI))
                diff = 2.0f * static_cast<float>(M_PI) - diff;
            if (diff < GUARD_MAX_ANGLE)
                options.preferNear = guard;
        }

        if (PvpRetreatStep(enemy, options))
        {
            state.fails = 0;
            float const speed = std::max(bot->GetSpeed(MOVE_RUN), 1.0f);
            state.nextStepMs = now + uint64(FLEE_STEP / speed * 700.0f);
            return true;
        }

        ++state.fails;  // FLEE_CORNERED_FAILS in a row: UpdateFlee ends the flight and the bot fights
        return false;
    }

private:
    void DropTarget(ai::pvp::worldodds::FleeState& state)
    {
        state.targetDropped = true;
        bot->AttackStop();
        if (bot->IsNonMeleeSpellCast(false, false, true))
            bot->InterruptNonMeleeSpells(false);
        context->GetValue<Unit*>("current target")->Set(nullptr);
        bot->SetTarget(ObjectGuid::Empty);
        if (Pet* pet = bot->GetPet())
        {
            pet->AttackStop();
            if (CharmInfo* charm = pet->GetCharmInfo())
            {
                charm->SetCommandState(COMMAND_FOLLOW);
                charm->SetIsCommandAttack(false);
            }
            pet->GetMotionMaster()->MoveFollow(bot, PET_FOLLOW_DIST, pet->GetFollowAngle());
        }
    }
};

class WorldPvpFleeStrategy : public Strategy
{
public:
    WorldPvpFleeStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    std::string const getName() override { return "world pvp flee"; }

    void InitTriggers(std::vector<TriggerNode*>& triggers) override
    {
        triggers.push_back(
            new TriggerNode("world pvp outnumbered", {NextAction("world pvp escape", ACTION_EMERGENCY + 6),
                                                      NextAction("world pvp flee", ACTION_EMERGENCY + 5)}));
    }
};

#endif

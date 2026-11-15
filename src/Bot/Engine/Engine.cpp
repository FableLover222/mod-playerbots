/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Engine.h"
#include "Action.h"
#include "Event.h"
#include "Map.h"
#include "PerfMonitor.h"
#include "Playerbots.h"
#include "Queue.h"
#include "Strategy.h"
#include "Timer.h"
#include "AiFactory.h"
#include "Config.h"
#include "Tokenize.h"

#include <cstdio>
#include <mutex>
#include <unordered_set>

namespace
{
// Local A/B bench (PlayerbotAI::IsLegacyPvp): trigger and action registry names added after build v22 (playerbots
// 329c5db7, PvP class rounds 06d204b4 / d799c21a / 73189614 / 58d8ebb2 and later). A legacy bot treats these triggers
// as never firing and these actions as useless, i.e. the trigger nodes the v22 strategies did not have do nothing.
// Changes inside pre-v22 triggers/actions are gated in place (grep IsLegacyPvp). "ret avenging wrath" is not listed:
// it replaced the v22 "avenging wrath" node and falls back to it for legacy bots.
std::unordered_set<std::string> const& PostV22Triggers()
{
    static std::unordered_set<std::string> const names = {
        "anti magic zone on party",
        "art of war heal",
        "chains of ice kill target",
        "cleanse cc on party",
        "dispel magic cc on party",
        "remove curse cc on party",
        "curse of exhaustion on melee",
        "deathchill kill window",
        "divine favor emergency",
        "holy shock pvp",
        "hungering cold pvp",
        "hunter kite melee",
        "hunter pvp melee",
        "killing machine proc",
        "mage kite melee",
        "pvp aimed shot",
        "pvp ambush",
        "pvp arcane presence of mind",
        "pvp art of war exorcism",
        "pvp barkskin",
        "pvp berserk fear",
        "pvp cloak of shadows",
        "pvp curse of tongues",
        "pvp death coil kited",
        "pvp death grip interrupt",
        "pvp decoy target",
        "pvp desperate prayer",
        "pvp destro corruption",
        "pvp disarm",
        "pvp disarm burst",
        "pvp dismantle",
        "pvp dispersion controlled",
        "pvp drain life",
        "pvp drain life filler",
        "pvp earth shield",
        "pvp earthbind totem",
        "pvp enemy totem",
        "pvp evasion",
        "pvp faerie fire stealther",
        "pvp fear ward",
        "pvp feign death",
        "pvp fear healer",
        "pvp polymorph",
        "pvp presence of mind polymorph",
        "pvp instant polymorph",
        "pvp hex",
        "pvp resto hex",
        "pvp wyvern sting",
        "pvp freezing arrow on stung",
        "pvp frost trap melee",
        "pvp snake trap melee",
        "pvp disengage over trap",
        "pvp critical disengage",
        "pvp blind healer",
        "pvp blind peel",
        "pvp sap",
        "pvp stoneform burst",
        "pvp feign death stand up",
        "pvp deterrence",
        "pvp readiness",
        "pvp hunter pet target",
        "pvp pet control on melee",
        "pvp scatter shot on melee",
        "pvp freezing arrow on healer",
        "pvp ghoul target",
        "pvp frost shock",
        "pvp gouge",
        "pvp grounding totem",
        "pvp healing potion",
        "pvp hammer of justice peel",
        "pvp hammer of wrath",
        "pvp hunter melee closing",
        "pvp hamstring",
        "pvp hemorrhage",
        "pvp caster kite",
        "pvp berserker rage",
        "pvp bloodrage",
        "pvp ice barrier",
        "pvp ice lance frozen",
        "pvp inner focus emergency",
        "pvp intercept",
        "pvp intercept gap closer",
        "pvp intimidating shout low health",
        "pvp intimidating shout peel",
        "pvp kidney shot",
        "pvp lay on hands",
        "pvp lifebloom",
        "pvp maelstrom heal",
        "pvp mass dispel immunity",
        "pvp master's call",
        "pvp melee on mage",
        "pvp mind freeze",
        "pvp offensive dispel",
        "pvp opener",
        "pvp overpower",
        "pvp piercing howl",
        "pvp pounce",
        "pvp power infusion",
        "pvp powershift",
        "pvp premeditation",
        "pvp preparation",
        "pvp psychic horror",
        "pvp psychic scream",
        "pvp pummel",
        "pvp pummel on enemy healer",
        "pvp purge",
        "pvp roots melee",
        "pvp rupture",
        "pvp scare beast",
        "pvp scourge strike",
        "pvp shadow dance",
        "pvp shadowstep",
        "pvp shamanistic rage",
        "pvp shield pressured member",
        "pvp slow chaser",
        "pvp soul link",
        "pvp rend",
        "pvp rear orbit",
        "pvp retaliation",
        "pvp spell reflection",
        "pvp stoneform",
        "pvp tremor totem",
        "pvp vanish",
        "pvp viper sting",
        "pvp warlock armor",
        "pvp warlock pet dead",
        "repentance on enemy healer pvp",
        "sacred shield on self",
        "scatter freezing arrow",
        "seal of righteousness pvp",
        "warlock fear melee",
        "warlock kite melee",
        "warlock melee pressure",
        // caster comp fixes (5v5 telemetry)
        "pvp cure poison",
        "pvp cyclone",
        "pvp healer enemy too close",
        "pvp healer purge",
        "pvp mana tide",
        "pvp melee closing",
        "pvp party member cure poison",
        "pvp shaman focused",
        "pvp shaman focused swiftness",
        "pvp shaman self earth shield",
        // v47 Icy Veins audit
        "pvp curse of the elements",
        "pvp elemental frost shock follow-up",
        "pvp elemental self heal",
        "pvp fade snare",
        "pvp healer lockout psychic horror",
        "pvp healer lockout silence",
        "pvp healer lockout silencing shot",
        "pvp ice armor",
        "pvp shadow emergency heal",
        "pvp shadow word death cc break",
        // v48 hunter / Disc audit
        "hunter pet growl off",
        "pvp chimera shot",
        "pvp disc flash heal",
        // v49 hunter guides audit
        "pvp flare",
        "pvp readiness burst",
        // v51 hunter video tactics
        "pvp silencing shot key cast",
        "pvp readiness silence",
        "pvp readiness retrap",
        "pvp deterrence preempt",
        "pvp snake trap execute",
        "pvp tranquilizing shot freedom",
        "pvp roar of sacrifice",
        "pvp hunter pet recall",
        "pvp hunter pet release",
        // v52 hunter movement / healer peel / Disc fixes
        "pvp hunter peel healer",
        "pvp freezing arrow on healer melee",
        "pvp hunter hold fire",
        "pvp pain suppression self",
        // v54 Disc under melee pressure, Inner Fire in combat
        "pvp disc self pressure",
        "inner fire combat",
        // v55 hunter guides (Nibbai / Jess)
        "pvp scorpid disarm",
        "pvp chimera disarm",
        "pvp deterrence cancel silence",
        "pvp silencing shot dk",
        "pvp roar of recovery",
        "pvp viper between fights",
        // v61 hunter melee contact (no backpedal from a full-speed melee)
        "pvp hunter melee contact",
    };
    return names;
}

std::unordered_set<std::string> const& PostV22Actions()
{
    static std::unordered_set<std::string> const names = {
        "anti magic zone on party",
        "attack enemy totem",
        "berserk break fear",
        "fear on pvp healer",
        "unstable affliction on pvp fear",
        "polymorph on pvp cc",
        "hex on pvp cc",
        "hex on pvp cc resto",
        "wyvern sting on pvp cc",
        "freezing arrow on stung",
        "frost trap at feet",
        "snake trap at feet",
        "disengage over trap",
        "critical disengage",
        "blind on pvp healer",
        "blind on pvp peel",
        "sap on pvp target",
        "cleanse cc on party",
        "concussive shot on melee",
        "scatter shot on melee",
        "freezing arrow on healer",
        "hunter pet attack pvp",
        "pet control on melee",
        "feign death stand up",
        "ghoul attack pvp",
        "dispel magic cc on party",
        "curse of exhaustion on melee",
        "curse of tongues on pvp caster",
        "death coil on melee",
        "death grip interrupt",
        "deathchill burst",
        "disengage from melee",
        "dismantle",
        "dispel magic on enemy",
        "remove curse cc on party",
        "earth shield on pvp target",
        "entangling roots on pvp melee",
        "fear on melee",
        "fear ward",
        "freezing arrow on scattered",
        "frost nova peel",
        "frost shock on pvp melee",
        "gouge on pvp target",
        "hammer of justice on pvp peel",
        "hemorrhage",
        "hunter kite",
        "intimidating shout on peel",
        "lay on hands on pvp target",
        "lifebloom on pvp focus",
        "mage kite",
        "mass dispel on immune",
        "master's call",
        "power infusion on pvp partner",
        "power word: shield on pressured",
        "powershift cat",
        "premeditation",
        "preparation",
        "psychic horror on melee",
        "psychic scream peel",
        "purge on pvp target",
        "pvp disarm",
        "pvp disarm burst",
        "pvp hamstring",
        "pvp healing potion",
        "pvp intercept",
        "pvp caster kite",
        "pvp intimidating shout self",
        "pvp piercing howl",
        "pvp pummel",
        "pvp rend",
        "pvp rear orbit",
        "pvp pummel on enemy healer",
        "pvp retarget decoy",
        "pvp summon pet",
        "sacred shield on self",
        "scare beast on feral",
        "shadow dance",
        "shadowstep",
        "slow on pvp chaser",
        "viper sting on healer",
        "warlock kite",
        "wing clip on melee",
        // caster comp fixes (5v5 telemetry)
        "cyclone on pvp target",
        "death coil on closing melee",
        "earthbind totem on closing melee",
        "entangling roots on closing melee",
        "frost nova on closing melee",
        "frost shock on closing melee",
        "hammer of justice on closing melee",
        "howl of terror on closing melee",
        "psychic horror on closing melee",
        "psychic scream on closing melee",
        "typhoon on closing melee",
        // v47 Icy Veins audit
        "fade snare",
        "flash heal on pvp critical",
        "frost shock on target",
        "psychic horror on pvp lockout healer",
        "shadow word: death cc break",
        "silence on pvp lockout healer",
        "silencing shot on pvp lockout healer",
        // v48 hunter / Disc audit
        "hunter pet growl off",
        // v49 hunter guides audit
        "flare on stealth",
        // v51 hunter video tactics
        "silencing shot on key cast",
        "deterrence preempt",
        "snake trap execute",
        "tranquilizing shot on freedom",
        "roar of sacrifice on member",
        "hunter pet recall",
        "hunter pet release",
        // v52 hunter movement / healer peel / Disc fixes
        "freezing arrow on healer melee",
        "pvp hunter hold fire",
        "pvp disc flash heal",
        // v54 healer survival under melee pressure
        "pvp disc self shield",
        "pvp disc self penance",
        "pvp disc self mending",
        "pvp disc self renew",
        // v55 hunter guides (Nibbai / Jess)
        "scorpid sting on disarm",
        "chimera shot on disarm",
        "cancel deterrence",
        "roar of recovery",
        // v61 hunter melee contact
        "hunter melee contact",
        "mongoose bite on melee",
        "raptor strike on melee",
    };
    return names;
}

bool LegacyBlocksAction(PlayerbotAI* botAI, std::string const& name)
{
    return botAI && botAI->IsLegacyPvp() && PostV22Actions().count(name);
}
}  // namespace

Engine::Engine(PlayerbotAI* botAI, AiObjectContext* factory) : PlayerbotAIAware(botAI), aiObjectContext(factory)
{
    lastRelevance = 0.0f;
    testMode = false;
}

bool ActionExecutionListeners::Before(Action* action, Event event)
{
    bool result = true;
    for (std::list<ActionExecutionListener*>::iterator i = listeners.begin(); i != listeners.end(); i++)
    {
        result &= (*i)->Before(action, event);
    }

    return result;
}

void ActionExecutionListeners::After(Action* action, bool executed, Event event)
{
    for (std::list<ActionExecutionListener*>::iterator i = listeners.begin(); i != listeners.end(); i++)
    {
        (*i)->After(action, executed, event);
    }
}

bool ActionExecutionListeners::OverrideResult(Action* action, bool executed, Event event)
{
    bool result = executed;
    for (std::list<ActionExecutionListener*>::iterator i = listeners.begin(); i != listeners.end(); i++)
    {
        result = (*i)->OverrideResult(action, result, event);
    }

    return result;
}

bool ActionExecutionListeners::AllowExecution(Action* action, Event event)
{
    bool result = true;
    for (std::list<ActionExecutionListener*>::iterator i = listeners.begin(); i != listeners.end(); i++)
    {
        result &= (*i)->AllowExecution(action, event);
    }

    return result;
}

ActionExecutionListeners::~ActionExecutionListeners()
{
    for (std::list<ActionExecutionListener*>::iterator i = listeners.begin(); i != listeners.end(); i++)
    {
        delete *i;
    }

    listeners.clear();
}

Engine::~Engine(void)
{
    Reset();

    // for (std::map<std::string, Strategy*>::iterator i = strategies.begin(); i != strategies.end(); i++)
    // {
    //     Strategy* strategy = i->second;
    //     if (strategy)
    //     {
    //         delete strategy;
    //     }
    // }

    strategies.clear();
}

void Engine::Reset()
{
    strategyTypeMask = 0;

    ActionNode* action = nullptr;

    while ((action = queue.Pop()) != nullptr)
    {
        delete action;
    }

    for (TriggerNode* trigger : triggers)
    {
        delete trigger;
    }

    triggers.clear();

    for (Multiplier* multiplier : multipliers)
    {
        delete multiplier;
    }

    multipliers.clear();

    actionNodeFactories.creators.clear();
}

void Engine::Init()
{
    Reset();

    hasTargetExclusions = false;
    for (std::map<std::string, Strategy*>::iterator i = strategies.begin(); i != strategies.end(); i++)
    {
        Strategy* strategy = i->second;
        strategyTypeMask |= strategy->GetType();
        hasTargetExclusions |= strategy->HasTargetExclusions();
        strategy->InitMultipliers(multipliers);
        strategy->InitTriggers(triggers);
        for (auto &iter : strategy->actionNodeFactories.creators)
        {
            actionNodeFactories.creators[iter.first] = iter.second;
        }
    }

    if (testMode)
    {
        FILE* file = fopen("test.log", "w");
        fprintf(file, "\n");
        fclose(file);
    }
}

bool Engine::DoNextAction(Unit* /*unit*/, uint32 /*depth*/, bool minimal)
{
    LogAction("--- AI Tick ---");
    if (EngineTraceWants(botAI->GetBot()))
    {
        // tick state: global cooldown (the standard category of Fireball rank 1), casting, moving
        Player* bot = botAI->GetBot();
        static SpellInfo const* gcdProbe = sSpellMgr->GetSpellInfo(133);
        Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
        char state[320];
        snprintf(state, sizeof(state),
                 "STATE spec=%u:%u combat=%d gcd=%d cast=%d autorepeat=%d moving=%d target=%s d=%.1f los=%d facing=%d hp=%.0f mana=%.0f thp=%.0f",
                 uint32(bot->getClass()), uint32(AiFactory::GetPlayerSpecTab(bot)), bot->IsInCombat() ? 1 : 0,
                 gcdProbe && bot->GetGlobalCooldownMgr().HasGlobalCooldown(gcdProbe) ? 1 : 0,
                 bot->IsNonMeleeSpellCast(false, false, true) ? 1 : 0,
                 bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL) ? 1 : 0, bot->isMoving() ? 1 : 0,
                 target ? target->GetName().c_str() : "-", target ? bot->GetDistance(target) : -1.0f,
                 target && bot->IsWithinLOSInMap(target) ? 1 : 0,
                 target && bot->HasInArc(CAST_ANGLE_IN_FRONT, target) ? 1 : 0, bot->GetHealthPct(),
                 bot->getPowerType() == POWER_MANA ? bot->GetPowerPct(POWER_MANA) : -1.0f,
                 target ? target->GetHealthPct() : -1.0f);
        EngineTraceWrite(bot, state);
        {
            // lock probe (trace only): silence aura and the remaining cooldown (ms / 100) of Greater Heal / Smite / Mind Blast
            // rank 1 - a school lockout (Counterspell) shows as a cooldown on every spell of that school
            char lock[96];
            snprintf(lock, sizeof(lock), "LOCK sil=%d gh=%u sm=%u mb=%u", bot->HasAuraType(SPELL_AURA_MOD_SILENCE) ? 1 : 0,
                     bot->GetSpellCooldownDelay(2060) / 100, bot->GetSpellCooldownDelay(585) / 100,
                     bot->GetSpellCooldownDelay(8092) / 100);
            EngineTraceWrite(bot, lock);
        }
    }

    if (sPlayerbotAIConfig.LogValuesPerTick)
        LogValues();

    bool actionExecuted = false;
    ActionBasket* basket = nullptr;
    time_t currentTime = time(nullptr);

    if (!minimal)
        botAI->forceRebuff.RollBuffPendingCycle();

    // Update triggers and push default actions
    ProcessTriggers(minimal);
    PushDefaultActions();

    bool const legacyPvp = botAI->IsLegacyPvp();
    uint32 iterations = 0;
    uint32 iterationsPerTick = queue.Size() * (minimal ? 2 : sPlayerbotAIConfig.IterationsPerTick);

    while (++iterations <= iterationsPerTick)
    {
        basket = queue.Peek();
        if (!basket)
            break;

        float relevance = basket->getRelevance();  // for reference
        bool skipPrerequisites = basket->isSkipPrerequisites();

        if (minimal && (relevance < 100))
            continue;

        Event event = basket->getEvent();
        ActionNode* actionNode = queue.Pop();  // NOTE: Pop() deletes basket
        Action* action = InitializeAction(actionNode);

        if (!action)
        {
            LogAction("A:%s - UNKNOWN", actionNode->getName().c_str());
        }
        else if (legacyPvp && PostV22Actions().count(actionNode->getName()))
        {
            LogAction("A:%s - LEGACY", actionNode->getName().c_str());
        }
        else if (action->isUseful())
        {
            // Apply multipliers early to avoid unnecessary iterations
            for (Multiplier* multiplier : multipliers)
            {
                float value;
                {
                    PerfMonitorScope scope(multiplier->GetPerfData());
                    value = multiplier->GetValue(action);
                }

                relevance *= value;
                action->setRelevance(relevance);

                if (relevance <= 0)
                {
                    if (value <= 0)
                        multiplier->NoteBlock();

                    LogAction("Multiplier %s made action %s useless", multiplier->getName().c_str(), action->getName().c_str());
                    break;
                }
            }

            if (action->isPossible() && relevance > 0)
            {
                if (!skipPrerequisites)
                {
                    LogAction("A:%s - PREREQ", action->getName().c_str());

                    if (MultiplyAndPush(actionNode->getPrerequisites(), relevance + 0.002f, false, event, "prereq"))
                    {
                        PushAgain(actionNode, relevance + 0.001f, event);
                        continue;
                    }
                }

                PerfMonitorOperation* pmo = sPerfMonitor.start(PERF_MON_ACTION, action->getName(), &aiObjectContext->performanceStack);
                actionExecuted = ListenAndExecute(action, event);
                if (pmo)
                    pmo->finish();

                if (actionExecuted)
                {
                    LogAction("A:%s - OK", action->getName().c_str());
                    MultiplyAndPush(actionNode->getContinuers(), relevance, false, event, "cont");
                    lastRelevance = relevance;
                    delete actionNode;  // Safe memory management
                    break;
                }
                else
                {
                    LogAction("A:%s - FAILED", action->getName().c_str());
                    MultiplyAndPush(actionNode->getAlternatives(), relevance + 0.003f, false, event, "alt");
                }
            }
            else
            {
                LogAction("A:%s - IMPOSSIBLE", action->getName().c_str());
                MultiplyAndPush(actionNode->getAlternatives(), relevance + 0.003f, false, event, "alt");
            }
        }
        else
        {
            LogAction("A:%s - USELESS", action->getName().c_str());
            lastRelevance = relevance;
        }

        delete actionNode;  // Always delete after processing the action node
    }

    if (time(nullptr) - currentTime > 1)
    {
        LogAction("Execution time exceeded 1 second");
    }

    if (!actionExecuted)
        LogAction("no actions executed");

    queue.RemoveExpired();

    return actionExecuted;
}

ActionNode* Engine::CreateActionNode(std::string const name)
{
    ActionNode* node = actionNodeFactories.GetContextObject(name, botAI);
    if (node)
        return node;

    return new ActionNode(name,
                          /*P*/ {},
                          /*A*/ {},
                          /*C*/ {});
}

bool Engine::MultiplyAndPush(
    std::vector<NextAction> actions,
    float forceRelevance,
    bool skipPrerequisites,
    Event event,
    char const* pushType
)
{
    bool pushed = false;

    for (NextAction nextAction : actions)
    {
        ActionNode* action = this->CreateActionNode(nextAction.getName());

        this->InitializeAction(action);

        float k = nextAction.getRelevance();

        if (forceRelevance > 0.0f)
        {
            k = forceRelevance;
        }

        if (k > 0)
        {
            this->LogAction("PUSH:%s - %f (%s)", action->getName().c_str(), k, pushType);
            queue.Push(new ActionBasket(action, k, skipPrerequisites, event));
            pushed = true;

            continue;
        }

        delete action;

    }

    return pushed;
}

ActionResult Engine::ExecuteAction(std::string const name, Event event, std::string const qualifier)
{
    bool result = false;

    ActionNode* actionNode = CreateActionNode(name);
    if (!actionNode)
        return ACTION_RESULT_UNKNOWN;

    Action* action = InitializeAction(actionNode);
    if (!action)
    {
        delete actionNode;
        return ACTION_RESULT_UNKNOWN;
    }

    if (!qualifier.empty())
    {
        if (Qualified* q = dynamic_cast<Qualified*>(action))
            q->Qualify(qualifier);
    }

    if (LegacyBlocksAction(botAI, actionNode->getName()) || !action->isUseful())
    {
        delete actionNode;
        return ACTION_RESULT_USELESS;
    }

    if (!action->isPossible())
    {
        delete actionNode;
        return ACTION_RESULT_IMPOSSIBLE;
    }

    action->MakeVerbose();

    result = ListenAndExecute(action, event);
    MultiplyAndPush(action->getContinuers(), 0.0f, false, event, "default");

    delete actionNode;

    return result ? ACTION_RESULT_OK : ACTION_RESULT_FAILED;
}

void Engine::addStrategy(std::string const name, bool init)
{
    removeStrategy(name, init);

    if (Strategy* strategy = aiObjectContext->GetStrategy(name))
    {
        std::set<std::string> siblings = aiObjectContext->GetSiblingStrategy(name);
        for (std::set<std::string>::iterator i = siblings.begin(); i != siblings.end(); i++)
            removeStrategy(*i, init);

        LogAction("S:+%s", strategy->getName().c_str());
        strategies[strategy->getName()] = strategy;
    }
    if (init)
        Init();
}

void Engine::addStrategies(std::string first, ...)
{
    addStrategy(first, false);

    va_list vl;
    va_start(vl, first);

    char const* cur;
    do
    {
        cur = va_arg(vl, char const*);
        if (cur)
            addStrategy(cur, false);
    } while (cur);

    Init();

    va_end(vl);
}

void Engine::addStrategiesNoInit(std::string first, ...)
{
    addStrategy(first, false);

    va_list vl;
    va_start(vl, first);

    char const* cur;
    do
    {
        cur = va_arg(vl, char const*);
        if (cur)
            addStrategy(cur, false);
    } while (cur);

    va_end(vl);
}

bool Engine::removeStrategy(std::string const name, bool init)
{
    std::map<std::string, Strategy*>::iterator i = strategies.find(name);
    if (i == strategies.end())
        return false;

    LogAction("S:-%s", name.c_str());
    strategies.erase(i);
    if (init)
        Init();

    return true;
}

void Engine::removeAllStrategies()
{
    strategies.clear();
    Init();
}

void Engine::toggleStrategy(std::string const name)
{
    if (!removeStrategy(name))
        addStrategy(name);
}

bool Engine::HasStrategy(std::string const name) { return strategies.find(name) != strategies.end(); }

Strategy* Engine::GetStrategy(std::string const name)
{
    std::map<std::string, Strategy*>::iterator i = strategies.find(name);
    return i != strategies.end() ? i->second : nullptr;
}

void Engine::ProcessTriggers(bool minimal)
{
    std::unordered_map<Trigger*, Event> fires;
    uint32 now = getMSTime();
    bool const legacyPvp = botAI->IsLegacyPvp();
    for (std::vector<TriggerNode*>::iterator i = triggers.begin(); i != triggers.end(); i++)
    {
        TriggerNode* node = *i;
        if (!node)
            continue;

        if (legacyPvp && PostV22Triggers().count(node->getName()))
            continue;

        Trigger* trigger = node->getTrigger();
        if (!trigger)
        {
            trigger = aiObjectContext->GetTrigger(node->getName());
            node->setTrigger(trigger);
        }

        if (!trigger)
            continue;

        if (fires.find(trigger) != fires.end())
            continue;

        if (testMode || trigger->needCheck(now))
        {
            if (minimal && node->getFirstRelevance() < 100)
                continue;

            PerfMonitorOperation* pmo =
                sPerfMonitor.start(PERF_MON_TRIGGER, trigger->getName(), &aiObjectContext->performanceStack);
            Event event = trigger->Check();
            if (pmo)
                pmo->finish();

            if (!event)
                continue;

            if (trigger->IsBuffTrigger() && !trigger->IsDebuffTrigger())
                botAI->forceRebuff.NoteBuffProposed();

            fires[trigger] = event;
            LogAction("T:%s", trigger->getName().c_str());
        }
    }

    for (std::vector<TriggerNode*>::iterator i = triggers.begin(); i != triggers.end(); i++)
    {
        TriggerNode* node = *i;
        Trigger* trigger = node->getTrigger();
        if (fires.find(trigger) == fires.end())
            continue;

        Event event = fires[trigger];
        MultiplyAndPush(node->getHandlers(), 0.0f, false, event, "trigger");
    }

    for (std::vector<TriggerNode*>::iterator i = triggers.begin(); i != triggers.end(); i++)
    {
        if (Trigger* trigger = (*i)->getTrigger())
            trigger->Reset();
    }
}

void Engine::PushDefaultActions()
{
    for (std::map<std::string, Strategy*>::iterator i = strategies.begin(); i != strategies.end(); i++)
    {
        Strategy* strategy = i->second;
        Event emptyEvent;
        MultiplyAndPush(strategy->getDefaultActions(), 0.0f, false, emptyEvent, "default");
    }
}

std::string const Engine::ListStrategies()
{
    std::string s = "Strategies: ";

    if (strategies.empty())
        return s;

    for (std::map<std::string, Strategy*>::iterator i = strategies.begin(); i != strategies.end(); i++)
    {
        s.append(i->first);
        s.append(", ");
    }

    return s.substr(0, s.length() - 2);
}

std::vector<std::string> Engine::GetStrategies()
{
    std::vector<std::string> result;
    for (std::map<std::string, Strategy*>::iterator i = strategies.begin(); i != strategies.end(); i++)
    {
        result.push_back(i->first);
    }

    return result;
}

void Engine::PushAgain(ActionNode* actionNode, float relevance, Event event)
{
    std::vector<NextAction> nextAction = { NextAction(actionNode->getName(), relevance) };

    MultiplyAndPush(nextAction, relevance, true, event, "again");

    delete actionNode;
}

bool Engine::ContainsStrategy(StrategyType type)
{
    for (std::map<std::string, Strategy*>::iterator i = strategies.begin(); i != strategies.end(); i++)
    {
        if (i->second->GetType() & type)
            return true;
    }
    return false;
}

Action* Engine::InitializeAction(ActionNode* actionNode)
{
    Action* action = actionNode->getAction();
    if (!action)
    {
        action = aiObjectContext->GetAction(actionNode->getName());
        actionNode->setAction(action);
    }

    if (action)
    {
        action->SetReaction(false);
        // Clear duration leftovers so ListenAndExecute doesn't re-apply a stale delay
        action->ResetDuration();
    }

    return action;
}

bool Engine::ListenAndExecute(Action* action, Event event)
{
    bool actionExecuted = false;

    if (action == nullptr)
    {
        LOG_ERROR("playerbots", "Action is nullptr");

        return actionExecuted;
    }

    if (actionExecutionListeners.Before(action, event))
    {
        actionExecuted = actionExecutionListeners.AllowExecution(action, event) ? action->Execute(event) : true;
    }

    // Local (mod-bot-tactics fight recorder): the last executed action and the trigger (event source) behind it.
    if (actionExecuted)
    {
        botAI->lastExecAction = action->getName();
        botAI->lastExecTrigger = event.GetSource();
        botAI->lastExecMs = getMSTime();
    }

    if (botAI->HasStrategy("debug", BOT_STATE_NON_COMBAT))
    {
        std::ostringstream out;
        out << "do: ";
        out << action->getName();

        if (actionExecuted)
            out << " 1 (";
        else
            out << " 0 (";

        out << action->getRelevance() << ")";

        if (!event.GetSource().empty())
            out << " [" << event.GetSource() << "]";

        botAI->TellMasterNoFacing(out);
    }

    actionExecuted = actionExecutionListeners.OverrideResult(action, actionExecuted, event);
    actionExecutionListeners.After(action, actionExecuted, event);

    if (actionExecuted && action->GetDuration() > 0)
        botAI->SetActionDuration(action);

    return actionExecuted;
}

namespace
{
// Bench diagnostic (off by default): Playerbots.EngineTrace = "class:tab,..." (e.g. "5:2,8:0") writes every engine
// decision (triggers, pushes, A:<action> - OK / FAILED / IMPOSSIBLE / USELESS) of arena bots of those specs to
// logs/engine_trace.log, so a bench run shows which action wins each tick and why the others lost.
struct EngineTrace
{
    std::unordered_set<uint32> specs;  // class * 16 + tab
    bool world = false;                // Playerbots.EngineTraceWorld: also bots in dungeon / raid (PvE) combat
    std::mutex lock;
    FILE* file = nullptr;

    EngineTrace()
    {
        std::string const cfg = sConfigMgr->GetOption<std::string>("Playerbots.EngineTrace", "", false);
        for (std::string_view const item : Acore::Tokenize(cfg, ',', false))
        {
            std::string const s(item);
            size_t const colon = s.find(':');
            if (colon == std::string::npos)
                continue;
            specs.insert(uint32(std::stoul(s.substr(0, colon))) * 16 + uint32(std::stoul(s.substr(colon + 1))));
        }
        world = sConfigMgr->GetOption<bool>("Playerbots.EngineTraceWorld", false, false);
    }

    bool Wants(Player* bot) const
    {
        // arena bots, bench duels (bot vs bot duel bench diagnostics), bench world rounds (FFA flag) and, with
        // EngineTraceWorld, PvE instance combat
        return !specs.empty() &&
               (bot->InArena() || (bot->duel && bot->duel->State == DUEL_STATE_IN_PROGRESS) || bot->IsFFAPvP() ||
                (world && bot->IsInCombat() && bot->GetMap()->IsDungeon() && !bot->InBattleground())) &&
               specs.count(uint32(bot->getClass()) * 16 + AiFactory::GetPlayerSpecTab(bot));
    }

    void Write(Player* bot, char const* text)
    {
        std::lock_guard<std::mutex> guard(lock);
        if (!file)
            file = fopen("logs/engine_trace.log", "a");
        if (file)
            fprintf(file, "%u %s %s\n", getMSTime(), bot->GetName().c_str(), text);
    }
};

EngineTrace& GetEngineTrace()
{
    static EngineTrace trace;
    return trace;
}
}  // namespace

bool EngineTraceWants(Player* bot) { return bot && GetEngineTrace().Wants(bot); }

void EngineTraceWrite(Player* bot, char const* text) { GetEngineTrace().Write(bot, text); }

void Engine::LogAction(char const* format, ...)
{
    Player* bot = botAI->GetBot();
    EngineTrace& trace = GetEngineTrace();
    bool const traced = trace.Wants(bot);
    if (!traced && sPlayerbotAIConfig.LogInGroupOnly && (!bot->GetGroup() || !botAI->HasGameClientMaster()) &&
        !testMode)
        return;

    char buf[1024];

    va_list ap;
    va_start(ap, format);
    vsnprintf(buf, sizeof(buf), format, ap);
    va_end(ap);

    if (traced)
        trace.Write(bot, buf);

    lastAction += "|";
    lastAction += buf;
    if (lastAction.size() > 512)
    {
        lastAction = lastAction.substr(512);
        size_t pos = lastAction.find("|");
        lastAction = (pos == std::string::npos ? "" : lastAction.substr(pos));
    }

    if (testMode)
    {
        FILE* file = fopen("test.log", "a");
        fprintf(file, "'%s'", buf);
        fprintf(file, "\n");
        fclose(file);
    }
    else
    {
        LOG_DEBUG("playerbots", "{} {}", bot->GetName().c_str(), buf);
    }
}

std::string const Engine::ResolveStrategyName(std::string const name)
{
    if (HasStrategy(name))
        return name;

    Strategy* strategy = aiObjectContext->GetStrategy(name);
    return strategy ? strategy->getName() : name;
}

void Engine::ChangeStrategy(std::string const names)
{
    std::vector<std::string> splitted = split(names, ',');
    for (std::vector<std::string>::iterator i = splitted.begin(); i != splitted.end(); i++)
    {
        char const* name = i->c_str();
        switch (name[0])
        {
            case '+':
                addStrategy(name + 1);
                break;
            case '-':
                removeStrategy(ResolveStrategyName(name + 1));
                break;
            case '~':
                toggleStrategy(ResolveStrategyName(name + 1));
                break;
            case '?':
                botAI->TellMaster(ListStrategies());
                break;
        }
    }
}

void Engine::LogValues()
{
    if (testMode)
        return;

    Player* bot = botAI->GetBot();
    if (sPlayerbotAIConfig.LogInGroupOnly && (!bot->GetGroup() || !botAI->HasGameClientMaster()))
        return;

    std::string const text = botAI->GetAiObjectContext()->FormatValues();
    LOG_DEBUG("playerbots", "Values for {}: {}", bot->GetName().c_str(), text.c_str());
}

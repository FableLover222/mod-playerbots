/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ROGUEAIOBJECTCONTEXT_H
#define PLAYERBOTS_ROGUEAIOBJECTCONTEXT_H

#include <string>

#include "AiObjectContext.h"
#include "Strategy.h"

class PlayerbotAI;
class Player;

namespace ai::rogue
{
// The rogue spec strategy of the combat engine for `player`'s active talent spec: "combat", "assassin" or "subtlety".
// Subtlety keeps "assassin" in battlegrounds and arenas, the strategy it ran there before "subtlety" existed.
std::string SpecStrategyName(Player* player);
}  // namespace ai::rogue

class RogueAiObjectContext : public AiObjectContext
{
public:
    RogueAiObjectContext(PlayerbotAI* botAI);

    static void BuildSharedContexts();
    static void BuildSharedStrategyContexts(SharedNamedObjectContextList<Strategy>& strategyContexts);
    static void BuildSharedActionContexts(SharedNamedObjectContextList<Action>& actionContexts);
    static void BuildSharedTriggerContexts(SharedNamedObjectContextList<Trigger>& triggerContexts);
    static void BuildSharedValueContexts(SharedNamedObjectContextList<UntypedValue>& valueContexts);

    static SharedNamedObjectContextList<Strategy> sharedStrategyContexts;
    static SharedNamedObjectContextList<Action> sharedActionContexts;
    static SharedNamedObjectContextList<Trigger> sharedTriggerContexts;
    static SharedNamedObjectContextList<UntypedValue> sharedValueContexts;
};

#endif

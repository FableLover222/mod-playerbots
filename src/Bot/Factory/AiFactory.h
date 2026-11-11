/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AIFACTORY_H
#define PLAYERBOTS_AIFACTORY_H

#include "Common.h"
#include <map>

class AiObjectContext;
class Engine;
class Player;
class PlayerbotAI;
class ReactionEngine;

enum BotRoles : uint8;

class AiFactory
{
public:
    static AiObjectContext* createAiObjectContext(Player* player, PlayerbotAI* botAI);
    static Engine* createCombatEngine(Player* player, PlayerbotAI* const facade, AiObjectContext* aiObjectContext);
    static Engine* createNonCombatEngine(Player* player, PlayerbotAI* const facade, AiObjectContext* aiObjectContext);
    static Engine* createDeadEngine(Player* player, PlayerbotAI* const facade, AiObjectContext* aibjectContext);
    static ReactionEngine* createReactionEngine(Player* player, PlayerbotAI* const facade, AiObjectContext* aiObjectContext);
    static void AddDefaultNonCombatStrategies(Player* player, PlayerbotAI* const facade, Engine* nonCombatEngine);
    static void AddDefaultDeadStrategies(Player* player, PlayerbotAI* const facade, Engine* deadEngine);
    static void AddDefaultCombatStrategies(Player* player, PlayerbotAI* const facade, Engine* engine);
    static void AddDefaultReactionStrategies(Player* player, PlayerbotAI* const facade, ReactionEngine* reactionEngine);

    static uint8 GetPlayerSpecTab(Player* player);
    static std::map<uint8, uint32> GetPlayerSpecTabs(Player* player);
    static BotRoles GetPlayerRoles(Player* player);
    static std::string GetPlayerSpecName(Player* player);

    // Brings the combat and non-combat engines' spec-dependent strategies in line with the active talent group, after
    // a dual-spec switch (OnPlayerAfterSpecSlotChanged) or a strategy load from the database (bot login, self-bot on).
    // Spec-dependent = added by the defaults for some talent tab but not for all three (e.g. "arms" / "fury" / "prot",
    // "tank assist" / "dps assist", "tank face", "behind"). Changes only when a swap is due: a spec strategy of another
    // tab is present AND one of the active tab is missing; every other strategy (PvP, instance, owner's) is untouched.
    static void SyncSpecStrategies(PlayerbotAI* botAI);
};

#endif

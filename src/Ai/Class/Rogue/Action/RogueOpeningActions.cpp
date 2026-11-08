/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RogueOpeningActions.h"

#include <algorithm>

#include "AiFactory.h"
#include "Config.h"
#include "Event.h"
#include "GameTime.h"
#include "Group.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "RoguePveStealth.h"
#include "SpellAuraEffects.h"

Value<Unit*>* CastSapAction::GetTargetValue() { return context->GetValue<Unit*>("cc target", getName()); }

// ---- PvE stealth ----------------------------------------------------------------------------------------------------

namespace
{
constexpr uint32 SPELL_STEALTH = 1784;
constexpr float PREMEDITATION_RANGE = 20.0f;
constexpr float SHADOWSTEP_MIN_RANGE = 10.0f;
constexpr float SHADOWSTEP_MAX_RANGE = 25.0f;
constexpr float SAP_PULL_RADIUS = 12.0f;       // a mob this close to the target joins the pull (social aggro)
constexpr float SAP_APPROACH_RANGE = 25.0f;    // walk at most this far (stealthed) to Sap it
constexpr float TANK_NEAR_RANGE = 80.0f;
constexpr float TANK_WAIT_TARGET_HEALTH = 90.0f;  // the group already hits the target: open
constexpr int64 TANK_WAIT_MAX_S = 25;             // never stand in Stealth longer than this for the tank
constexpr uint8 TRIVIAL_LEVEL_GAP = 10;           // a grey mob dies faster than the stealth walk

// Read once (checked per bot per tick); a change needs a worldserver restart.
struct PveStealthConfig
{
    bool enabled;
    uint32 openerChance;
    float range;
    float groupRange;
    bool inGroup;
    bool sap;
};

PveStealthConfig const& StealthConfig()
{
    static PveStealthConfig const config = []
    {
        PveStealthConfig c;
        c.enabled = sConfigMgr->GetOption<bool>("Playerbots.RogueStealth.Enable", true, false);
        c.openerChance =
            std::min<uint32>(100, sConfigMgr->GetOption<uint32>("Playerbots.RogueStealthOpenerChance", 70, false));
        c.range = sConfigMgr->GetOption<float>("Playerbots.RogueStealthRange", 40.0f, false);
        c.groupRange = sConfigMgr->GetOption<float>("Playerbots.RogueStealthGroupRange", 30.0f, false);
        c.inGroup = sConfigMgr->GetOption<bool>("Playerbots.RogueStealthInGroup", true, false);
        c.sap = sConfigMgr->GetOption<bool>("Playerbots.RogueStealthSap", true, false);
        return c;
    }();
    return config;
}

bool Enabled() { return StealthConfig().enabled; }

uint32 OpenerChance() { return StealthConfig().openerChance; }

float ApproachRange(bool grouped) { return grouped ? StealthConfig().groupRange : StealthConfig().range; }

bool InGroupAllowed() { return StealthConfig().inGroup; }

bool SapAllowed() { return StealthConfig().sap; }

bool IsStealthed(Player* bot) { return bot->HasAuraType(SPELL_AURA_MOD_STEALTH); }

bool HasOtherMembers(Player* bot)
{
    Group* group = bot->GetGroup();
    return group && group->GetMembersCount() > 1;
}

// Known, off cooldown, energy for it (unless `needPower` is false: the energy comes back while the rogue waits).
SpellInfo const* ReadySpell(PlayerbotAI* botAI, std::string const& name, bool needPower = true)
{
    Player* bot = botAI->GetBot();
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    if (!spellId || !bot->HasSpell(spellId) || bot->HasSpellCooldown(spellId))
        return nullptr;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!info || (needPower && int32(bot->GetPower(Powers(info->PowerType))) <
                                   info->CalcPowerCost(bot, info->GetSchoolMask())))
        return nullptr;

    return info;
}

bool KnowsSpell(PlayerbotAI* botAI, std::string const& name)
{
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
    return spellId && botAI->GetBot()->HasSpell(spellId);
}

bool HasDaggerInMainHand(Player* bot)
{
    Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    return item && item->GetTemplate()->Class == ITEM_CLASS_WEAPON &&
           item->GetTemplate()->SubClass == ITEM_SUBCLASS_WEAPON_DAGGER;
}

bool IsBehind(Player* bot, Unit* target) { return !target->HasInArc(float(M_PI), bot); }

// Ambush / Garrote need the rogue behind the target: "set behind" (melee "behind" strategy) is walking it there.
bool PositionalOpenerPending(PlayerbotAI* botAI, Unit* target)
{
    Player* bot = botAI->GetBot();
    if (IsBehind(bot, target) || !bot->isMoving() || target->GetVictim() == bot)
        return false;

    return KnowsSpell(botAI, "garrote") || (HasDaggerInMainHand(bot) && KnowsSpell(botAI, "ambush"));
}

// One roll per bot, target and 5 minutes: a pull is either a stealth pull or not, it does not flicker per tick.
bool RollStealthPull(Player* bot, Unit* target)
{
    uint32 const chance = OpenerChance();
    if (chance >= 100)
        return true;

    if (!chance)
        return false;

    uint32 hash = bot->GetGUID().GetCounter() * 2654435761u;
    hash ^= target->GetGUID().GetCounter() * 40503u;
    hash ^= uint32(GameTime::GetGameTime().count() / 300) * 69069u;
    hash ^= hash >> 15;
    hash *= 2246822519u;
    hash ^= hash >> 13;
    return hash % 100 < chance;
}

Player* GroupTankHolding(Player* bot, Unit* victim)
{
    Player* player = victim ? victim->ToPlayer() : nullptr;
    if (!player || player == bot || !player->IsInSameGroupWith(bot))
        return nullptr;

    return PlayerbotAI::IsTank(player) ? player : nullptr;
}

// Another living tank of the group near the rogue.
Player* FindGroupTank(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !member->IsInMap(bot) ||
            bot->GetDistance(member) > TANK_NEAR_RANGE)
            continue;

        if (PlayerbotAI::IsTank(member))
            return member;
    }

    return nullptr;
}

int64 StealthedForSeconds(Player* bot)
{
    int64 longest = 0;
    int64 const now = GameTime::GetGameTime().count();
    for (AuraEffect const* effect : bot->GetAuraEffectsByType(SPELL_AURA_MOD_STEALTH))
        longest = std::max<int64>(longest, now - int64(effect->GetBase()->GetApplyTime()));

    return longest;
}

bool IsSappableType(Unit* unit)
{
    switch (unit->GetCreatureType())
    {
        case CREATURE_TYPE_HUMANOID:
        case CREATURE_TYPE_BEAST:
        case CREATURE_TYPE_DEMON:
        case CREATURE_TYPE_DRAGONKIN:
            return true;
        default:
            return false;
    }
}

bool IsControlled(Unit* unit)
{
    return unit->HasAuraType(SPELL_AURA_MOD_STUN) || unit->HasAuraType(SPELL_AURA_MOD_CONFUSE) ||
           unit->HasAuraType(SPELL_AURA_MOD_FEAR) || unit->HasAuraType(SPELL_AURA_MOD_PACIFY_SILENCE);
}

// Stealthed, PvE, the current target in `maxRange`, allowed to open (tank holds it if there is one).
Unit* OpenableTarget(PlayerbotAI* botAI, float maxRange)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_ROGUE || !IsStealthed(bot))
        return nullptr;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!ai::pve::rogue::IsPveContext(botAI, target) || bot->GetDistance(target) > maxRange ||
        ai::pve::rogue::MustWaitForTank(botAI, target))
        return nullptr;

    return target;
}
}  // namespace

namespace ai::pve::rogue
{
bool IsPveContext(PlayerbotAI* botAI, Unit* target)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_ROGUE || !target || !Enabled())
        return false;

    if (bot->InBattleground() || bot->InArena() || ai::pvp::IsInPvpCombat(bot))
        return false;

    return target->IsCreature() && target->IsAlive() && target->IsInWorld() && target->IsInMap(bot) &&
           !target->GetCharmerOrOwnerPlayerOrPlayerItself();
}

bool WantsStealthApproach(PlayerbotAI* botAI, Unit* target)
{
    Player* bot = botAI->GetBot();
    if (!IsPveContext(botAI, target) || IsStealthed(bot) || bot->IsInCombat() || bot->IsMounted() ||
        botAI->IsInVehicle() || bot->HasSpellCooldown(SPELL_STEALTH) || !KnowsSpell(botAI, "stealth"))
        return false;

    // Without an opener Stealth only slows the walk in.
    if (!KnowsSpell(botAI, "cheap shot") && !KnowsSpell(botAI, "garrote") && !KnowsSpell(botAI, "ambush"))
        return false;

    // Already coming at us, or a grey mob.
    if (target->GetVictim() == bot || target->GetLevel() + TRIVIAL_LEVEL_GAP < bot->GetLevel())
        return false;

    bool const grouped = HasOtherMembers(bot);
    if (grouped && !InGroupAllowed())
        return false;

    if (bot->GetDistance(target) > ApproachRange(grouped))
        return false;

    return RollStealthPull(bot, target);
}

bool MustWaitForTank(PlayerbotAI* botAI, Unit* target)
{
    Player* bot = botAI->GetBot();
    if (!target || !HasOtherMembers(bot) || !FindGroupTank(bot))
        return false;

    if (GroupTankHolding(bot, target->GetVictim()) || target->GetHealthPct() < TANK_WAIT_TARGET_HEALTH)
        return false;

    return StealthedForSeconds(bot) < TANK_WAIT_MAX_S;
}

}  // namespace ai::pve::rogue

namespace
{
// PickOpener; with `needPower` false also an opener still short of energy (after Sap: wait, do not swing).
std::string PickOpenerSpell(PlayerbotAI* botAI, Unit* target, bool needPower)
{
    Player* bot = botAI->GetBot();
    if (!target || !bot->IsWithinMeleeRange(target))
        return "";

    auto usable = [&](char const* name)
    {
        SpellInfo const* info = ReadySpell(botAI, name, needPower);
        return info && !target->IsImmunedToSpell(info) && botAI->CanCastSpell(name, target);
    };

    bool const dagger = HasDaggerInMainHand(bot);
    if (IsBehind(bot, target))
    {
        if (AiFactory::GetPlayerSpecTab(bot) == ROGUE_TAB_ASSASSINATION)
        {
            if (usable("garrote"))
                return "garrote";

            if (dagger && usable("ambush"))
                return "ambush";
        }
        else
        {
            if (dagger && usable("ambush"))
                return "ambush";

            if (usable("garrote"))
                return "garrote";
        }
    }

    // "set behind" is walking the rogue round to the back: wait for Garrote / Ambush instead of a frontal Cheap Shot.
    if (PositionalOpenerPending(botAI, target))
        return "";

    if (usable("cheap shot"))
        return "cheap shot";

    return "";
}
}  // namespace

namespace ai::pve::rogue
{
std::string PickOpener(PlayerbotAI* botAI, Unit* target) { return PickOpenerSpell(botAI, target, true); }

bool DefersMelee(PlayerbotAI* botAI, Unit* target)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_ROGUE || !IsStealthed(bot) || !IsPveContext(botAI, target))
        return false;

    // Still closing in: the first swing on arrival would break Stealth before the opener.
    if (!bot->IsWithinMeleeRange(target))
        return true;

    // An opener still short of energy (Sap spent it) counts: the energy is back in a few seconds.
    if (MustWaitForTank(botAI, target) || !PickOpenerSpell(botAI, target, false).empty())
        return true;

    return PositionalOpenerPending(botAI, target);
}

Unit* FindSapTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_ROGUE || !IsStealthed(bot) || bot->IsInCombat() || HasOtherMembers(bot) ||
        !SapAllowed())
        return nullptr;

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* target = context->GetValue<Unit*>("current target")->Get();
    if (!IsPveContext(botAI, target) || target->IsInCombat())
        return nullptr;

    SpellInfo const* sap = ReadySpell(botAI, "sap");
    if (!sap)
        return nullptr;

    Unit* best = nullptr;
    float bestDistance = SAP_APPROACH_RANGE;
    for (ObjectGuid const& guid : context->GetValue<GuidVector>("possible targets")->Get())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || unit == target || !unit->IsCreature() || !unit->IsAlive() || unit->IsInCombat() ||
            unit->GetCharmerOrOwnerPlayerOrPlayerItself() || !unit->IsHostileTo(bot) || !IsSappableType(unit) ||
            unit->ToCreature()->isWorldBoss() || IsControlled(unit) || unit->IsImmunedToSpell(sap))
            continue;

        if (unit->GetDistance(target) > SAP_PULL_RADIUS)
            continue;

        float const distance = bot->GetDistance(unit);
        if (distance >= bestDistance || !bot->IsWithinLOSInMap(unit))
            continue;

        best = unit;
        bestDistance = distance;
    }

    return best;
}

bool WantsPremeditation(PlayerbotAI* botAI)
{
    Unit* target = OpenableTarget(botAI, PREMEDITATION_RANGE);
    return target && !botAI->GetBot()->GetComboPoints(target) && ReadySpell(botAI, "premeditation");
}

bool WantsShadowstep(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Unit* target = OpenableTarget(botAI, SHADOWSTEP_MAX_RANGE);
    if (!target || bot->GetDistance(target) < SHADOWSTEP_MIN_RANGE || bot->HasUnitState(UNIT_STATE_ROOT) ||
        !bot->IsWithinLOSInMap(target))
        return false;

    SpellInfo const* shadowstep = ReadySpell(botAI, "shadowstep");
    return shadowstep && !target->IsImmunedToSpell(shadowstep);
}
}  // namespace ai::pve::rogue

bool PveStealthApproachTrigger::IsActive()
{
    return ai::pve::rogue::WantsStealthApproach(botAI, AI_VALUE(Unit*, "current target"));
}

bool PveStealthOpenerTrigger::IsActive()
{
    Unit* target = OpenableTarget(botAI, ATTACK_DISTANCE + 5.0f);
    return target && !ai::pve::rogue::PickOpener(botAI, target).empty();
}

bool PveStealthHoldTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    return target && bot->IsWithinMeleeRange(target) && ai::pve::rogue::DefersMelee(botAI, target) &&
           (ai::pve::rogue::MustWaitForTank(botAI, target) || ai::pve::rogue::PickOpener(botAI, target).empty());
}

bool CastPveStealthAction::isUseful()
{
    return ai::pve::rogue::WantsStealthApproach(botAI, AI_VALUE(Unit*, "current target"));
}

bool CastPveStealthAction::isPossible() { return CastBuffSpellAction::isPossible(); }

bool CastPveStealthAction::Execute(Event event)
{
    // Auto-attack (AttackAction started it from range) would swing on arrival and break Stealth before the opener.
    if (Unit* victim = bot->GetVictim())
        if (bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
            bot->Attack(victim, false);

    return CastBuffSpellAction::Execute(event);
}

bool PveStealthOpenerAction::isUseful() { return OpenableTarget(botAI, ATTACK_DISTANCE + 5.0f) != nullptr; }

bool PveStealthOpenerAction::isPossible()
{
    return !ai::pve::rogue::PickOpener(botAI, AI_VALUE(Unit*, "current target")).empty();
}

bool PveStealthOpenerAction::Execute(Event /*event*/)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    std::string const opener = ai::pve::rogue::PickOpener(botAI, target);
    return !opener.empty() && botAI->CastSpell(opener, target);
}

bool PveStealthHoldAction::isUseful()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    return target && bot->IsWithinMeleeRange(target) && ai::pve::rogue::DefersMelee(botAI, target) &&
           (ai::pve::rogue::MustWaitForTank(botAI, target) || ai::pve::rogue::PickOpener(botAI, target).empty());
}

bool PveStealthHoldAction::Execute(Event /*event*/)
{
    if (Unit* victim = bot->GetVictim())
        if (bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
            bot->Attack(victim, false);

    return true;
}

bool PveSapAction::isUseful() { return ai::pve::rogue::FindSapTarget(botAI) != nullptr; }

bool PveSapAction::Execute(Event /*event*/)
{
    Unit* target = ai::pve::rogue::FindSapTarget(botAI);
    if (!target)
        return false;

    uint32 const sapId = AI_VALUE2(uint32, "spell id", "sap");
    SpellInfo const* sap = sapId ? sSpellMgr->GetSpellInfo(sapId) : nullptr;
    if (!sap)
        return false;

    float const range = sap->GetMaxRange(false, bot);
    if (bot->GetDistance(target) > range - 1.0f)
        return MoveNear(target, std::max(1.0f, range - 3.0f));

    return botAI->CastSpell("sap", target);
}

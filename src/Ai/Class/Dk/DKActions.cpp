/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DKActions.h"
#include "DKTriggers.h"
#include "Duration.h"
#include "GenericSpellActions.h"
#include "Pet.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

bool CastDeathCoilOnSelfAction::isUseful()
{
    return botAI->HasAura("lichborne", bot) && CastSpellAction::isUseful();
}

bool CastGnawAction::isUseful() { return FindGnawTarget(botAI) != nullptr; }

bool CastGnawAction::Execute(Event /*event*/)
{
    Unit* target = FindGnawTarget(botAI);
    Pet* pet = bot->GetPet();
    if (!target || !pet)
        return false;

    if (pet->CastSpell(target, SPELL_GHOUL_GNAW, false) != SPELL_CAST_OK)
        return false;

    // Round 3 bug fix: a direct Unit::CastSpell by a creature starts no cooldown (Spell::SendSpellCooldown leaves that
    // to PetAI / the pet-cast opcode handler), so FindGnawTarget's HasSpellCooldown never saw one and the ghoul
    // stunned every few seconds (8.25 Gnaws per 2v2 match on the v24 bench, 1 min cooldown). Start it like
    // WorldSession::HandlePetCastSpellOpcode does.
    if (!botAI->IsLegacyPvp())
        pet->AddSpellCooldown(SPELL_GHOUL_GNAW, 0, 0);
    return true;
}

std::vector<NextAction> CastDeathchillAction::getPrerequisites()
{
    return NextAction::merge({ NextAction("frost presence") },
                             CastSpellAction::getPrerequisites());
}

std::vector<NextAction> CastUnholyMeleeSpellAction::getPrerequisites()
{
    return NextAction::merge({ NextAction("unholy presence") },
                             CastMeleeSpellAction::getPrerequisites());
}

std::vector<NextAction> CastFrostMeleeSpellAction::getPrerequisites()
{
    return NextAction::merge({ NextAction("frost presence") },
                             CastMeleeSpellAction::getPrerequisites());
}

std::vector<NextAction> CastBloodMeleeSpellAction::getPrerequisites()
{
    return NextAction::merge({ NextAction("blood presence") },
                             CastMeleeSpellAction::getPrerequisites());
}

bool CastRaiseDeadAction::Execute(Event event)
{
    const bool result = CastBuffSpellAction::Execute(event);

    if (!result)
        return false;

    const uint32_t spellId = AI_VALUE2(uint32_t, "spell id", spell);

    bot->AddSpellCooldown(spellId, 0, 3 * MINUTE * IN_MILLISECONDS);

    return true;
}

Unit* CastHysteriaAction::GetTarget()
{
    Group* group = bot->GetGroup();
    if (!group)
    {
        if (!bot->HasAura(49016))
            return bot;
        return nullptr;
    }

    Unit* rangedDps = nullptr;
    Unit* tank = nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive())
            continue;

        if (member->GetMap() != bot->GetMap() || bot->GetDistance(member) > sPlayerbotAIConfig.SpellDistance)
            continue;

        // Skip if already has hysteria
        if (member->HasAura(49016))
            continue;

        // Priority 1: Melee DPS
        if (PlayerbotAI::IsMelee(member) && PlayerbotAI::IsDps(member))
            return member;

        // Priority 2: Ranged DPS (physical, not casters)
        if (!rangedDps && PlayerbotAI::IsRanged(member) && PlayerbotAI::IsDps(member) && !PlayerbotAI::IsCaster(member))
            rangedDps = member;

        // Priority 3: Tank
        if (!tank && PlayerbotAI::IsTank(member))
            tank = member;
    }

    if (rangedDps)
        return rangedDps;

    if (tank)
        return tank;

    // Fallback to self if no hysteria
    if (!bot->HasAura(49016))
        return bot;

    return nullptr;
}

// ---- PvP round 3 -------------------------------------------------------------------------------------------------

bool CastDeathAndDecayAction::isUseful()
{
    return CastSpellAction::isUseful() && (botAI->IsLegacyPvp() || DeathAndDecayWorthIt(botAI));
}

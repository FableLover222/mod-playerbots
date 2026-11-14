/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PvpTriggers.h"

#include "BattlegroundEY.h"
#include "BattlegroundMgr.h"
#include "BattlegroundWS.h"
#include "GameObject.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "PvpUtils.h"
#include "GenericBuffUtils.h"
#include "PvpValues.h"
#include "ServerFacade.h"
#include "SpellMgr.h"
#include "Timer.h"

bool WsgSupportThreat::IsActive()
{
    Battleground* bg = bot->GetBattleground();
    return bg && bg->GetBgTypeID(true) == BATTLEGROUND_WS && bg->GetStatus() == STATUS_IN_PROGRESS && bot->IsAlive() &&
           !context->GetValue<ObjectGuid>("wsg support target")->Get().IsEmpty();
}

namespace
{
// a game from the random queue records BATTLEGROUND_RB as the player's type: use the rolled map
BattlegroundTypeId RealBgType(Player* bot)
{
    BattlegroundTypeId bgType = bot->GetBattlegroundTypeId();
    if (bgType == BATTLEGROUND_RB && bot->GetBattleground())
        bgType = bot->GetBattleground()->GetBgTypeID(true);
    return bgType;
}
}  // namespace

bool EnemyPlayerNear::IsActive() { return AI_VALUE(Unit*, "enemy player target"); }

bool PlayerHasNoFlag::IsActive()
{
    Battleground* bg = bot->GetBattleground();
    if (bg && bg->GetBgTypeID(true) == BATTLEGROUND_WS)
        return static_cast<BattlegroundWS*>(bg)->GetFlagPickerGUID(bg->GetOtherTeamId(bot->GetTeamId())) !=
               bot->GetGUID();

    return false;
}

bool PlayerIsInBattleground::IsActive() { return botAI->GetBot()->InBattleground(); }

bool BgWaitingTrigger::IsActive()
{
    if (bot->InBattleground())
    {
        if (bot->GetBattleground() && bot->GetBattleground()->GetStatus() == STATUS_WAIT_JOIN)
            return true;
    }

    return false;
}

bool BgActiveTrigger::IsActive()
{
    if (bot->InBattleground())
    {
        if (bot->GetBattleground() && bot->GetBattleground()->GetStatus() == STATUS_IN_PROGRESS)
            return true;
    }

    return false;
}

bool BgInviteActiveTrigger::IsActive()
{
    if (bot->InBattleground() || !bot->InBattlegroundQueue())
    {
        return false;
    }

    for (uint8 i = 0; i < PLAYER_MAX_BATTLEGROUND_QUEUES; ++i)
    {
        BattlegroundQueueTypeId queueTypeId = bot->GetBattlegroundQueueTypeId(i);
        if (queueTypeId == BATTLEGROUND_QUEUE_NONE)
            continue;

        BattlegroundQueue& bgQueue = sBattlegroundMgr->GetBattlegroundQueue(queueTypeId);

        GroupQueueInfo ginfo;
        if (bgQueue.GetPlayerGroupInfoData(bot->GetGUID(), &ginfo))
        {
            if (ginfo.IsInvitedToBGInstanceGUID && ginfo.RemoveInviteTime)
            {
                LOG_INFO("playerbots", "Bot {} <{}> ({} {}) : Invited to BG but not in BG",
                         bot->GetGUID().ToString().c_str(), bot->GetName(), bot->GetLevel(),
                         bot->GetTeamId() == TEAM_ALLIANCE ? "A" : "H");
                return true;
            }
        }
    }

    return false;
}

bool InsideBGTrigger::IsActive() { return bot->InBattleground() && bot->GetBattleground(); }

bool PlayerIsInBattlegroundWithoutFlag::IsActive()
{
    Battleground* bg = bot->GetBattleground();
    if (bg && bg->GetBgTypeID(true) == BATTLEGROUND_WS)
        return static_cast<BattlegroundWS*>(bg)->GetFlagPickerGUID(bg->GetOtherTeamId(bot->GetTeamId())) !=
               bot->GetGUID();

    return bot->InBattleground();
}

bool PlayerHasFlag::IsActive()
{
    return IsCapturingFlag(bot);
}

bool PlayerHasFlag::IsCapturingFlag(Player* bot)
{
    if (bot->InBattleground())
    {
        Battleground* battleground = bot->GetBattleground();
        if (battleground && battleground->GetBgTypeID(true) == BATTLEGROUND_WS)
        {
            BattlegroundWS* bg = (BattlegroundWS*)bot->GetBattleground();
            // bot is horde and has ally flag
            if (bot->GetGUID() == bg->GetFlagPickerGUID(TEAM_ALLIANCE))
            {
                if (bg->GetFlagPickerGUID(TEAM_HORDE))  // enemy has flag too
                {
                    if (GameObject* go = bg->GetBGObject(BG_WS_OBJECT_H_FLAG))
                    {
                        // only indicate capturing if signicant distance from own flag
                        // (otherwise allow bot to defend itself)
                        return bot->GetDistance(go) > 36.0f;
                    }
                }
                return true;  // enemy doesnt have flag so we can cap immediately
            }
            // bot is ally and has horde flag
            if (bot->GetGUID() == bg->GetFlagPickerGUID(TEAM_HORDE))
            {
                if (bg->GetFlagPickerGUID(TEAM_ALLIANCE))  // enemy has flag too
                {
                    if (GameObject* go = bg->GetBGObject(BG_WS_OBJECT_A_FLAG))
                    {
                        // only indicate capturing if signicant distance from own flag
                        // (otherwise allow bot to defend itself)
                        return bot->GetDistance(go) > 36.0f;
                    }
                }
                return true;  // enemy doesnt have flag so we can cap immediately
            }
            return false;  // bot doesn't have flag
        }

        if (RealBgType(bot) == BATTLEGROUND_EY)
        {
            BattlegroundEY* bg = (BattlegroundEY*)bot->GetBattleground();

            // Check if bot has the flag
            if (bot->GetGUID() == bg->GetFlagPickerGUID())
            {
                // Count how many bases the bot's team owns
                uint32 controlledBases = 0;
                for (uint8 point = 0; point < EY_POINTS_MAX; ++point)
                {
                    if (bg->GetCapturePointInfo(point)._ownerTeamId == bot->GetTeamId())
                        controlledBases++;
                }

                // If no bases are controlled, bot should go aggressive
                if (controlledBases == 0)
                    return false; // bot has flag but no place to take it

                // Otherwise, return false and stay defensive / move to base
                return bot->GetGUID() == bg->GetFlagPickerGUID();
            }
        }

        return false;
    }

    return false;
}

bool TeamHasFlag::IsActive()
{
    if (!botAI->GetBot()->InBattleground())
        return false;

    Battleground* battleground = bot->GetBattleground();
    if (!battleground || battleground->GetBgTypeID(true) != BATTLEGROUND_WS)
        return false;

    BattlegroundWS* bg = static_cast<BattlegroundWS*>(battleground);

    ObjectGuid botGuid = bot->GetGUID();
    TeamId teamId = bot->GetTeamId();
    TeamId enemyTeamId = bg->GetOtherTeamId(teamId);

    // If the bot is carrying any flag, don't activate
    if (botGuid == bg->GetFlagPickerGUID(TEAM_ALLIANCE) || botGuid == bg->GetFlagPickerGUID(TEAM_HORDE))
        return false;

    // Check: Own team has enemy flag, enemy team does NOT have your flag
    bool ownTeamHasFlag = bg->GetFlagState(enemyTeamId) == BG_WS_FLAG_STATE_ON_PLAYER;
    bool enemyTeamHasFlag = bg->GetFlagState(teamId) == BG_WS_FLAG_STATE_ON_PLAYER;

    return ownTeamHasFlag && !enemyTeamHasFlag;
}

bool EnemyTeamHasFlag::IsActive()
{
    if (botAI->GetBot()->InBattleground())
    {
        Battleground* battleground = bot->GetBattleground();
        if (battleground && battleground->GetBgTypeID(true) == BATTLEGROUND_WS)
        {
            BattlegroundWS* bg = (BattlegroundWS*)botAI->GetBot()->GetBattleground();

            if (bot->GetTeamId() == TEAM_HORDE)
            {
                if (!bg->GetFlagPickerGUID(TEAM_HORDE).IsEmpty())
                    return true;
            }
            else
            {
                if (!bg->GetFlagPickerGUID(TEAM_ALLIANCE).IsEmpty())
                    return true;
            }
        }

        return false;
    }

    return false;
}

bool EnemyFlagCarrierNear::IsActive()
{
    Unit* carrier = AI_VALUE(Unit*, "enemy flag carrier");

    Battleground* bg = bot->GetBattleground();
    if (bg && bg->GetBgTypeID(true) == BATTLEGROUND_WS)
        return CanRespondToWsgCarrier(botAI, carrier);

    if (!carrier || !ServerFacade::instance().IsDistanceLessOrEqualThan(
                        ServerFacade::instance().GetDistance2d(bot, carrier), 100.f))
        return false;

    // Check if there is another enemy player target closer than the FC
    Unit* nearbyEnemy = AI_VALUE(Unit*, "enemy player target");
    if (nearbyEnemy)
    {
        float distToFC = ServerFacade::instance().GetDistance2d(bot, carrier);
        float distToEnemy = ServerFacade::instance().GetDistance2d(bot, nearbyEnemy);
        if (distToEnemy + 15.0f < distToFC)
            return false;
    }

    return true;
}

bool WsgEscortSeparated::IsActive() { return ShouldRegroupWsgEscort(botAI); }

bool WsgFlagStateChanged::IsActive()
{
    Battleground* bg = bot->GetBattleground();
    bool isWarsong = bg && bg->GetBgTypeID(true) == BATTLEGROUND_WS;
    if (!isWarsong || bg->GetStatus() != STATUS_IN_PROGRESS || !bot->IsAlive())
    {
        _initialized = false;
        _markerValid = false;
        _lastMarkerSampleMs = 0;
        return false;
    }

    BattlegroundWS* warsong = static_cast<BattlegroundWS*>(bg);
    GameObject* allianceBase = bg->GetBGObject(BG_WS_OBJECT_A_FLAG);
    GameObject* hordeBase = bg->GetBGObject(BG_WS_OBJECT_H_FLAG);
    bool allianceBaseReady = allianceBase && allianceBase->isSpawned() && allianceBase->GetGoState() == GO_STATE_READY;
    bool hordeBaseReady = hordeBase && hordeBase->isSpawned() && hordeBase->GetGoState() == GO_STATE_READY;
    uint8 allianceFlagState = warsong->GetFlagState(TEAM_ALLIANCE);
    uint8 hordeFlagState = warsong->GetFlagState(TEAM_HORDE);
    ObjectGuid alliancePicker = warsong->GetFlagPickerGUID(TEAM_ALLIANCE);
    ObjectGuid hordePicker = warsong->GetFlagPickerGUID(TEAM_HORDE);
    ObjectGuid allianceDropped = warsong->GetDroppedFlagGUID(TEAM_ALLIANCE);
    ObjectGuid hordeDropped = warsong->GetDroppedFlagGUID(TEAM_HORDE);
    WsgTeamAssignment assignment = context->GetValue<WsgTeamAssignment>("wsg team assignment")->Get();

    bool changed =
        !_initialized || _instanceId != bg->GetInstanceID() || _allianceFlagState != allianceFlagState ||
        _hordeFlagState != hordeFlagState || _alliancePicker != alliancePicker || _hordePicker != hordePicker ||
        _allianceDropped != allianceDropped || _hordeDropped != hordeDropped ||
        _allianceBaseReady != allianceBaseReady || _hordeBaseReady != hordeBaseReady || _role != assignment.Role ||
        _defenders != assignment.Defenders || _escorts != assignment.Escorts || _escort != assignment.Escort ||
        _escortIndex != assignment.EscortIndex || _baseDefender != assignment.BaseDefender ||
        _defender != assignment.Defender || _attacker != assignment.Attacker || _returner != assignment.Returner ||
        _committedAttack != assignment.CommittedAttack || _assignmentValid != assignment.Valid;

    // The same X/Y marker is sent to players requesting BG positions. Sample only for
    // assigned returners, and avoid interrupting their route for every small movement.
    if (!_initialized || _instanceId != bg->GetInstanceID())
    {
        _markerValid = false;
        _lastMarkerSampleMs = 0;
    }
    TeamId team = bot->GetTeamId();
    uint8 ownFlagState = team == TEAM_ALLIANCE ? allianceFlagState : hordeFlagState;
    ObjectGuid ownPicker = team == TEAM_ALLIANCE ? alliancePicker : hordePicker;
    bool returner = assignment.Valid && assignment.Returner &&
                    warsong->GetFlagPickerGUID(bg->GetOtherTeamId(team)) != bot->GetGUID();
    bool markerChanged = false;
    if (ownFlagState != BG_WS_FLAG_STATE_ON_PLAYER || !returner || ownPicker != _markerGuid)
    {
        _markerValid = false;
        _lastMarkerSampleMs = 0;
        _markerGuid = ownPicker;
    }
    if (ownFlagState == BG_WS_FLAG_STATE_ON_PLAYER && returner)
    {
        uint32 now = getMSTime();
        constexpr uint32 markerInterval = 5 * IN_MILLISECONDS;
        if (!_lastMarkerSampleMs || now - _lastMarkerSampleMs >= markerInterval)
        {
            _lastMarkerSampleMs = now;
            Player* enemyCarrier = ownPicker.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(bg->GetBgMap(), ownPicker);
            if (enemyCarrier && enemyCarrier->IsAlive() && enemyCarrier->IsInWorld() &&
                enemyCarrier->GetMap() == bot->GetMap() && enemyCarrier->GetTeamId() != team)
            {
                float x = enemyCarrier->GetPositionX();
                float y = enemyCarrier->GetPositionY();
                constexpr float markerReplanDistance = 50.0f;
                float dx = x - _markerX;
                float dy = y - _markerY;
                markerChanged = !_markerValid || dx * dx + dy * dy >= markerReplanDistance * markerReplanDistance;
                if (markerChanged)
                {
                    _markerX = x;
                    _markerY = y;
                    _markerValid = true;
                }
            }
        }
    }

    _initialized = true;
    _instanceId = bg->GetInstanceID();
    _allianceFlagState = allianceFlagState;
    _hordeFlagState = hordeFlagState;
    _alliancePicker = alliancePicker;
    _hordePicker = hordePicker;
    _allianceDropped = allianceDropped;
    _hordeDropped = hordeDropped;
    _allianceBaseReady = allianceBaseReady;
    _hordeBaseReady = hordeBaseReady;
    _role = assignment.Role;
    _defenders = assignment.Defenders;
    _escorts = assignment.Escorts;
    _escort = assignment.Escort;
    _escortIndex = assignment.EscortIndex;
    _baseDefender = assignment.BaseDefender;
    _defender = assignment.Defender;
    _attacker = assignment.Attacker;
    _returner = assignment.Returner;
    _committedAttack = assignment.CommittedAttack;
    _assignmentValid = assignment.Valid;
    return changed || markerChanged;
}

bool PlayerWantsInBattlegroundTrigger::IsActive()
{
    if (bot->InBattleground())
        return false;

    if (bot->GetBattleground() && bot->GetBattleground()->GetStatus() == STATUS_WAIT_JOIN)
        return false;

    if (bot->GetBattleground() && bot->GetBattleground()->GetStatus() == STATUS_IN_PROGRESS)
        return false;

    if (bot->IsDeserter())
        return false;

    return true;
}

bool VehicleNearTrigger::IsActive()
{
    GuidVector npcs = AI_VALUE(GuidVector, "nearest vehicles");
    return npcs.size();
}

bool InVehicleTrigger::IsActive() { return botAI->IsInVehicle(); }

namespace
{
constexpr float TOTEM_KILL_RANGE = 20.0f;
constexpr float GROUNDING_KILL_RANGE_RANGED = 30.0f;
constexpr float TOTEM_KILL_EXECUTE_PCT = 25.0f;  // the kill target below this keeps the global cooldown
constexpr float DECOY_RETARGET_RANGE = 40.0f;
constexpr int32 FEIGN_DEATH_RETARGET_MS = 3000;

// Instants (and the wand) cheap enough to spend on a totem; the first the bot knows, can pay for and reach wins.
char const* const TOTEM_KILL_SPELLS[] = {"ice lance",          "fire blast",          "earth shock",
                                         "frost shock",        "flame shock",         "moonfire",
                                         "arcane shot",        "icy touch",           "judgement of justice",
                                         "judgement of light", "judgement of wisdom", "shadow word: death",
                                         "shoot"};

// How `bot` kills `totem` right now: an instant / wand shot in `spell`, or an empty `spell` for a melee swing.
bool ChooseTotemKill(PlayerbotAI* botAI, Unit* totem, bool caster, std::string& spell)
{
    Player* bot = botAI->GetBot();
    float const distance = bot->GetDistance(totem);
    for (char const* name : TOTEM_KILL_SPELLS)
    {
        uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (!info || info->IsPositive())
            continue;

        bool const instant = !info->IsChanneled() && info->CalcCastTime(bot) <= 0;
        if (!instant && !info->IsAutoRepeatRangedSpell())
            continue;

        if (distance > info->GetMaxRange(false, bot) || distance < info->GetMinRange(false))
            continue;

        if (!ai::pvp::HasPowerForSpell(bot, info) || !ai::pvp::HasRunesFor(bot, info) ||
            !botAI->CanCastSpell(spellId, totem, true))
            continue;

        spell = name;
        return true;
    }

    if (!caster && bot->IsWithinMeleeRange(totem))
    {
        spell.clear();
        return true;
    }

    return false;
}
}  // namespace

Unit* FindPvpTotemToKill(PlayerbotAI* botAI, std::string& spell)
{
    Player* bot = botAI->GetBot();
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || PlayerbotAI::IsHeal(bot) ||
        bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || bot->IsNonMeleeSpellCast(false, false, true))
        return nullptr;

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* target = context->GetValue<Unit*>("current target")->Get();
    if (target && target->IsAlive() && target->GetHealthPct() < TOTEM_KILL_EXECUTE_PCT)
        return nullptr;

    bool const ranged = PlayerbotAI::IsRanged(bot);
    bool const caster = ranged && bot->getClass() != CLASS_HUNTER;

    Unit* best = nullptr;
    uint8 bestPriority = 0;
    for (ObjectGuid const& guid : context->GetValue<GuidVector>("possible targets")->Get())
    {
        if (!guid.IsCreature())
            continue;

        Unit* unit = botAI->GetUnit(guid);
        uint8 const priority = ai::pvp::EnemyTotemPriority(bot, unit, caster);
        if (priority <= bestPriority)
            continue;

        bool const grounding = unit->GetUInt32Value(UNIT_CREATED_BY_SPELL) == ai::pvp::GROUNDING_TOTEM_SPELL;
        float const range = grounding && ranged ? GROUNDING_KILL_RANGE_RANGED : TOTEM_KILL_RANGE;
        if (!unit->IsInMap(bot) || bot->GetDistance(unit) > range || !bot->IsWithinLOSInMap(unit))
            continue;

        std::string how;
        if (!ChooseTotemKill(botAI, unit, caster, how))
            continue;

        best = unit;
        bestPriority = priority;
        spell = how;
    }

    return best;
}

Unit* FindPvpDecoyRetarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (botAI->IsLegacyPvp() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        (!ai::pvp::IsInPvpCombat(bot) && !bot->InBattleground()))
        return nullptr;

    auto attackable = [bot](Unit* unit)
    {
        return unit && unit->IsAlive() && unit->IsInMap(bot) && unit->IsHostileTo(bot) &&
               bot->GetDistance(unit) <= DECOY_RETARGET_RANGE && bot->IsWithinLOSInMap(unit) &&
               bot->IsValidAttackTarget(unit) && !IsUnavailableCombatTarget(bot, unit);
    };

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* current = context->GetValue<Unit*>("current target")->Get();

    // Mirror Image: the images are decoys, the mage is the kill.
    if (Player* mage = ai::pvp::MirrorImageOwner(current))
        return attackable(mage) ? mage : nullptr;

    // Feign Death: keep hitting the hunter. A melee bot whose swing stopped re-engages the same target...
    if (ai::pvp::JustFeignedDeath(current, FEIGN_DEATH_RETARGET_MS))
        return PlayerbotAI::IsMelee(bot) && bot->GetVictim() != current && attackable(current) ? current : nullptr;

    // ...and a bot that dropped him for another target goes back.
    Unit* old = context->GetValue<Unit*>("old target")->Get();
    if (old && old != current && ai::pvp::JustFeignedDeath(old, FEIGN_DEATH_RETARGET_MS) && attackable(old))
        return old;

    return nullptr;
}

bool PvpEnemyTotemTrigger::IsActive()
{
    std::string spell;
    return FindPvpTotemToKill(botAI, spell) != nullptr;
}

bool PvpDecoyTargetTrigger::IsActive() { return FindPvpDecoyRetarget(botAI) != nullptr; }

bool PvpStoneformBurstTrigger::IsActive()
{
    constexpr uint32 SPELL_STONEFORM = 20594;
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !bot->HasSpell(SPELL_STONEFORM) || bot->HasAura(SPELL_STONEFORM) ||
        ai::spell::HasSpellOrCategoryCooldown(bot, SPELL_STONEFORM))
        return false;

    float const health = bot->GetHealthPct();
    if (health >= 70.0f)
        return false;

    uint8 const aiming = ai::pvp::CountEnemiesTargeting(bot, bot, AI_VALUE(GuidVector, "nearest enemy players"));
    return (aiming >= 2) || (aiming >= 1 && health < 50.0f);
}

namespace
{
constexpr float PVP_HEALER_OFFENSE_HEALTH = 80.0f;  // every group member (the healer included) at or above this
constexpr float PVP_HEALER_OFFENSE_MANA = 20.0f;    // the healer keeps this much mana for heals
}  // namespace

// Bench (old AI, 8 duels each vs Arms / Frost mage): Holy paladin, Resto druid and Holy priest lost 0-8 .. 1-7, dealing
// 1-1.5k damage a duel vs the mage: the healer-dps nodes (ACTION_DEFAULT) never outranked the "almost full" top-up heals
// (10.x) under steady pressure.
bool PvpHealerOffenseTrigger::IsActive()
{
    if (botAI->IsLegacyPvp() || !ai::pvp::IsInPvpCombat(bot) || !PlayerbotAI::IsHeal(bot, true))
        return false;

    if (bot->getPowerType() == POWER_MANA && bot->GetPowerPct(POWER_MANA) < PVP_HEALER_OFFENSE_MANA)
        return false;

    for (Player* member : ai::pvp::GroupMembersInRange(bot, sPlayerbotAIConfig.SightDistance, true))
        if (member->IsAlive() && member->GetHealthPct() < PVP_HEALER_OFFENSE_HEALTH)
            return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    return target && target->IsAlive() && target->IsPlayer() && bot->IsValidAttackTarget(target) &&
           !ai::pvp::IsPoorPvpTarget(bot, target, true);
}

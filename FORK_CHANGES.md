# Changes in this fork (branch `fable`)

mod-playerbots with the changes below, made for [mod-bot-tactics](https://github.com/FableLover222/mod-bot-tactics) by FableLover222. Use it with the AzerothCore fork `FableLover222/azerothcore-wotlk` (branch `fable`).

## Highlights

The class AI of stock mod-playerbots could not play PvP. The most important fixes in this fork:

- **Rank 1 talent spells at level 80:** abilities learned from a talent stayed at rank 1, so Mortal Strike, Holy Shock
  and Penance did a fraction of their damage and healing. Bots now learn every trainer rank.
- **Core attacks on cooldown:** Mortal Strike and Bloodthirst; Obliterate, Frost Strike and Heart Strike; Stormstrike
  and Lava Lash. Blood death knights put Heart Strike and Death Strike above Icy Touch.
- **Spells that were never cast:** Hammer of Justice and Repentance (paladin), Bash (druid), Intercept as a stun
  interrupt (Fury warrior).
- **Defensives:** Anti-Magic Shell and Hand of Protection fixed; Icebound Fortitude's trigger looked for a stun flag
  that does not exist; no Lay on Hands or Divine Shield under Forbearance; Deep Freeze respects its cooldown.
- **About 40 class AI bugs** in one audit: wrong spell and aura names, unregistered triggers and actions, defensives
  used while stunned, wrong targets.
- **Cast gate:** no casts out of range or without power, no death knight spells without runes, no harmful spells in
  Shadowform, no items the server refuses (potions in arenas).
- **PvP decisions:** one kill target instead of three selectors pulling apart; interrupts saved for a healer's heals;
  no dispel of minor chills; no light AoE when fighting two players; PvP trinket held on Sap and short roots.
- **Duels:** no buffs or heals on the duel opponent, no potions or Lay on Hands, no mounting mid-fight.
- **Class PvP behaviour for every class** (stance-aware warriors, rogue openers, totems, hunter traps and kiting,
  priest and paladin defensives) and PvP talent premades with a startup validity check.
- **PvE:** one-bot-per-cast interrupts of dangerous casts, Naxxramas and AQ40 strategies, item-level caps for
  generated gear.
- **Crashes:** cross-map zone lookups from map threads, a dangling pointer in interrupt timing.
- **Hooks for mod-bot-tactics:** the PvP brain can drive a bot instead of the engine; spec lock, gear and chat hooks.

## All changes (one line per commit, newest first)

- PlayerbotFactory::specLockedHook: locked bots refuse talents whisper changes
- RandomPlayerbotMgr: hourly talent repair only for random bots (it rebuilt the owner's companion Mia from a stale stored spec)
- StatsWeightCalculator: PvP healers prefer the healing PvP set (mp5 +0.5, priest spirit +0.2)
- fix(Ai/Death): a self-bot never runs the release / repop actions outside a battleground (chat, master packet, stuck paths)
- fix(Raid/Onyxia): only melee and tanks switch to whelps in phase 2, ranged keep Onyxia
- fix(Ai/Mount): battlegrounds drop the 60 s enemy-seen mount hold
- fix(Ai/Death): a self-bot never accepts a resurrection or revives / runs the real player's ghost
- fix(Ai/Death): a self-bot never auto-releases the spirit outside a battleground
- feat(Naxx): Grobbulus injection walk-out, Heigan dance and Thaddius polarity stand down under RaidEase
- fix(Talents): with the PvP dual-spec loadout, a picked spec goes to the PvE group and '<tree> pvp' picks '<tree> pve'
- feat(Mage): mages hand conjured food to the real players of their group
- fix(Raid/Naxx): Grobbulus melee get behind him, ranged kill the Fallout Slimes
- feat(Talents): a bot equips the best gear in its bags after a spec change
- fix(Raid/Naxx): Thaddius stays in the pet phase while no add is visible
- fix(Raid/Naxx): Thaddius add split, tank hold, gap jump, polarity sides
- fix(Raid/Naxx): Gluth tank swap both ways, chow handling, hunter/mage slows, positions
- fix(Raid/Naxx): Grobbulus injection carriers find a free spot, tank leaves clouds
- feat(Raid/Naxx): Patchwerk soaker off-tanks, melee behind boss with threat hold
- Bots never cast beneficial spells on their duel opponent (pending or active duel)
- Self-bot keeps the mount strategy after loading saved strategies (not in arenas)
- FreeBuffReagents: bots out of a group-buff reagent get 20 casts' worth instead of the single-target fallback (default on)
- BgClassRoles=3 (both sides) and Naxx PullGate on by default
- Naxx pull gate: bots gather inside Heigan's room before the pull; rescue locked-out bots (switch Playerbots.Naxx.PullGate.Enable, default off)
- SmoothMove: no facing heartbeat while a bot's movement spline runs (switch, default off)
- pvpgear whisper hook + equipLockHook for companion PvP mirror pieces
- feat(Ai/PvE): claim log shows the cast's interrupt flags
- fix(Ai/PvE): Death Knight interrupts share the one-bot-per-cast claim for listed dangerous casts
- fix(Ai/PvE): a bot that cannot reach the caster must not hold the interrupt claim (current-target path too)
- fix(Ai/PvE): interrupt claim only for a bot that can reach the caster with its interrupt
- Priest: rebuff hold off during arena/BG preparation
- feat(Ai/PvE): claim log shows whether the bot targets the caster
- feat(Ai/PvE): log PvE interrupt claims
- feat(Ai/PvE): interrupt listed dangerous casts (Conjure Flame Orb ...) by any bot, one per cast; kill priority entries
- feat(Factory): ApplyEnchantAndGemsNew keepExisting/onlySlot, autoenchant whisper command + hook, GearMaxItemLevel for companion upgrades
- feat(Core/BG): BG R1 class-aware roles, score-driven strategy, match discipline (all default off)
- feat(bg): BgSideConf.h - per-bot A/B overrides of BG logic switches for the BG bench (header only, no cost outside a bench run)
- fix(shaman): Heroism / Bloodlust in the open world and duels only vs >= 3 enemies (BotTactics.Heroism.WorldMinEnemies, 0 = off)
- fix(pvp): duel consumable ban - bandages allowed for all, healthstone allowed for warlocks only
- fix(pvp): no potions / healthstones / bandages and no Lay on Hands in a duel (configs BotTactics.NoDuelPotions / NoDuelLoH, default 1)
- fix(pvp): never trinket / Berserker Rage a Sap (all bots); config BotTactics.NoTrinketVsSap (default 1)
- fix(Factory): full randomize resets talents; repair broken talent builds of random bots
- feat(Bot/PlayerbotAI): chat command hook and pending check for the mod-bot-tactics brain
- feat(Factory): bandages of the bot's First Aid skill
- fix(hunter): Trueshot Aura goes up out of combat (priority 2.0 -> 19.0)
- feat(shaman): Restoration shaman casts Tidal Force ahead of the low-health heals
- fix(bots): resurrect actions walk to an out-of-range corpse again
- feat(stats): PvP offense weights for tank trees (SetPvpOffense)
- fix(pvp): free random bots no longer jump a group they would flee from, refresh mid-fight or Blink in panic
- chore(trace): engine trace tick line carries own HP / mana / target HP and a silence / school-lock probe
- feat(rogue): old-AI rogue puts Wound Poison on the main hand in PvP
- fix(pvp): mounted melee bot dismounts and closes in on an enemy player strafing round it
- feat(pvp): old-AI healers fight back when the group is topped up
- feat(warrior): PvP - AoE a rogue out of a fresh Vanish / stealth
- fix(bots): cast gate for pet spells, harmful spells in Shadowform and spells the caster's stun / silence forbids
- fix(pvp): no magic dispel of minor debuffs (Winter's Chill, chills) on a ranged teammate
- fix(mage): Deep Freeze respects its cooldown; Blink out of a stun needs the mana
- fix(paladin,druid): no Lay on Hands / Divine Shield under Forbearance, no Dash out of Cat Form
- fix(bots): cast gate also blocks out-of-range spell casts and death knight spells without ready runes
- fix(pvp): old-AI target stickiness - one kill target instead of three selectors pulling apart
- fix(pvp): interrupts on a healer are saved for its heals, not its damage casts
- fix(pvp): mage Spellsteal pacing - worthwhile buffs only, one per 8 s
- fix(duel): the duel opponent is always the enemy player target
- fix(pvp): no mounting mid-fight or in a duel; priest keeps Shadowform and holds re-buffs
- fix(mana): low/medium mana triggers fire at 0 mana; mage Evocates vs healers only
- fix(pvp): hold the PvP trinket / Every Man for Himself on roots and short controls
- fix(pvp): casters skip the separate "set facing" step in PvP combat
- feat(rogue): bots carry Wound Poison and Crippling Poison for the PvP brain
- fix(pvp): own-CC window - keep the CC'd target and precast instead of idling
- fix(duel): mage Blink stays inside the duel area; chasing an opponent at 36-46 yd from the flag is not clamped
- fix(warrior): Fury Intercept as a stun interrupt (casting healer / target / attacker at 8-25 yd), PvE + PvP
- fix(paladin): Ret burst Hammer of Justice no longer thrown into Blink / a ready PvP trinket
- fix(pvp): an enemy player selecting us is a threat at the full aggro range
- feat(bots): Playerbots.CastGate switch for the melee-reach / power cast gate (bench A/B)
- fix(pvp): faster old-AI PvP opener - enemy player trigger every tick, ranged aggro range, keep mount for the opener
- feat(bots): 'grind 2' / 'grind 3' widens the grind radius around the master 2x / 3x
- fix(druid): Bash never fired - shared stun-as-interrupt finder (ControlInterrupt.h), PvE + PvP
- fix(rogue): Tricks of the Trade range check measures the main tank
- fix(bots): no doomed casts out of melee reach / without power; engine trace for PvE instances
- fix(paladin): Hammer of Justice and Repentance were never cast - interrupts + Ret PvP CC (PvE + PvP)
- fix(dk): Mind Freeze / Strangulate on any casting attacker, Anti-Magic Shell vs boss magic (PvE + PvP)
- feat(bots): auto-dismount on hostile casts; GuildRepliesRate honoured for canned guild replies
- fix(pvp): duel engage + duel area + mount handling for PvP (bench v90-v102)
- fix(bots): spec strategies follow the active talent group for every class; rogue Rupture trigger
- fix(rogue): PvE rotation - spec strategy follows dual spec, Killing Spree / AR / BF, Rupture for HfB, Subtlety
- fix(movement): z-search in dungeons stays on the requested floor
- fix(pvp): cast gate - keep the reflect / grounding streak alive after the release
- fix(shaman): PvP - one maintenance totem drop per 12 s
- feat(debug): engine trace for bench (Playerbots.EngineTrace, off by default)
- fix(pvp): resolve heal target by GUID in InterruptTimingAllows (dangling m_targets pointer crash)
- fix(dk): Blood 'heart strike ready' below Pestilence / Blood Boil
- fix(items): no item use the server refuses (potions in arenas, potion lock)
- fix(factory): talent ranks - do not extend passives a talent rank teaches
- fix(shaman): Enhancement Stormstrike and Lava Lash fire on cooldown
- fix(dk): Obliterate, Frost Strike and Heart Strike fire on cooldown
- fix(dk): Blood rotation - Heart Strike and Death Strike above Icy Touch
- fix(rogue): no Expose Armor on players, Slice and Dice from 2 combo points
- fix(warrior): Mortal Strike and Bloodthirst on cooldown
- fix(factory): teach trainer ranks of talent abilities (rank 1 Mortal Strike / Holy Shock / Penance at 80)
- feat(arena): kill-target mode 3 (DPS first) for bench focus tests
- feat(brain): g_btBrainHook in PlayerbotAI::UpdateAI - mod-bot-tactics PvP brain can drive a bot instead of the engine
- feat(rogue): PvE stealth approach, openers, Sap and tank-aware opening
- feat(stage0): last executed action/trigger on PlayerbotAI, AI pause for scenario tests
- fix(conf): drop duplicated GearMaxItemLevel / RandomGearItemLevelBands block in playerbots.conf.dist
- feat(gear): progression item-level caps for generated bot gear
- feat(worldpvp): engage odds and outnumbered flee for free random bots
- fix(pvp): v61 hunter vs melee - no backpedal from a full-speed melee, fight it in contact
- Sell: deep clean on a player's "s vendor" (Playerbots.SellDeepCleanOnCommand)
- fix(pvp): v59 CC chain hold for every bot - no hard control on top of a running one
- feat(hooks): PlayerbotAI::keepLevelHook - level brackets skip bots it marks (war-band members)
- Config Playerbots.TellQuestProgress: optionally silence quest progress whispers
- feat(pvp): v55 nasty hunter - stop-and-go kiting on the auto-shot swing, Disengage toward the team, Scorpid/Chimera disarm, act inside Deterrence
- feat(pvp): v54 healer survival vs melee - offensive dispel discipline, Disc stands and heals, pet guards the healer
- conf(pvp): PvP premades from Icy Veins / Warcraft Tavern, BM PvP glyphs
- feat(pvp): glyphs by premade index, dual-spec PvP talent group support
- feat(config): startup check of the premade builds (points, rows, prerequisites, glyph slots)
- feat(pvp): v52 hunter constant movement vs melee, healer peels, Disc Flash Heal / SW:P fixes, own-CC discipline
- feat(pvp): v51 hunter video tactics - key-cast Silencing Shot + Readiness re-silence, pre-emptive Deterrence, re-trap, execute Snake Trap, pet Freedom/Cloak/Roar/recall, trinket holds
- feat(pvp): v49 hunter guides audit - Readiness burst/no waste, Aimed Shot on cooldown, Flare vs stealth, no arena Volley, SV fire traps, bm pvp glyph fix
- feat(pvp): v48 hunter/Disc audit - Hunter's Mark/sting dispel loops, Chimera Shot, Arcane Shot fix, pet Growl off, healer peels, Disc Flash Heal
- feat(pvp): Icy Veins audit - burst sync, healer lockouts, SW:D vs Polymorph, Shadow/Elemental/Balance fixes
- feat(pvp): shared PvP CC target finder - healer CC for every caster, Wyvern Sting, Blind/Sap, hunter trap tricks, trinket
- feat(pvp): caster comp fixes - healer priorities, PvP DoTs, early peels, kite after slow
- feat(pvp): hunter pet control, Feign Death tricks, trap chain, Deterrence/Readiness; ghoul on the enemy healer
- feat(pvp): no chain/AoE damage into our own team's breakable CC; kite fixes
- feat(pvp): PvP movement - melee rear orbit, angled validated kiting, hunter dead-zone play
- feat(pvp): safe hubs for world PvP + deadlock breakers for the reflect/grounding/CC reflexes
- Rogue PvP round 4 (TuanHA routine ideas, WotLK subset)
- feat(pvp): aura categories - cleanse ASAP, do-not-dispel UA, do-not-heal, own CC, immunities
- fix(pvp): Tremor/Earthbind/Grounding hold their totem slot in PvP (Resto shaman totem loop)
- feat(pvp): cross-class PvP reflexes (reflect/grounding, totems, decoys, CC landing, interrupt timing)
- Arms warrior PvP round 5
- Arms warrior PvP round 4 (Warcraft Tavern guide + bench telemetry)
- feat(bench): per-bot legacy PvP switch (v22 class logic) for A/B arena benches
- Arms warrior PvP: stay in Battle Stance, stop stance churn
- fix(pvp): 2-target light AoE off when fighting players (Arms spent rage on Cleave/TC/SS/Demo instead of MS in 2v2)
- fix(pvp): round 3 from bench telemetry - PvP medallion no longer burned as boost trinket; cures held while partners are low (PvP); Abolish Disease recast fix; Holy Lay on Hands vs Forbearance/DP ordering; Resto Shaman Earth/Water Shield self-swap loop; rogue keeps stealth for opener; ghoul Gnaw cooldown; Unholy Scourge Strike priority + no Death and Decay on 1 target; Mass Dispel priority
- feat(pvp): round 2 vs Icy Veins guides - casters/healers (curses, Destro Corruption, Fel Dom pet, Soul Link, Slow, Arcane PoM, Evocation safety, Disc PI on partner, Inner Focus, Desperate Prayer, Earthbind, Maelstrom heal, Shamanistic Rage, Barkskin/Roots, Holy HoJ peel, Divine Plea safety) and melee/hunters (Intimidating Shout peel, Piercing Howl, Spell Reflection w/ shield, Sub rogue Hemo/Premed/Ambush/Rupture, defensive Vanish, Feign Death vs CC, Scare Beast on ferals, Aimed Shot MS, DK Mind Freeze priority, Grip/Strangulate interrupt, Death Coil kited, Ret HoW/AoW Exorcism/AW in melee, Feral Berserk/Pounce/FF)
- feat(pvp): class PvP behaviour for all classes (Arms stance-aware Pummel/Intercept/Disarm/Hamstring + no Sunder in PvP; Rogue opener/Cloak/Evasion/Dismantle/Shadowstep/Dance/Prep; Druid powershift, Lifebloom focus; Shaman Grounding/Tremor/Purge/Earth Shield focus/Frost Shock; Mage nova/CoC/kite/barrier/Ice Lance; Affli kill-target dots, Coil/Fear/Howl/Exhaustion/kite, Drain Life; Priest Scream/Mass Dispel/Fear Ward/offensive dispel/shield focus/Horror/Dispersion; Hunter Scatter->Freezing Arrow/Master's Call/Wing Clip+Disengage/kite/Viper; Ret AoW heal/SoR/Sacred Shield/Repentance(yields to bt pvp)/Cleanse CC; Holy DF/HS; Frost DK KM/Deathchill/HC; Chains of Ice; AMZ; Forbearance+AW lockout), PvpUtils helpers
- feat: PlayerbotAI::forceActiveHook (external always-active list)
- fix: class AI audit - ~40 fixes across all classes (wrong spell/aura names, unregistered triggers/actions, defensives usable while controlled, wrong targets), missing healer/CC/interrupt basics, base fixes (PvP trinket outside arena, EotS flag carrier, solo battle strength, guild invite, chat triggers); IBF-stunned trigger disabled (no stun flag in DBC)
- feat(pvp): DK + Holy Paladin defensives (AMS fix, IBF/Lichborne/Death Pact, Strangulate/Gnaw/Death Grip, HoP fix, HoSac, DS/DP, Aura Mastery, Beacon/Sacred Shield in PvP), PvpUtils
- AQ40/Viscidus: special logic off when AQ40.Viscidus.Simple
- fix(AQ40/Viscidus): rank-1 frost spam with own mana/range checks, pre-stage melee before freeze, chase-based shatter walk-in, toxin avoidance only when inside a cloud, phase diagnostics
- feat(AQ40): port lathcf 0016 (Twins, Huhuran, C'Thun) + new Viscidus strategy; re-enable party member to protect (Pain Suppression / BoP on party)
- feat: open-world PvP assist - enemy players fighting a group member join the bot's attackers list
- feat: bots led by a real player never start world PvP on their own (still defend the party and assist)
- fix(crash): no cross-map zone lookups from map threads; defer level-up teleport to the world thread
- fix(Arena): restore LoS chase for the focus target; add armor-first target mode 2
- feat(Arena): composition-aware focus target mode (ArenaCoord.TargetMode=1) with per-bot hook
- feat(Arena): team focus target, leash and PvP trinket use in arena

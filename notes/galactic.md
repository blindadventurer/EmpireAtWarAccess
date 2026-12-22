# Galactic map and the story campaign: campaigns, moves, pending battle, planet abilities, corruption, black market

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

- Classic campaigns in FoC (2026-11-29): FoC data holds CAMPAIGNS_MAIN.XML (Main_Campaign_Empire,
  Main_Campaign_Rebel, set Full_Scripted_Campaign) and the STORY_PLOTS_CAMPAIGN_EMPIRE/REBEL plots,
  but CAMPAIGNFILES.XML does not load it; New Campaign starts a hard-coded std::string
  "Full_Story_Campaign_Underworld" (static at +A118C0, init +12FC0). The New Campaign dialog
  (IDD_MAIN_CAMPAIGN_DIALOG) only has difficulty radios: "Empire at War" and "FORCES OF
  CORRUPTION" are title texts (IDC_CAMPAIGN_DIR2 / IDC_CAMPAIGN_DIR).
- Campaign list (2026-11-29, research/foc_data/config/DATA/XML/CAMPAIGNFILES.XML loads
  Underworld_GC, Underworld_Story, Multiplayer, Tutorial, Underworld_Tutorial; names via the new
  dev command "text KEY"): story "Zann Consortium Story Campaign"; Galactic Conquest maps, each for
  Zann Consortium, Rebels or Empire, in sort order: Heart of the Maw, Clusters, Rim World
  Conflict, Gateways, Equal Footing, Origin of Corruption; "Tutorial 8 - Crime Lord Unleashed
  (Zann Consortium)". Tutorials 1-7 are not listed in FoC (Is_Listed false).
- Galactic story goals (2026-11-29, Ghidra + live): ADD_OBJECTIVE (story reward, +456970 case)
  adds to the objective vector of a mode (+326460, vector at obj+0xB8, the same 0x50-byte
  element as mode+0x158 in battles); on the galactic map of the Zann campaign that vector stays
  empty: the goals are only in the holocron (Tab) and in "TASK:" tutorial lines.
- Planet ability drop (release, Ghidra 2026-11-29): drop handler +3D2900; can-use check
  +398670(unit, planet) (unit +0x100 behaviour list, ability kind 6); a unit that carries others
  (+0x337 != -1: the TRANSPORT behavior, not the team one, which is +0x348; PDB, 2026-12-23) is
  checked through its members (+397BF0: unit+0xC8 -> +8 vector); story veto +326A30(mode+0xA0,
  unit, planet, 0); event: operator new +769C58(0x158), SpecialAbilityEventClass ctor +4B4210,
  +4B5320 sets kind 1 / planet id +0x13C / unit id +0x140, outgoing queue add +3B01F0(&+B2ED18,
  ev). Execute +4B4D70 kind 1 -> +3A00B0(unit, planet) "activate_deployed_ability". Defiler =
  UNDERWORLD_SABOTEUR (team UNDERWORLD_SABOTEUR_TEAM); its type +0x1A98 abilities:
  Saboteur_Galactic_Stealth, _Galactic_Sabotage, _Corruption (CorruptionAbilityClass, Apply_Effect
  +52B160: human -> dialog, AI -> random pick), _Limited_Spy, _Remote_Bomb_Attack.
- Black market (release, Ghidra 2026-11-29): Activate_Black_Market_Dialog +3C6680; CommandBar
  +0x28E8 vector of 0x10-byte entries (+0 BlackMarketItemClass*, +8 price float, +0xC already owned), +0x2908 the
  unit while open; Buy_Black_Market_Ability +3CAF30(CB, index); close +3D24B0(CB). Slice dialog
  (tech slicing) next to it: +0x28C0 vector, +0x28E0 unit, choose +3E4450.
- Corruption requirements (release, Ghidra + live 2026-11-29): +523780 credits, +5237B0
  earlier corruption missions (choice +0x24 type, +0x28 count), +523810 planet, +523950 units
  (choice +0x10 unit types, +0x18 count, +0x20 how many; out param: how many the player has at
  the planet). Perform_Corruption +52BF50 fails silently (a "no" sound) when one is missing.
  Shola racketeering: 3 UNDERWORLD_DISRUPTOR_MERC (Merc Assault Squad), mission requirement
  INTIMIDATION x1. Local player: +294A70(&PlayerList +A16FD0) id, +294BC0(&PlayerList, id).
- Corruption dialog (CommandBar, live 2026-11-29): +0x2B28 vector (array +0x2B30, count
  +0x2B38) of 0x68-byte CorruptionChoiceProperties (+0 type, +4 credits float, +0x48 briefing
  key std::string), +0x2B40 unit id, +0x2B44 info only, +0x2B48 planet, +0x2B58 active.
  Select_Corruption_Choice +3DE390(CB, index); close +3CEAB0(CB). Type 0 = INTIMIDATION, 3 =
  RACKETEER (text keys TEXT_CORRUPTION_HONOGHR_STORY_*); name table at +86D1A8 (NONE,
  INTIMIDATION, PIRACY, KIDNAPPING, RACKETEERING, CORRUPT_MILITIA, BRIBERY, BLACK_MARKET,
  BONDED_CITIZENS): the other values HYPOTHESIS in that order.
- CommandBar +0x2150 is not a planet in a battle: reading it as one faulted (caught) in the dev
  "galaxy" command; read it only on the galactic map.
- Galactic objects (Lua, live 2026-11-29, Heart of the Maw, Empire): a fleet (GALACTIC_FLEET) and a
  ground company have the planet as parent (Get_Parent_Object == Get_Planet_Location); ships and
  hero teams have the fleet, a company's units the company. A fleet in hyperspace has no parent
  and no planet. "мои силы" / F4 list fleets (also "в пути") and armies.
- Galactic moves: MoveObjectToObjectEvent did nothing for a hero on a planet (the player sent
  Emperor Palpatine, 2026-11-29). The game's own story route works: Lua Assemble_Fleet({units})
  then fleet.Move_To(planet) (STORY_CAMPAIGN_UNDERWORLD.LUA); live: Palpatine left Corellia in a
  new GALACTIC_FLEET, parent none, in hyperspace. Under it AssembleFleetClass sends
  FleetManagementEvent (callers_i). Move_To moves ONE jump: its block (MovementBlockStatus::
  Advance sends MoveObjectToObjectEvent per jump) goes on only when IsFinished() is asked, as
  BlockOnCommand (PGBASE.LUA) loops. Live: fleets sent Corellia -> Felucia and Kashyyyk all stopped
  at Kuat, the first jump. The core keeps the blocks in Lua global EawAccessMoves and asks every
  second (orders watcher -> GalaxyPumpMoves), speaking "Прибыли к планете X". Re-sent the stuck
  ones by dev; arrival NOT yet seen (game paused). Existing fleets have Move_To and Invade (type check only);
  F4 offers "Вторжение" when every chosen force is a fleet over the same enemy planet (fleet.Invade per fleet, NOT yet tested).
- Pending galactic battle (2026-11-29, live at Felucia): not a GUI dialog but command bar
  components (pending_battle_shell, choice_button_left / _right). Component table in release
  .data: entry = name string pointer, click logic at +0x18 (choice_button_left +A213C8 -> +347580
  Click_Tactical_Battle, no use of its argument; choice_button_right +A21410 -> +347850
  Click_Autoresolve, reads only component id +0xA8 == 0x236; b_retreat +A1B620 -> +346AE0).
  Pending test: +28AF00(&GameModeManager +B153E0) returned 1; multiplayer test +28AF60 0. The mod
  announces "Битва у планеты X" (planet from a Lua heuristic: own fleet with an enemy) and takes
  Enter (fight) / Shift+Enter (auto-resolve) / Home. Announce proven live; the choice NOT yet
  pressed.
- Fleet move: MoveObjectToObjectEvent (ctor +3AF290, Init +3AF450 ids at +0x48/+0x4C), as
  Move_Specific_Object +3BF20 sends it. Not yet tested in galactic.

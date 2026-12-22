# Notebook: Star Wars: Empire at War (Forces of Corruption)

## Game

- Name: STAR WARS Empire at War: Gold Pack (Empire at War + Forces of Corruption)
- Store and install folder: Steam, app 32470, build 15987880,
  S:\SteamLibrary\steamapps\common\Star Wars Empire at War (find-game.ps1, 2026-11-28)
- Main executable: corruption\StarWarsG.exe (Forces of Corruption, the one every big
  mod runs on); base game GameData\StarWarsG.exe. Launchers: corruption\swfoc.exe,
  GameData\sweaw.exe (runme.dat / runm2.dat name them).
  - FoC StarWarsG.exe: 12,428,800 bytes, SHA-256 07daeeaec9d1e751383b1db3f5847b6c66f68785440a6c52c87b85f723d018a4,
    PE TimeDateStamp 2024-10-04 17:19:15 UTC (the October 2024 patch, Steam's last).
  - EaW StarWarsG.exe: 11,511,808 bytes, SHA-256 635d119a3ea17b2c0393fb612c627caa25e5e742d66d898ad2e14245dab03332.
- Build proven on: FoC StarWarsG.exe 1.121.13.7360 (TimeDateStamp 0x67002393), Steam build 15987880, 2026-11-28.
- 32 or 64 bit: 64-bit (PE32+ x86-64; Petroglyph's 64-bit port of 2023-11-20).
- Engine family: native-custom
- Engine and version: Petroglyph Alamo engine (2024 64-bit build), Lua 5.0.2 embedded,
  Direct3D 9, Miles Sound System 64, Bink 2, Intel TBB.
- Anti-cheat or DRM: none found. Only steam_api64.dll; no .bind section (no SteamStub);
  no anti-cheat files in the folder.

## Stages

- Session checks 2026-12-23: 1 installed and loads: release 0.1.0 started from the launcher 00:51, works;
  2 hot reload and dev server: exist (dev builds, deploy.ps1); 3 no spoilers: not rechecked;
  4 Ghidra: done 2026-12-23: classes named (RTTI), research/ghidra-symbols.json holds the proven
  names (137 functions, 52 structs, 27 globals), applied and spot-checked, ghidra-names.json
  refreshed (notes/engine.md, "Names in Ghidra"); 5 English: done 2026-12-23;
  6 background driving: dev mode exists, not rechecked.
- Release 0.1.0 (2026-12-23): mod and launcher in English and Russian, installer, README, package
  built and installed in the game; the player played it 2026-12-23, three faults fixed after it
  (notes/test-log.md); published on GitHub 2026-12-23 as v0.1.0: notes/release.md.
- Shared core for Empire at War + Forces of Corruption (the player's choice 2026-11-29, like
  Middle-earth Access): IN PROGRESS.
  - Details (done, next, field offsets): notes/shared-core.md.

- Recon (game-recon): done 2026-11-28, verdict feasible (see Decisions).
- Injection (inject): done 2026-11-28 (two launches through Steam, probe line both times)
- Speech (speech): done 2026-11-28 (Prism 0.18.2 x64, backend NVDA, "Мод доступности загружен." -> Success)
- Screen text (screen-text): menus done 2026-11-28; on 2026-11-29 the quit / options / skirmish /
  battle end / load / retry / loading / story summary / tutorial / campaign advanced dialogs were
  fixed by Claude alone (dev). Story texts: character lines, hints, the opening crawl, advisor
  notices (loader v3 hook).
- Scanner (scanner): in use in battles since 2026-11-29 (player); categories enemies, own, others,
  points, goals (story highlights and objective names), all.
- Production and reinforcements: F2 (galactic, tactical, pads), F3 (skirmish reserve, space calls,
  campaign orbit), all tested by the player 2026-11-29.
- Galactic: planets, F4 army menu (moves through the game's own fleet commands, invasion),
  pending-battle choice, goal planets; tested by the player 2026-11-29.
- Abilities (Э) and objectives (Ъ, goals): built and proven by Claude 2026-11-29; not yet tested by
  the player.
- Story campaign (Zann, 2026-11-29, Claude alone in dev mode): mission 1 to its end, mission 2
  galactic tutorial (build a Defiler, move it, corruption), Honoghr intimidation battle won,
  Shola racketeering done; next "Corrupt Mandalore using PIRACY". Planet abilities (F4 End),
  the corruption menu, holocron reading, battle outcome and E retreat built on the way; none
  yet tested by the player.
- Autowalk (autowalk): not needed as a separate stage: Ctrl+End / Shift+End use the game's own move
  and attack orders.

## Decisions

- 2026-11-28 verdict: FEASIBLE, with better footing than Age of the Ring: full
  official symbols (StarWarsI.pdb), a proven public DLL hook on our exact exe
  (FoCAPI), an embedded Lua API with hundreds of game commands, no DRM/anti-cheat,
  64-bit (official Prism binaries fit).
- Target: Forces of Corruption (corruption\StarWarsG.exe), since every big mod needs it.
- 2026-11-28, the player: "take the most interesting and stable mods". Chosen, in this
  order (all rated 5 stars on the Workshop, checked 2026-11-28):
  1. vanilla FoC (the base every test starts from);
  2. EaWX: Thrawn's Revenge (most active: updates in 2026 up to 16 Nov);
  3. EaWX: Fall of the Republic (same team and Lua framework deepcore, so one support
     layer serves both; last update 24 May 2026);
  4. Republic at War (another team, AnakinRaW of AlamoEngine-Tools; updated 3 Apr 2026).
  Left for later: Empire at War Remake (frozen since 2023-08, team disbanded) and
  Awakening of the Rebellion (frozen since 2024-08): stable but no longer developed;
  the generic layer may already work on them.
  Reason: the mod reads names, texts and objects from the game at run time, so it is
  generic; only mod-specific mechanics (EaWX government, loyalty, eras) need extra work.
  The mods update their data monthly but never the exe, which our hooks depend on.
  Disk: about 63 GB for the three, S: has 556 GB free (C: only 50 GB).
- Route (proposed, the player to confirm):
  1. Loader DLL by proxy: chosen 2026-11-28 Ultimate ASI Loader x64 as winmm.dll (coexists with
     other ASI mods; powrprof.dll left free for FoCAPI), hot reload of the core DLL and a dev
     server (player's rule 2026-11-25). Done and proven, see Proven facts.
  2. Bridge to the game's own Lua: hook lua_open, register our C functions, run Lua
     chunks on the game thread from the dev server (Find_All_Objects_Of_Type,
     Get_Position, Get_Owner, FindPlanet, Find_Path, Move_To, Attack_Target,
     Select_Object, Get_Credits...).
  3. Engine functions by PDB name, mapped to StarWarsG by Ghidra Version Tracking:
     GUIDialogManagerClass (gadget focus, listbox, text), CommandBarClass (Build_Item,
     Select_Planet, Next_My_Planet, Merge_Fleets, Encyclopedia_* texts, tooltips),
     the 57 *EventClass player orders (ProductionEventClass, FleetManagementEventClass,
     InvadeEventClass, ReinforceEventClass, TacticalBuildEventClass, MoveToPositionEventClass...).
  4. Development may run StarWarsI.exe (names = addresses, console, luadebug), the
     release must run on StarWarsG.
- The accessible mod launcher as a separate window (the player, 2026-11-29): notes/launcher.md.

- 2026-12-23, the player: publish the mod on GitHub with a README, an installer and the launcher;
  English first; the player tries the build before it is published; a post later (notes/release.md).

## Mod keys (2026-11-28)

The player: the camera block (PageUp, PageDown, Home, End) is ours; keep Space (cinematic
camera) and the unit / ability keys (letters, Ctrl/Shift/Alt + letters) for the game. Never
Insert, CapsLock, numpad.
- Every mod key by screen: notes/keys.md.

## Game folder changes

All in S:\SteamLibrary\steamapps\common\Star Wars Empire at War\corruption, added 2026-11-28, no
game file replaced (no backups needed):
- winmm.dll: Ultimate ASI Loader 9.7.4 x64 (its dinput8.dll renamed). StarWarsG.exe imports
  WINMM.dll; winmm is not in KnownDLLs; no other winmm.dll was there. swfoc.exe does not import it.
- scripts\EawAccess.asi (the loader)
- scripts\EawAccess\ : EawAccessCore.dll, prism.dll, live\ (copies of the core made at run time),
  third-party\prism\ (mpl-2.0.txt, NOTICE), third-party\ultimate-asi-loader\LICENSE.txt
- scripts\EawAccess.log (written by the mod)
- since 2026-12-23 installed by our installer (scripts\EawAccess\install.txt): also
  scripts\EawAccess\launcher\ (the launcher), README, licences, scripts\EawAccess.setup.log, and the
  desktop shortcut "Empire at War Access". The installer's "remove" takes all of it away.
To undo by hand: delete winmm.dll, scripts\EawAccess.asi, scripts\EawAccess.log and the scripts\EawAccess folder.

2026-11-29, the player's choice: the official 1C Russian localization over 28 game files in both
GameData and corruption (Text, speech and SFX megs, config/patch2 megs, ship .txt files, runme
files identical). Backups of every replaced file: language\english in the project folder (1075 MB).
To undo: tools\language.ps1 en (game closed). Planned: corruption\Mods\UFCP_RU (tools\ufcp_ru.ps1).

## Pitfalls
- The game pauses its simulation while its window is not active (GetCurrentTime stayed 0 and
  the command bar planet list stayed empty until the player focused the game).
- tools\meg.py: a backslash inside a heredoc broke the Python string; use chr(92).
- No strings/pdbparse on this machine: tools\strs.py-like extraction and
  tools\pdb_publics.py (own MSF reader) are used instead.
- Python on Windows reads a Git Bash path like /c/Users/... as C:\c\Users\...: a test made the empty
  folder tree C:\c (only empty folders); the safety check refused to remove it, the player may
  delete it. Pass Windows paths (cygpath -w) to Python.
- Pitfalls of one feature are in its notes file.

## Open questions
- 2026-12-23, to hear in the fixed release build: in Remake's Galactic Conquest F2 orders say "в
  производстве"; no "Кинокамера включена" over menus; whole credits. English speech for a minute.
- NEXT SESSION (2026-11-30, to test in game): Remake 5.0 [Re]Arena: Mos Eisley as Empire, the hero recruitment zone in the scanner and Vader in its F2 list;
  the map list hiding maps without [Re]; victory-point milestones and the score on X (a [Re]Conquest map);
  no raw TEXT_ keys or loading-screen placeholders; FotR wave lines not repeating;
  End unit info without "===="; launcher: unsubscribe, download speech in the background, F2.
  The player declined a "mods loaded" announcement in game: the launcher says it.
- LATER (the player, 2026-11-30): turn the launcher into an accessible Workshop browser for other
  Steam games with mods, once it is debugged here. Generic already: catalog, required items,
  subscribe and download through a game's steam_api64.dll, sizes, updates. Per game: how mods are
  launched (here STEAMMOD/MODPATH lines), language files, categories.

- Black market menu (galaxy.cpp): built from Ghidra, not yet met live. Ghidra: the black market
  ability (Tyber Zann, Urai Fen: BlackMarketAbilityClass, "must despawn the owner") fits only a
  planet whose corruption is BLACK_MARKET (+61AAD0: type 6); entry +8 = price float. Survey
  2026-11-29 with the Defiler (corruption menu at each planet): Kamino offers Black Market (1300)
  but needs 2 PIRACY operations (1 done, Mandalore); Nal Hutta offers Kidnapping (1000, allowed);
  Kessel needs IG-88. Next: a second piracy, then black market on Kamino, then Tyber or Urai
  there, End, buy Full Salvo Synchronization.

- A fleet sent by F4 to MANDALORE_STORY during the piracy story (2026-11-29 10:36) waited at
  the planet's position (no planet, Move_To ignored) until that story mission ended, then entered
  orbit and fought. Now the move pump says once, 90 s of game time after the order, "Силы всё
  ещё в пути к планете X ..." (galaxy.cpp PumpMovesNow); Lua checked by dev, not yet met live.
- Objective names vs. object names: "Space Station" was PIRATE_ASTEROID_NON_VICTORY ("Pirate
  Asteroid Base"); now an objective naming a station/base makes enemy stations/bases goals
  (scanner.cpp AddGoals). Built, NOT yet proven in a battle.

- Reinforcements in land battles (the player, 2026-11-28: units built in barracks wait to be
  landed with R on special points). Leads: ReinforceEventClass::Init(int transport/reinforcement
  id, Vector3) in the PDB, GameObjectManagerClass::Get_Reinforcement_Type(int,int),
  GameObjectTypeClass Reinforcement_Enabling_Radius / Prevention_Radius, CommandBarClass::
  Click_Reinforcement_Pane_Button / Update_Reinforcements_Display. Plan: list pending
  reinforcements, find the nearest legal point (own reinforcement point or units, away from
  enemies) and send the game's ReinforceEvent; one key lands the next unit.
- Fleets on the galactic map (the player: units are dragged to planets): send the game's own
  fleet move event (FleetManagementEventClass / MoveToObjectEventClass) instead of dragging.
- Tactical production (F2 on a selected factory): code path Build_Tactical_Item +2E5340 is in,
  not yet tested in a battle.
- Scanner distances are game units, "north" = +Y: HYPOTHESIS until checked against the screen.

- Does StarWarsI.exe (debug kit, Feb 2026) match StarWarsG.exe (Oct 2024) closely
  enough for Version Tracking? Test: Ghidra Version Tracking, FoCAPI did it.
- Can orders be given while the game is paused in single player (galactic and
  tactical)? Test in game with the dev server.
- Default key bindings of the game, to keep mod keys off them (and off Insert,
  CapsLock, numpad). Test: read KeyboardClass / the keyboard options dialog live.
- Where Steam puts Workshop downloads: S:\SteamLibrary\steamapps\workshop\content\32470
  expected (no such folder yet, nothing subscribed on 2026-11-28).
- Russian text: a fan translation exists? The mod's own phrases will be Russian anyway.

## Notes files

Read the notes file of a feature before working on it; search all of notes/ before calling something unknown.

- notes/shared-core.md: the shared core for EaW + FoC: gameaddr tables per exe, EaW RVAs ported, the field-offset step.
- notes/engine.md: mod layout (loader, core, Lua addresses, build), injection proof, game thread, Lua states and wrappers, game text, RTTI, hot reload, dev mode, computer use, static recon of the exe and the PDB, names in Ghidra.
- notes/resources.md: debug kit and PDB, FoCAPI, AlamoEngine-Tools, OpenEAW and other references, game data extraction, the search for existing access work.
- notes/mods.md: big Workshop mods and the chosen ones, UFCP, Remake 4.0/5.0, story and Vader in mods, Galactic Active Pause, and how the access mod handles Remake maps, heroes, victory points and repeated screen text.
- notes/language.md: the 1C Russian localization (installed), UFCP's Russian text, Russian translations on the Workshop, the game's languages.
- notes/launcher.md: the launcher v1-v6 (mod list, languages, Workshop catalog, downloads, unsubscribe), the game's own mod picker, command line, Workshop accounts, sizes and download states.
- notes/keys.md: every mod key by screen (menus, scanner, galactic, F2, F3, F4, abilities, helper, objectives), the game's default bindings and built-in commands.
- notes/menus.md: menu gadgets and event handlers, pressing by MessageCallback, list and combobox reading, fixed dialogs, skirmish setup pitfalls.
- notes/battle.md: real selection, orders and status, cinematic camera, retreat, build pads in the scanner, space battle facts.
- notes/production.md: galactic and tactical production, availability and refusals, build pads, unit info, reserve and reinforcements (skirmish, space, campaign), skirmish income.
- notes/abilities.md: ability data of types, Activate_Ability, locked abilities and the black market item.
- notes/objectives.md: objectives in battle, story intros, advisor and tutorial texts, opening crawl, Galactic Conquest goals.
- notes/galactic.md: campaigns and story goals, galactic objects and moves, pending battle, planet abilities, corruption, black market.
- notes/release.md: languages of the mod (phrase tables, language.txt), package, installer and its tests, how to publish.
- notes/crashes.md: each crash with cause and fix.
- notes/test-log.md: one entry per in-game test, newest first.

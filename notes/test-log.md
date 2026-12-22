# Test log

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

- 2026-12-23 Claude, no game start: release v0.1.0 published; installer tests all pass, GitHub included; log collecting on the real game 0.7 s.
- 2026-12-23 00:51-01:37 player, release 0.1.0 from the launcher: Remake 5.0 (two land skirmishes, Galactic
  Conquest) and UFCP (Galactic Conquest, space battles), 46 minutes, no crash, no error line, every
  line spoken through NVDA. Worked: start phrase, menus, [Re] map filter, scanner, orders, F2, F3, F4.
  Found: every galactic order in Remake said "игра не начала производство" (false, notes/production.md);
  the cinematic camera line cut off the first menu item; credits spoken with a fraction in Remake.
  Fixed and installed the same day, not yet heard. Left: a campaign named "___// The Old World \\___" and
  the unnamed "game type list" are read raw. Game in Russian: English speech not heard yet.
- 2026-12-23 Claude, no game start: installer on game copies (all checks pass but the GitHub one), release 0.1.0 installed in the game, launcher window read by --uidump. The game itself not started yet.
- 2026-11-30 03:28 player: Remake 5.0 skirmish, Land, map "(7) [Re]Conquest: Temple Run", Empire vs AI: menus, build lists, scanner and orders worked;
  "slightly strange". Log: raw keys TEXT_MAIN_MENU / TEXT_SINGLE_PLAYER_GAMES_MENU_TITLE spoken as titles;
  loading screen read "current planet name. Name 8 ... Name 0";
  advisor score "============= Victory Points ============= Team 1: 0/800(+0) ..." spoken 37 times.
  Fixed (deployed, not yet heard): IsPlaceholderText in menu.cpp, SubtitleLine now Tidy + SubFresh.
  The player found no heroes to hire.
- 2026-11-30 03:20 player: subscribed to Remake 5.0 (3689306867) from the launcher; Steam downloaded 9.75 GB, 35.5 GB on disk, done 03:25. The player asked why 35 GB was listed but about 9 downloaded: compression; wording fixed.
- 2026-11-30 02:53-03:12 player: Fall of the Republic 1.5 from the launcher (STEAMMOD=1976399102, text/voice ru): building, units, orders, abilities, Delete attack-move and guard worked ("приятно, фундаментальные вещи сразу доступны").
  Log: the mod's wave screen lines ("Current Wave: 1", "Remaining Enemy Units: 5") spoken ~120 times each (re-added several times a second), End unit info read "====TRAITS====" rules.
  Fixed: SubFresh/SubFlush in objectives.cpp (a text only when not on screen for 20 s;
  number-only changes at most every 8 s, newest value), Tidy in unitinfo.cpp (runs of = - _ * ~ # become a sentence break).
  Deployed, not yet heard.
- 2026-11-30 02:37 player: subscribed to Fall of the Republic (1976399102) from the launcher catalog; downloaded 02:41. Subscribe path works.
- 2026-11-29 ~22:40 player: launcher start with Steam arguments: sound works; UFCP text English, voice Russian. Launcher v2 with text/voice languages built, not yet tried.
- 2026-11-29 22:19 player: first start from the launcher with UFCP: game ran with UFCP, no sound, Sound button disabled; launcher fixed to pass Steam's LANGUAGE/NOARTPROCESS/IGNOREASSERTS.
- 2026-11-29 13:03-13:30 Claude: after the Shola retreat the game kept starting new Shola land
  battles (the invading fleets stayed in orbit with their invasion); moving them to Ryloth by F4
  stopped it. A Defiler move to Hypori was refused at once, but the pump said "Прибыли к планете
  Hypori" before "Игра не отправила силы": fixed, the pump now says "arrived" only when the
  fleet's planet is the target (or the fleet merged and is gone). Not re-tested live.

- 2026-11-29 12:55-13:02 Claude (dev mode back on; the player was awake): Shola invasion by F4
  ("Вторжение"), land battle, F3 landed Tyber (TYBER_ZANN_PASSENGER is his land unit) and MDUs.
  Э on Tyber: "Bribe Enemies, Tyber Zann, готово, по врагу"; Enter: "Bribe Enemies: по Hutt
  Mercenary, 310"; 39 s later the bribe went into recharge and a HUTT_SWAMP_SPEEDER was ours:
  the menu cast on the nearest suitable enemy works in a campaign battle. Then E: "Отступление:
  войска уходят" (code 0) against a dozen Hutt pod walkers; back on the map.

- 2026-11-29 08:20-09:15 Claude alone (dev mode): Zann mission 1 (prison escape) driven to its end
  with the helper's orders (Lua Attack_Target/Move_To toward ScannerGoals, the blocked-path rule
  to the rioting prisoners); the game went on to the galactic map of mission 2. There: holocron
  read (fixed: recap lines were missing), Defiler built by F2 (TASK: Build a Defiler done), sent
  by F4 to Honoghr (marked "цель задания" from the TASK line), End used its planet ability, the
  corruption menu read both options, intimidation chosen, the Honoghr battle (mission 3) loaded;
  its briefing and the three objectives were read.
- 2026-11-29 09:15-10:12 Claude alone: Honoghr first try lost (the driver let Urai Fen fight,
  he died; the game went back to the map with no window -> battle outcome line added). Second
  try: army attacked camps, Urai kept back with stealth, then Urai alone killed Malinth: won.
  Story: "racketeering on Shola". Racketeering silently refused (needs 3 Merc Assault Squads
  -> requirements now spoken). Mercs sent, Hutt fleet battle: retreat by the game's
  coordinator, then 6 fighter squadrons won the Shola space battle (mod driver), mercs and a new
  Defiler sent, racketeering done. Next story task: "Corrupt Mandalore using PIRACY".
- 2026-11-29 10:12-10:57 Claude alone: Mandalore piracy (Defiler sent, corruption menu said
  "можно", Tyber's space mission loaded; briefing + 3 objectives read). Nothing was highlighted:
  the scanner now lists the story's STORY_TRIGGER_ZONE objects as "Скрытая точка сюжета" (zones
  our units already stand in are skipped) and the helper (Shift+Ъ, "всеми войсками") led 15
  ships there. The "Space Station" of the objective was the Pirate Asteroid Base (name did not
  match). Station objective done, then the Keldabe prototype came out; with one Skipray left
  Tyber's frigate died: lost. E retreat answered code 1 (refused, no voice line). Retry prep:
  4 frigates ordered, the game took 1 (mod said "игра не начала производство" for 3; the
  game's hint: station level limits ships). Fleet of 7 sent to Mandalore sat at the planet's
  coordinates with no planet for 18 min: OPEN, see Open questions.
- 2026-11-29 11:00-11:33 Claude alone: Mandalore piracy retried: helper/scanner goals listed
  the Pirate Asteroid Base (new station/base rule proven), all ships but Tyber attacked it, then
  the Keldabe: won ("Бой выигран", Tyber intact). The stuck fleet then entered Mandalore orbit by
  itself (the story held it until its mission ended) and lost the orbital battle (15 pirates vs
  7). Story: the Sith artifact talk, then "Remnants of the Death Star: TASK: Take a fleet
  including Tyber Zann to Yavin 4" (holocron read; F4 marks Yavin 4 as the goal). Tyber + 3 new
  ships sent; the route met Nal Hutta (Hutt base + fleet): lost. Going on needs a much bigger
  fleet (station upgrades). Ability menu in these space missions: Full Salvo and Sensor Jamming
  were never ready (game's Is_Ability_Ready false too), so no cast was possible there.
- 2026-11-29 11:30-11:50 Claude alone: station level 4 ordered and 3 frigates + 4 squadrons
  built by F2 (then the population cap stopped orders). A lone frigate met Nal Hutta first: E
  retreat answered 2 at once ("too early"), 0 twelve seconds later, and the frigate left.
  Whole fleet (6 forces with Tyber) then lost at Nal Hutta (Hutt asteroid base). Campaign stops
  at "Take a fleet including Tyber Zann to Yavin 4" until a bigger fleet or another route.

- 2026-11-29 07:05-08:20 night work by Claude alone (dev mode, game WINDOWED, player asleep): ability menu (Vader Force Crush cast on an AT-ST, Take Cover toggled);
  quit / options / skirmish / battle end / load / retry / loading / story summary dialogs fixed;
  Zann campaign mission 1: objectives, goals category, Attack_Target on door consoles, crawl, character lines and hints read;
  Galactic Conquest goal planets; F1 help.
  Two crashes of Claude's own making (07:09 reload race, 07:28 sprintf buffer), both fixed.
  Not tested by the player yet.

- 2026-11-29 ~06:25 Felucia land battle (invasion by F4 worked): only Emperor Palpatine landed; F3 said the reserve was empty (skirmish list). Fixed: F3 reads the orbit list (6 companies seen).

- 2026-11-29 ~06:00 player: fought the Felucia space battle (Enter on the pending prompt worked, attack-move used) and won; ground armies wait in fleets over Felucia.

- 2026-11-29 ~05:50 galactic: player: 12 forces sent to Felucia with F4 arrived; the battle panel was unreadable. Claude: found the panel buttons, the mod now says "Битва у планеты Felucia" (heard in the log) with Enter / Shift+Enter.

- 2026-11-29 ~05:17 galactic (Heart of the Maw, Empire): player: F4 send of Emperor Palpatine did nothing (MoveObjectToObjectEvent). Fixed with Lua Assemble_Fleet/Move_To; Claude sent Palpatine to Kashyyyk by dev, he left in a fleet.

- 2026-11-29 ~04:20 space skirmish: player: F3 calls ships (works); End read the scanner object, not the group-number selection; bought hero/upgrade said "conditions not met". Fixed both (reasons checked live by Claude, End by selection not yet tested).

- 2026-11-29 ~02:50 space skirmish: player: building on the station works; R says "choose reinforcements".
  Claude: built ships wait in the reserve;
  mod F3 landing in space refused by the game's place check (fixed with the game's own check, not retested);
  F2 now follows a group-number selection (not retested).

- 2026-11-29 ~02:37 player, space skirmish (Rebels): could not build or hire; the station was a "pad" in the scanner and F2's menu closed at once. Claude fixed pads/stations/pad menu (core generation 25) and checked by dev while paused; station production waits for the player's test.

- 2026-11-29 ~02:00 player: Shift+End order to the screen centre works. Claude then: the cinematic mode read 3 (movie camera on) in that battle, status key speaks it; arrows not tested live (game paused, window inactive).

- 2026-11-29 ~01:20 player: Kyle Katarn built but F3 said the reserve was empty -> wrong offset (+0x300 of the PDB); fixed to +0x2C0; Claude landed a T2-B by F3 (dev).
- 2026-11-29 00:41-01:11 skirmish (Dathomir, Rebels): player: scanner works, but buildings could not be selected and F2 found nothing;
  fixed (scanner listed the build pads; tactical lists from the factory type; the game's own select).
  Claude (dev): Infantry Platoon and T2-B ordered, turret on a pad ordered and seen building, real selection of a factory proven.

- 2026-11-28 23:52 player: menus by keys from the main menu to a Galactic Conquest (Heart of the Maw, Empire): all read; bug: radio buttons Easy and Medium both said selected (fixed, not retested). Claude then: planets, F2 build menu, ordered Stormtroopers twice (dev server).

- 2026-11-28 22:34 launch 1 (Steam, FoC): probe line, speech heard by the player, main menu reached; dev server, Lua and hot reload checked by Claude.
- 2026-11-28 22:38 launch 2 (Steam, FoC): probe line again, speech heard, Lua answers; no crash in the Application log.
- 2026-11-29 18:10 Claude via dev nav (quiet mode, player watching): every list in skirmish setup (type, 8 player rows: player, faction, color, team;
  map), its Advanced dialog (victory conditions),
  Galactic Conquest setup (map, side, difficulty) and Advanced (auto-resolve),
  Options (sound, video resolution list browsed only, advanced video, mods, keyboard, game),
  tutorials, load game: open, browse, choose, Escape all worked;
  fixed: faction list, color list position, hidden difficulty labels in Game options, empty hint list, mods list name, plurals.
- 2026-11-29 18:25 Claude via dev nav (quiet): Tab/Shift+Tab (player rows as one stop, map list), End -> Начать игру, PageDown/PageUp buttons, Right on a list says Enter, Enter closes with "выбрано, список закрыт"; skirmish slots restored.
- 2026-11-29 18:28 player: game crashed in the skirmish setup (+26F161) after Claude's dev tests of slot boxes; fix built and deployed with the game closed, not yet tested.
- 2026-11-29 player: menus click well with the gadget-event route (sounds, no crash).
  Asked: close the build menu after a pad order (done: OrderOnPad closes it, says "меню постройки закрыто"), and hide built pads from the scanner until the structure is destroyed (done: the scanner's Lua drops a pad whose Get_Build_Pad_Contents is set;
  checked live by Claude: 15 of 17 own pads built, only the 2 empty ones listed, the structures still listed as own).
  Pad subcategory 4 renamed "вражеские площадки".
  Not yet checked: a pad while its structure is still being built (HYPOTHESIS: Get_Build_Pad_Contents returns the unfinished object), and a pad coming back after its structure is destroyed.
- 2026-11-29 player asked for better attack orders; chose Delete = attack-move and guarding after the order.
  Done (scanner.cpp AttackMoveToCurrent, ScannerWatchTick): Delete makes the selected units Attack_Move the scanner's object (an enemy itself, anything else its position);
  after Delete and Ctrl+End orders the mod checks once a second: enemy target gone, or half the units within 300 of the point -> every unit alive gets Guard_Target(its own position), speech "Цель уничтожена ...
  Отряд охраняет позицию" / "Отряд на месте"; 5 min timeout; Shift+End / Ctrl+Shift+End cancel the watch.
  Checked live: Attack_Move, Guard_Target, Attack_Target exist on own infantry (userdata).
  NOT yet tested as orders in game. Declined for now: auto-defence of idle units under fire.

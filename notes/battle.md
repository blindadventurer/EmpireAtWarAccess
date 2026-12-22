# Battle: selection, orders, scanner and pads, cinematic camera, retreat, space battle facts

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

## Battle facts (2026-11-29, live in a skirmish, Rebels on Dathomir)

- Structures stand on build pads: the pad (X_BUILD_PAD, same display name) is the Lua parent of
  the structure; only the structure is selectable. The scanner shows structures, hides occupied
  pads, and lists free pads and reinforcement points under "точки".
- Real selection: GamePlayUIClass::Select_Object release +3A1B0 (ui, obj, add, sound) on
  TheGamePlayUI +A60DF0 (selection DynamicVector at +0x40: array +0x48, count +0x50); returns 1.
  Lua Select_Object did NOT make the command bar take a factory. GameObjectWrapper +0x60 =
  GameObjectClass*.
- Orders and status (2026-11-29, see the header of src\core\orders.cpp): unit cap functions
  max +2AC5C0, current +2ABA70, weakened +17D070 (only returns 0 in
  this build, a body shared by many functions; Ghidra 2026-12-23) (GameObjectManager = active mode +0x18) read
  9 / 5 / 0 live; MoveToPositionEvent (0x60, ctor +3ACEE0, Init +3AD330, flags 4 move, 5
  attack-move, +8 queued) moves the selection (TheGamePlayUI +0x50 = selection count); screen
  centre to ground +3BB2D0 (land) read (2282, 3269). Attack notifications: LandModeClass /
  SpaceModeClass vtable slot 76 (+0x260) = +3BA180 / +4D8AE0 (mode, attacker, victim), swapped
  by the core (restored in CoreStop). The move order and the attack jump are NOT yet seen in a
  running game (the game was paused).
- Cinematic camera (2026-11-29, debug kit disassembly + release Ghidra + live): global
  CinematicsManager = release +B27A10 (Lua End_Cinematic_Mode command, LuaEndCinematicMode vtable
  +897EE0 slot 10 = +542020: lea rcx,[+B27A10]; call End_Cinematic_Mode +2CBB80). CinematicMode
  at +0x37C in release (+0x3BC in the debug build; both End_Cinematic_Mode test == 4, clear it):
  0 none, 1 scripted, 2 unit preview, 3 movie, 4 story. Space = game command 0x4E: key-down holds
  the shot, key-up Init_Movie_Mode or, in mode 3, Toggle_Movie_Mode (next shot: galactic tour,
  hero clash, bombing run, interesting object). Escape (Handle_Key_Down) ends modes 2-4. Read live
  3 while the player had left the battle with it on; the status key then said "Кинокамера
  включена". In battle there are no active GUI dialogs (dev "dialogs": 0), so the menu navigator
  does not take the arrows. End_Cinematic_Mode from the mod NOT yet run live.
- Game selection: TheGamePlayUI +0x40 DynamicVectorClass<GameObjectClass*> (array +0x48, count
  +0x50), live: elements' RTTI GameObjectClass, owner id +0x58 = 0 = local player id.
- Retreat codes seen: 0 accepted, 1 refused in the Mandalore piracy mission, 2 refused in the
  first ~10 s of a battle (accepted 12 s later).
- Retreat (release, Ghidra 2026-11-29): retreat button logic +30E1B0 (space) / +30D5D0 (land)
  -> +340920(mode+0x30 retreat coordinator, player id, 1), 0 = accepted, 3/4/6 = refused.
  A retreat counts as a lost battle; the battle end dialog must still be closed (Enter on
  Return to Galactic) or the galactic map stays paused.
## Space battle facts (2026-11-29, live in a space skirmish, Rebels)

- Pads, land and space, are the types whose name ends in _PAD or has _PAD_ (XML: Rebel_Build_Pad,
  Skirmish_Build_Pad_*, *_Build_Pad, Bunker_Pad, Skirmish_Outpost_Pad, Mineral_Extractor_Pad,
  Defense_Satellite_Laser_Pad / _Missile_Pad). The old rule "starts with SKIRMISH_" was wrong: it
  made the stations (Skirmish_Rebel_Star_Base_1..5) and the land mining facilities
  (Skirmish_Ground_Mining_Facility_*) pads, so F2 on the own station opened a pad menu.
- Space pads carry the Structure category (land pads none) and start NEUTRAL; behavior CAPTURE_POINT,
  Capture_Point_Radius 550, 10 s, then TACTICAL_BUILD_OBJECTS (SPACEBUILDABLESSKIRMISH.XML). Live list
  on the map: 11 Defense Satellite Build Sites (Laser 875, Missile 700, Ship Repair 750 credits), 6
  Asteroid Mining Facilities.
- The station (Skirmish_*_Star_Base_N) comes in the Capital category; the scanner files it under
  buildings. Its skirmish list gave 5 choices (X-wing Squadron 500 first).
- Ground_Ion_Cannon and Ground_Empire_Hypervelocity_Gun of a space map stand at z = -4400 (on the
  planet, both at the same point): the scanner says "на планете, не достать".
- Fixed the same day: the pad menu closed itself 0.14 s after F2 (its idle timer was not started,
  so the key-up looked like 10 s of silence). Proven by dev: the pad menu stays open, Enter on a
  neutral pad is refused with the reason. NOT yet proven: production from the station (the game was
  paused, window inactive, so the command bar could not take the selection).

# Production, unit info and reinforcements (F2, F3, End), galactic and tactical

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

- Galactic + production (2026-11-28, live in the player's Heart of the Maw campaign as Empire):
  see the header of src\core\galaxy.cpp for every address. Select_Planet fills
  CommandBar BuildableList; Can_Produce_Object over the 3,345 types gives the full list
  (13 items on Kuat: AT-ST, TIE mauler, Stormtroopers 60, ... Space Station Level 4 4800);
  Build_Item(cb, type index) ordered Stormtroopers (credits -60 each time).
- Unit descriptions exist in the game (2026-11-29). XML tag table of GameObjectTypeClass in the
  release exe (entries {tag name ptr, parser kind, field offset}, around RVA 0xA2C000; full dump in
  research/gameobjecttype_tags_foc.txt): Text_ID +0x120, Max_Speed +0x37C, Tactical_Health +0xDCC,
  Shield_Points +0xDD4, Company_Units +0x950, Squadron_Units +0x970, Encyclopedia_Text +0x1880,
  Encyclopedia_Unit_Class +0x18B0, Encyclopedia_Good_Against +0x1938, Encyclopedia_Vulnerable_To
  +0x1950, Population_Value +0x2124; all equal the debug PDB fields minus 0x40. XML (config.meg):
  Rebel_X-Wing_Squadron: TEXT_TOOLTIP_X_WING, TEXT_ENCYCLOPEDIA_CLASS_FIGHTER, good against
  TIE_Fighter TIE_Bomber TIE_Prototype, 5 X-Wing members (health 60, shields 20, speed 4.0);
  AT_AT_Walker: TEXT_TOOLTIP_ATAT, class HEAVY_WALKER, health 1000, speed 0.5. The 1C text file
  translates these tooltips (TEXT_TOOLTIP_X_WING "Многоцелевой истребитель...").
  Good/vulnerable lists hold type NAMES, resolved by the type table (+0xF8 name).
- Tactical production: CommandBar +0x2042/+0x2048 follow the selection a frame later.
  Factory/pad type lists of buildable types: type +0x9B8 (campaign), +0x9D0 (skirmish); pairs of
  (FactionClass*, MultiNameReference) 0x28 bytes; PlayerClass +0x68 = faction. Tactical cost:
  Lua Find_Object_Type(n).Get_Tactical_Build_Cost(). Build_Tactical_Item ordered Infantry Platoon
  (-320) and T2-B Tanks (-1100): accepted. T2-B tanks never appeared on the field or in the
  reserve within ~5 game minutes (HYPOTHESIS: unit cap); PlayerClass +0x2C0 lists them.
- Availability in battle (the player, 2026-11-29: the menu said "Заказано" for Obi-Wan, who needs
  a higher command center level): TacticalBuildQueueClass check release +497140 (queue =
  PlayerClass +0x3A0, type, factory, 0) = the game's own test (factory list, build limits, cost
  and time, tactical prerequisites type +0xA18/+0xA20); no credits. The menu marks the rest
  "недоступно" and puts them last; Enter refuses them. Credits: PlayerClass +0x70 (float). After
  an order the mod waits 0.7 s and says "в производстве" only if the credits dropped by at least
  half the cost, else "игра не начала производство" (since 2026-12-23 also when the count in
  production rose: "Pay_As_You_Go" below). Proven on the Rebel Command Center: C-3PO
  and R2-D2, Kyle Katarn, Technology Level 2 available; Han Solo, Obi-Wan, Luke, Yoda, Garm Bel
  Iblis, Technology Level 3 not. Begin_Production +496A20 takes the credits and plays the type's
  "build started" speech on success.
- Build pads: Request_Build_New_Object +42EDF0 (pad behavior 0x29 from pad vtable +0x10, pad,
  type, local player id from +294A70) built an Anti-Vehicle Turret on an own Rebel Build Site
  (credits -850, turret seen under construction).
- Landing rules (2026-11-29, PDB ReinforceEventClass::Execute and GameObjectManagerClass::Reinforce):
  one event = one company with its landing transport; no cooldown; only the unit cap is checked
  (the faction's "unit cap reached" sound). A batch of two T2-B sent while the game was paused
  (inactive window) landed when it resumed. Events wait in the outgoing queue during a pause.
- Reinforcements PROVEN 2026-11-29 (skirmish): the reserve is PlayerClass +0x2C0 in the release
  build (PDB +0x300; Add_Skirmish_Reinforcement release +27FAD0 appends there), array +0x2C8,
  count +0x2D0. Units from factories and heroes from the command center wait there (the T2-B
  tanks "never appeared" because they were waiting). ReinforceEvent (ctor +403AB0, Init +404100
  (event, id, Vector3*)) with id = type name CRC (type +0xEC; +0xF0 is the table index) landed a
  T2-B next to the own reinforcement point: reserve 5 -> 4, one tank on the field. Campaign
  reserve (persistent units from orbit): not done.
- Space reserve (2026-11-29, debug kit TacticalBuildQueueClass::Service + ReinforceEventClass::
  Execute, live): ships built at the station go to the same reserve (+0x2C0) as on land (only
  upgrades and station levels appear at once; X-wing and Y-wing were seen waiting there). The
  same ReinforceEvent brings them (Space_Reinforce), but the executor first asks the mode's
  Can_Land_Reinforcements (SpaceModeClass vtable +8792F8 slot +0x280 = release +4D6FD0: (mode,
  player id, Vector3*, type, skip_checks=false, true)): not fogged, no blocking object, inside
  the map, free hyperspace lane. A place 450 units from the station was refused (reserve stayed
  2). The core now asks +4D6FD0 itself on rings 500-2500 around own objects and sends only
  accepted places; the query returned 6 places live. Landing with it NOT yet seen in game.
- Skirmish income (game XML, config\DATA\XML, 2026-11-29): space: station 30 per 10 s (level 1)
  to 55 per 18 s (level 5); Asteroid Mining Facility pad (Mineral_Extractor_Pad, capture: own
  ships within 550 for 10 s) -> extractor 850 credits, 35 s, +200 per 10 s; it offers Increased
  Supplies L1 250 (x1.2) and L2 500 (x1.4). Land: command center +45 per 5 s; Mineral Processor
  pad -> processor 800, 25 s, +75 per 5 s; Ground Mining Facility pad (capture radius 150, 5 s)
  -> facility 1300, 35 s, +125 per 5 s; Increased Production L1/L2 (x1.2/x1.4) listed on the
  galactic mining facility (skirmish menu not checked). Upgrades/levels appear at once; units go
  to the reserve (Behaves_Like 0x65 test in TacticalBuildQueueClass::Service).
- Galactic and campaign battles: units come from the fleets (persistent list,
  ObjectPersistenceClass::Get_Reinforcements, used by Space_Reinforce / Reinforce when not
  Is_Multiplayer_Tactical_Game); the mod's F3 reads only the skirmish list: not done there.
- Why the builder refuses (release Ghidra of +497140, live 2026-11-29): counts +281C70 ever built,
  +281DF0 existing incl. reserve, +281AC0 in production (player, type, team flag), limits at type
  +0x880/+0x884 (at once) and +0x888/+0x88C (ever), prerequisites +0xA18/+0xA20. Live on the
  Rebel station: Han Solo "уже есть", Improved Weapons L1 "уже сделано", Enhanced Shielding L2
  "сначала нужно: Enhanced Shielding Level 1". Read-only calls on the game thread, no fault.
- F2 and End follow the game's selection when it is newer than the last scanner key that chose
  something (End/Home only read); F2 then reselects it with the game's own select and retries
  0.4 s later so the command bar takes it. Needs the game running (paused when inactive). Not yet
  tested by the player.
- Campaign-battle reserve (2026-11-29, Felucia land battle, release ReinforceEvent::Execute +403CB0
  and Space_Reinforce +2BF2D0 in Ghidra, live): Is_Multiplayer_Tactical_Game +28AFB0 false ->
  the event id is a galactic object id (Get_Parent_Mode_Object_By_ID +28AA50 (&GMM, mode, id),
  type by Get_Original_Object_Type +3973B0). The list: Get_Parent_Mode_Persistent_Objects +28AAA0
  (&GMM +B153E0, active mode) -> ObjectPersistenceClass; +0x40 ReinforcementsByPlayer hash_map,
  element list head +0x48, size +0x50; node next +0, key +0x10, ids array +0x20, count +0x28;
  landed = 0x3FFFFF. Read live for player 1: TIE mauler, AT-ST x2, Stormtroopers, Veers, Boba
  Fett (6). F3 and the status key use it; landing from it NOT yet seen.
- Pay_As_You_Go (2026-12-23, the player's Remake 5.0 log and its Gameconstants.xml): true there, false
  in UFCP: the game takes the cost little by little while it builds (about 90 credits per 0.5 s with
  several orders), so the credits check called every order of the Remake galaxy a failure (26 false
  "игра не начала производство", while the starbase then answered "сейчас нельзя" and the credits fell).
  VerifyOrder now also compares +281AC0 before and after the order: in the galaxy it adds up both
  queues of every planet of the player (+401AC0: object +0xD0 data pack, arrays +0x10/+0x18 and
  +0x28/+0x30, entry type at +8), in a battle the player's queue (+4975B0) (read in Ghidra). Not yet
  heard in the game. The log line "build: verify" gives both counts. GameConstants field +0x320 (tag table).

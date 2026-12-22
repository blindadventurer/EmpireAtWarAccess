# Workshop content mods (UFCP, Remake, EaWX...) and how the access mod handles them in game

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

- Big content mods, Steam Workshop by subscribers, checked 2026-11-28:
  - Empire at War Expanded: Fall of the Republic (id 1976399102), 479,772 subs, 20.5 GB,
    Clone Wars, updated 2026-05-24.
  - EaWX: Thrawn's Revenge 3.5.1 (id 1125571106), 470,847 subs, 26.7 GB, post-Endor,
    9 factions, "new and updated content monthly", updated 2026-11-15/16.
  - Republic at War (id 1129810972), 305,164 subs, 15.9 GB, updated 2026-04-03.
  - Empire at War: Remake 4.0 (id 1770851727), 301,811 subs, 22.2 GB, last 2023-08-20
    (team disbanded, submods continue).
  - Awakening of the Rebellion 2.11.9 (id 1397421866), 173,090 subs, 20.8 GB, 2024-08-25.
  - EaWX: Revan's Revenge 0.5 (KotOR era), early.
  All are Forces of Corruption mods, launched with STEAMMOD=<id> or from Options > Mods.
- Re-checked 2026-11-29 (Workshop by all-time subscribers): top 5 unchanged (Thrawn's Revenge,
  Fall of the Republic, Republic at War, EaW Remake, Awakening of the Rebellion); then The Clone
  Wars 4.0, Battlefront Commander, Old Republic at War, Awakening of the Clone Wars, Age of
  Legends, Rise of the Mandalorians, Revan's Revenge. NEW: "Empire at War: Remake 5.0 [OFFICIAL]"
  (id 3689306867, The Dutchman) is in the year's trending list: the Remake lives again.
  Vanilla+ / QoL: Unofficial FoC Patch (1548018187), z3r0x's FoC Addon (3104461401), Ultimate
  Empire at War (1968507491), Phoenix Rising, Ultimate Galactic Conquest CE, Unit Cap Mod,
  Infinite Unit Cap, Enhanced AI (ModDB). Classic EaW story campaigns inside FoC: "EAW Campaigns
  & GC to FOC Conversion" (3117300873); also Enhanced Campaigns Mod (1250740881, removes FoC units
  in its EaW version). The year's trending list is mostly submods of Thrawn's Revenge / FotR.
- Mod list for the player: "Моды Empire at War.html" in the project folder (112 mods since the second pass with the year's trending pages; first pass 55 mods with
  Workshop links, made 2026-11-29 from the public GetPublishedFileDetails API, data in
  research\mods\details.json, generator tools\make_modlist.py + tools\extra_mods.py). Russian translations exist on the Workshop: Thrawn's Revenge 3800822158, Fall of the Republic 1.5 3782280625. Remake: 4.0 last updated
  2023-08-19 ("nearly 9000 new audio files": the sound mod the player remembered); 5.0 OFFICIAL
  (3689306867) updated 2026-06-07, a public test build, "likely last", one developer left;
  Remake 3.5 Revisited (2894927178) updated 2026-11-29; Remake Reforged (3372762649) 2026-01-30.
- UFCP (Unofficial FoC Patch, 1548018187; GitHub AlyMar1994/UFoCP, readme and changelog in
  research/mods/ufcp, about 590 fixes): v2.3.0 (2026-08-13) merged cha20202's "EAW Campaigns &
  Conquests to FOC Conversion": the EaW Empire/Rebel story campaigns and GCs come with UFCP via
  the Galactic Conquest menu. Also restores lost voice lines (Veers, Fett, Antilles, Piett,
  Consortium advisor) and many sounds. Best first mod for the player.
- Remake (2026-11-29, Steam API descriptions in research/mods/remake_desc.json): 4.0 = "legacy",
  its author recommends submods (Clone Wars Holdouts 2794270450, targets 4.0.91; Galaxy in Conflict
  Ground Overhaul 3553154402); 4.0 audio overhaul about 9000 files. 5.0 PTB: "easier to pick up
  than 4.0", skirmish Free mode (AI off, build anything) and Encounter mode, reworked AI, "no
  crashes known", likely last. CWH has a "Sandbox" GC "designed to help you learn Remake's
  mechanics".
- Galactic Active Pause (3819157144): Pause key pauses the galactic map, orders still work while
  paused (fleets, production, troops); works with data mods. Very useful for a blind player.
- Story and Vader (2026-11-29, Workshop descriptions in research/mods/details.json + FoC data): vanilla FoC
  has the Zann story campaign (Vader appears, STORY_UNDERWORLD_ACTII_M07_LAND.LUA); the EaW Empire campaign
  plays Vader (STORY_EMPIRE_ACTI_M02_LAND.LUA), reachable via UFCP / "EAW Campaigns & Conquests" (Vader in
  all its GCs, TIE and SSD forms). EaWX TR/FotR: no linear campaign, GCs with era-based story events
  (TR set after Endor). FotR has Vader: submod 373970019 "Vader will spawn on Coruscant as normal".
  RaW: Clone Wars GC scenarios. AotR: GC with a mission system; its submod "Rise of the Empire"
  (3447786229) is a linear Empire campaign Order 66 -> Endor. Old Republic at War: skirmish only.
- List now 137 mods incl. "Другие вселенные" (Stargate, Halo, Mass Effect, Star Trek, BSG,
  WH40K, SciFi At War, Signalis, Galaxy of the Dead).
- Remake 5.0 maps (its text file, 2026-11-30): only maps with the [Re] tag work (TEXT_SKIRMISH_HINT).
  Vader on land: [Re]Arena: Mos Eisley / All Stars (Arena_Recruitment_Zone_Dark_Side: Mara Jade, Apprentice, Vader 1500 credits limit 1, Palpatine...),
  [Re]Battle: Endor, Scarif Citadel, Mos Alamos, Bespin Platforms, Autumn Fields, Winterscape (army building first: units cannot move until both teams buy the Ready upgrade, then build points switch off),
  [Freemode] maps (Trainstation, Serenno, Raxus, Kashyyyk, Kothlis...: everything for 1 credit).
  The scanner now lists Wall-category objects whose type name has RECRUITMENT (the zones), as structures;
  NOT yet seen in game.
- Map list filter (menu.cpp RequiredMapTag / VisibleChoices, 2026-11-30): when the loaded text has TEXT_SKIRMISH_HINT mentioning "[Re]" (Remake), the open map list (IDC_STAGING_MAP_LIST) skips entries without "[Re]" and says how many it hid;
  positions count only the shown maps. The closed list item still says the game's full count. NOT yet heard.
- Victory points (2026-11-30, the player chose "Х and milestones"): Remake posts its score with Game_Message every few seconds;
  objectives.cpp ParseScore keeps it silent, speaks a side reaching 1/4, 1/2, 3/4 of the goal and a change of leader, and the X status key adds the full score.
  Team 1 = Get_Team() 0 (Remake SkirmishManagerScript_Conquest.lua);
  ScoreTeamTick asks Lua Find_Player('local').Get_Team() on the game thread; reset when the battle ends.
  NOT yet heard.
- Classic skirmish heroes (FoC XML SPECIALSTRUCTURES*.XML, 2026-11-30): ground heroes are built at the Command Center (Empire: Boba Fett, Veers, Palpatine, Mara Jade;
  Rebels: Han Solo, Obi-Wan, Katarn, Luke, Yoda) and the Consortium palace (Bossk, IG-88, Silri, Tyber Zann, Urai Fen);
  space heroes at star base level 2+. Remake 5.0 Conquest has none (see Remake line above);
  FotR 1.5 has them (the player built Anakin, Delta Squad, Fordo, Gentis on 2026-11-30).
- Remake 5.0 heroes in skirmish (its XML, 2026-11-30, Data/Xml/GM_Skirmish): the Conquest ground buildings (Ground/*.xml: Command Center, Barracks...) list NO heroes.
  Heroes come from map structures "Air and Hero Recruitment Zone" (Special_Recruitment_Zone_<faction>_Battle, Arena_Recruitment_Zone_*, *_Recruitment_Zone_Special_Free;
  CategoryMask Wall, Is_Visible_On_Radar No) on the Battle / Arena / Free maps (_MP_LAND_BATTLE *, _MP_LAND_FREE *), and in space from the star base (Empire: Mara Jade from level 1, Vader from level 2;
  Rebels: Katarn 1, Luke 2; Underworld: IG-88, Urai, Tyber from 1).
  Whether the scanner lists those zones: NOT yet checked.
- Mods re-add the same screen text (Add_Tutorial_Text list) many times a second with new structs: dedupe by text and time, not by pointer (FotR waves, 2026-11-30).

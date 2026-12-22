# Russian: the 1C localization, UFCP's Russian text, Workshop translations

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

- 1C RUSSIAN INSTALLED 2026-11-29 (voice + text + FoC fix v1.1.1; 946 MB RAR from the guide's
  Yandex link; data only: .meg/.dat/.txt; 28 files over GameData and corruption). English
  originals saved to language/english, the Russian set in language/russian; switch with
  tools/language.ps1 ru|en (game closed). Besides text and speech/SFX megs it changes 5 XML
  files inside config/patch2 megs (COMMANDBARCOMPONENTS, GUIDIALOGS, SFXEVENTSUNITSFRIGATES,
  SFXEVENTSUNITSCAPITAL, GAMECONSTANTS: fonts, credit symbol, swapped voices), same file counts
  as our build. The Russian text is real Unicode Cyrillic. FoC file covers all 19218 keys (64
  debug strings untranslated); GameData lacks 14 MP map keys. Prefixes: TASK -> "ЗАДАЧА",
  HINT/Hint -> "Совет"/"СОВЕТ"/"Подсказка" (objectives.cpp knows them). Not yet run in game.
- UFCP has its own Russian text (GitHub Data/Text/MasterTextFile_RUSSIAN.dat, copy in
  research/mods/ufcp/text): built on the 1C translation (18346 strings identical, others fixed),
  157 of its 158 new strings translated. With UFCP active its MasterTextFile_ENGLISH.dat would
  hide the 1C text, so tools/ufcp_ru.ps1 copies UFCP's Russian file as MasterTextFile_ENGLISH.dat
  into corruption/Mods/UFCP_RU, to load in front of UFCP (launch order: NOT yet tested).
  tools/mastertext.py reads/writes/merges the .dat text format (byte-exact round trip).
- OFFICIAL RUSSIAN (1C) LOCALIZATION FOUND (2026-11-29): Steam guide "Русификатор
  (исправленный)" by teflonny, id 3110753720 (202 ratings): the 1C localization (text + voice) of
  EaW and FoC, fixed (credit counter box, credit symbol), adapted to the 2024-10-22 Steam update
  (v1.1.1). Variants: text only (Russian text, English voice; built by the author, unique), voice +
  text, voice + text + FoC fix (adds ~400 unit voice files missing from the 1C sfx2d_russian, e.g.
  Tyber Zann, filled from English). Install: copy over the game folder, OVERWRITES the English text
  and voice (fonts live in the exe, so it replaces the ENGLISH files instead of LANGUAGE=RUSSIAN):
  back up first. Links on Google Drive and Yandex Disk. Based on the older guide by
  [A.F.D] GiEnA_2142 "Русификатор для Star Wars: Empire at War Gold". Commenters: works with mods
  (base text Russian, mod content stays English); voice did not work on Steam Deck. Not yet tried.
- UFCP has its own Russian text (GitHub Data/Text/MasterTextFile_RUSSIAN.dat, copy in
  research/mods/ufcp/text): built on the 1C translation (18346 strings identical, others fixed),
  157 of its 158 new strings translated. With UFCP active its MasterTextFile_ENGLISH.dat would
  hide the 1C text, so tools/ufcp_ru.ps1 copies UFCP's Russian file as MasterTextFile_ENGLISH.dat
  into corruption/Mods/UFCP_RU, to load in front of UFCP (launch order: NOT yet tested).
  tools/mastertext.py reads/writes/merges the .dat text format (byte-exact round trip).
- Russian on the Workshop (2026-11-29): Thrawn's Revenge 3800822158, Fall of the Republic 1.5
  3782280625, Remake 5.0 RUS 3713042098, Remake 4.0 + CWH 3147291174, AotR 2.11.9 2156720656,
  AotCW 1.2.1 3410986268, Stargate Pegasus 3790323532, Absolute Corruption Mod [RUSSIAN]
  1125552931. NO Russian translation of vanilla FoC/EaW anywhere found (Workshop, web, Russian
  Steam guide 416702509 is only a guide). Ukrainian localizations exist (FoC 3720977723, EaW
  3721000022) with a font setup step (SetupFonts.bat in the mod's Fonts folder): Cyrillic works
  once fonts are installed. The installed game has only mastertextfile_english.dat. A Russian
  vanilla translation would be our own project (text tool: "Empire at War Text Editor" on ModDB
  supports only the official languages).
- Game languages on Steam: English, French, Italian, German, Spanish; the installed
  text is mastertextfile_english.dat. No official Russian.

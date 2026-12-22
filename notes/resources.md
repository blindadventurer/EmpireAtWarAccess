# Resources: debug kit, FoCAPI, tools, game data, existing access work

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

- Petroglyph Debug Kit 64 (official, https://www.petroglyphgames.com/eawmodtool/EAW_FOC_Debug_Kit_64.zip,
  98 MB, Last-Modified 2026-02-04): StarWarsI.exe (internal build: console, luadebug, slow)
  WITH StarWarsI.pdb (208 MB, full symbols) for FoC, and the same for the base game.
  Downloaded 2026-11-28 to research\debugkit (not copied into the game).
  research\StarWarsI_FoC_publics.tsv: 156,563 named functions and globals (RVA, is-code, name),
  made by tools\pdb_publics.py.
- drewcav96/FoCAPI (GitHub, Unlicense = public domain, 2026-03-21, 1 release): a
  powrprof.dll proxy (MinHook) that hooks lua_open and adds Lua functions to FoC
  (WriteToFile, Get_All_Players, Add_Tutorial_Text, Get_Display_Name). Works on
  StarWarsG and StarWarsI of Steam. Its rvas.h maps StarWarsI (PDB) names to
  StarWarsG addresses found with Ghidra Version Tracking. Copy in research\focapi_rvas.h.
- AlamoEngine-Tools (GitHub org): eaw-doc-pages (Lua and XML documentation),
  pg-starwarsgame-lsp, ModVerify, PetroglyphGameInfrastructure (.NET mod/game library).
- andrewfullard/eaw-lua-debugger (MIT, pushed 2026-09-19): client for the internal
  Lua debugger protocol of StarWarsI.exe (console command luadebug, UDP 127.0.0.1:1234).
- OpenEAW/OpenEAW (MIT, active 2026-11): open-source reimplementation; readable
  reference for file formats and game rules.
- SamiulH25/Empire-At-War-MultiThreadEngine (no licence, 2026-08): research notes on
  the 2024 64-bit exe (binary map, MEG format, Lua binding surface).
- SvenMarcus/deepcore (EaWX Lua framework), gruenwaldlk/eaw-log (Lua logging, MIT).
- GlyphX-Reference: partial leaked Lua-binding source cited by FoCAPI (not fetched;
  leaked code, do not copy).
- Existing blind-accessibility work: none found 2026-11-28. Queries: GitHub repos
  "empire at war accessibility/blind/screen reader/nvda/access", "forces of corruption
  accessibility" (all empty); Molitvan list (only KotOR's Voice of the Old Republic);
  Nexus GraphQL domain starwarsempireatwar with access/blind/screen/speech/narrator (0);
  web in English and Russian; forum.audiogames.net site search (nothing).
- Game data: tools\meg.py reads MEG v1 archives. Extracted FoC config, Patch, Patch2,
  64Patch to research\foc_data: Lua scripts in plain source (story, AI, library),
  XML, GUIDIALOGS.RC (all menus as Win32-style dialog templates with TEXT_ keys),
  COMMANDBARCOMPONENTS.XML (the in-game HUD).

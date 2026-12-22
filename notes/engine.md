# Engine, injection, loader and core, Lua bridge, dev server and dev mode, static recon

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

## Mod layout (2026-11-28)

- Loader build\EawAccess.asi (src\loader: loader.cpp, speech.cpp; MinHook 1.3 from vendor\minhook):
  version gate (TimeDateStamp 0x67002393 + SizeOfImage 0xCC0000 + 16 prologue bytes of lua_open
  and lua_close), hooks lua_open/lua_close with MinHook in InitializeASI (list of live Lua states),
  subclasses the game window for game-thread jobs, owns Prism speech, hot-reloads the core.
  Acts only inside StarWarsG.exe.
- Core build\EawAccessCore.dll (src\core): CoreStart/CoreStop, game-thread job queue, Lua runner
  (lua.cpp: every access through luaL_loadbuffer + lua_pcall with a Lua harness), dev server
  127.0.0.1:27081 in dev builds (EAW_DEV): help, ping, say, states, lua [N] <code>, log [n], reload.
  Client: python tools\dev.py <command>.
- Lua 5.0.2 addresses in FoC StarWarsG (RVA): lua_open 7B8930, lua_close 7B8890, lua_pcall 7B9280,
  luaL_loadbuffer 7CE5B0, lua_gettop 7B8EF0, lua_settop 7B9AB0, lua_tostring 7B9CC0, lua_type 7B9E00,
  lua_pushvalue 7B9600, lua_gettable 7B8E90, lua_pushstring 7B9540, lua_settable 7B9A60,
  lua_pushcclosure 7B9340, lua_toboolean 7B9B70, lua_tonumber 7B9BC0, lua_next 7B9220,
  lua_pushnil 7B9510, lua_pushnumber 7B9520, lua_newthread 7B9190, lua_rawget 7B9720,
  lua_newtable 7B9140, lua_pushboolean 7B9320, lua_pushlightuserdata 7B9480. Found by
  tools\match_funcs.py (masked byte compare with StarWarsI, score 1.00 except lua_next 0.98 and
  lua_newtable 0.95) and an exact byte search for the leaf functions; static only so far.
- build.ps1 (x64, vcvars64 of VS 18 Build Tools), deploy.ps1 (refuses to overwrite a foreign
  winmm.dll; while the game runs copies the core only).

- Injection, 2026-11-28: Ultimate ASI Loader 9.7.4 x64 as winmm.dll loads scripts\EawAccess.asi into
  StarWarsG.exe started by Steam (Forces of Corruption chosen in the launch dialog; command line
  "StarWarsG.exe LANGUAGE=ENGLISH  NOARTPROCESS IGNOREASSERTS"). Probe line:
  "EawAccess loader loaded | bits=64 | build=Nov 28 2026 21:54:16 | pid=22640 | exe=...\corruption\StarWarsG.exe (1.121.13.7360)",
  then "loader: game build FoC StarWarsG 2024-10-04", "lua_open and lua_close hooked". Second launch
  22:38:50, pid 25572, same lines. tasklist /m: the .asi is also mapped into swfoc.exe (the launcher),
  where DllMain does nothing (not StarWarsG.exe). The first game process exited cleanly (no leftover).
- Game thread: the game window's thread (16584, then 26924) is the thread that calls lua_open:
  Lua runs on the window thread, so window-message jobs are the right place for Lua calls.
- At the main menu there are about 354 live Lua states (most are AI/script pools); the newest
  carrying game commands (Find_All_Objects_Of_Type, FindPlanet, Story_Event) report
  Get_Game_Mode() = "Space": the menu background is a live space battle.
- Lua through the dev server works (state 256/257 at the menu): Find_Player('Rebel'),
  p.Get_Faction_Name() = REBEL, Find_All_Objects_Of_Type(player) lists 95 / 223 objects with
  o.Get_Type().Get_Name() (e.g. Y-WING, TARTAN_PATROL_CRUISER_DEATH_CLONE) and o.Get_Hull().
  tostring() of wrappers prints "No-RTTI-In-Release:<addr>". The Lua states have no math, io or
  os libraries (math nil proven; io/os nil proven); string and table exist, loadstring exists.
- Hot reload proven 2026-11-28 22:36: deploy.ps1 with the game running copied the core, the loader
  freed generation 1 and loaded generation 2 within 4 s ("Мод перезагружен, поколение 2." spoken),
  Lua worked after it.
- Game text: TheGameText +A7BC58 read directly (+0x04 count, +0x10 wstring[], +0x18 key string[]):
  19,206 keys at the menu.
- RTTI class names read live from vtables (rtti.cpp): GUIGadget*Class, GameObjectWrapper,
  GameObjectTypeWrapper, GameObjectClass, GameObjectTypeClass.
- Lua wrappers: userdata block -> C++ wrapper; GameObjectTypeWrapper +0x28 -> GameObjectTypeClass;
  type +0xF8 Name, +0x120 TextNameID (display names: "Mon Calamari Cruiser", "Hound's Tooth").
  Pos: o.Get_Position().Get_XYZ(); Get_Object_ID, Get_Parent_Object (fighters -> squadron),
  Get_Health/Get_Hull/Get_Shield, Is_Enemy, Find_Player('local'), Find_All_Objects_Of_Type('<category>')
  across all players, Point_Camera_At, Select_Object, Attack_Target, Move_To all work.
- The game's script state answers in dev "glua" (dev "lua" picks another state on the galactic
  map, where Find_Player is nil). That state has no math library: use string/table only.
- Development mode (src\core\devmode.cpp, dev command "devmode on|off", file EawAccess\devmode.txt
  keeps it across hot reloads): speech to the log only ("speak [quiet]"), WM_ACTIVATEAPP(TRUE)
  posted every 2 s while another window is in front (the game pauses on WM_ACTIVATEAPP(FALSE):
  debug WndProc sets IsForegroundApp; live: posted TRUE ran game time 642 -> 643 s, FALSE stopped
  it), game sound muted via its Core Audio session (1 session found). The player's first physical
  key ends it (proven 2026-11-29: the player was in the game during the test and a key turned it
  off). Background running needs WINDOWED mode: in fullscreen an inactive window loses the D3D
  device and the main loop skips frames (debug WinMain: if !Windowed && !IsForegroundApp -> no
  frame; Is_Device_Operational). Proven 2026-11-29 07:15: game started as "StarWarsG.exe WINDOWED"
  (command-line word found in the release strings), window behind Claude, devmode on: game time
  8.2 -> 13.3 s. A minimized fullscreen game stood still; restoring it is done by the mode
  (ShowWindow SW_SHOWNOACTIVATE) but not proven. Claude's own launches use WINDOWED; the
  player's Steam launch stays fullscreen.
- Computer use (2026-11-29): the player granted "STAR WARS™ Empire at War Gold Pack" (Start menu name,
  steam://rungameid/32470) and "starwarsg.exe" (the process that owns the window; without it the
  window is masked in screenshots), both tier full. Use for real key presses and cropped screenshots
  of the game window only, mainly while the player is away; the dev channel stays the first route.
- 64-bit, Lua 5.0.2, StarWarsG.pdb named in the exe: strings and pefile of
  corruption\StarWarsG.exe (2026-11-28).
- 1,673 MSVC RTTI class names in StarWarsG.exe, including GUIGadget*Class (menus),
  CommandBar components, TheConsole/ConsoleCommand, 57 *EventClass order classes,
  GalacticPathFinderClass, LandPathFinderClass, SpacePathFinderClass, LuaScriptClass
  (strings dump, 2026-11-28).
- Imports of FoC StarWarsG.exe include WINMM.dll (4 functions), POWRPROF.dll (1),
  d3d9.dll, d3dx9_43.dll, mss64.dll: proxy slots exist (pefile, 2026-11-28).
- FoCAPI's StarWarsG RVAs fit our exe: lua_open 0x7b8930, lua_pushstring 0x7b9540,
  GameTextClass::Get 0x1fa680, LuaScriptClass::Get_Script_From_State 0x245790,
  CommandBarClass::Add_Tutorial_Text 0x2dfd10, PlayerWrapper::Create 0x6019f0 are all
  function starts in .pdata of our StarWarsG.exe (static check, 2026-11-28; not yet
  called in a running game).
- Lua side: game scripts print through DebugMessage -> _ScriptMessage and
  OutputDebug -> _OuputDebug (PGDEBUG.LUA in config.meg). 554 DebugMessage calls
  in the stock scripts. Lua has string, table, dofile, loadstring, require; no io
  library name was found in the exe strings (HYPOTHESIS: no file io from Lua).
- Lua API names in the exe (block around strings line 21234): Find_All_Objects_Of_Type,
  Find_Nearest, Find_Path, FindPlanet, Get_Position, Get_Owner, Get_Health, Get_Hull,
  Get_Shield, Move_To, Attack_Target, Attack_Move, Guard_Target, Activate_Ability,
  Is_Ability_Ready, Get_Build_Pad_Contents, Get_Planet_Location, Get_Credits,
  Select_Object, Point_Camera_At, GUI_Component_Text/Visibility/Enable, and more.
- Symbols in StarWarsI.pdb (FoC, publics dump): GUIDialogManagerClass 604 entries
  (Gadget_Set_Keyboard_Input_Focus, Listbox_Get_Entry_*, Find_Active_Dialog,
  Get_Top_Dialog...), CommandBarClass 882 (Build_Item, Cancel_Production,
  Select_Planet, Next_My_Planet, Next_Their_Planet, Merge_Fleets, Encyclopedia_Show_*,
  Tooltip_Show_*, Handle_Keydown), SpeechEventManagerClass
  (Get_Playing_Speech_Event_Localized_Text_ID: subtitles of the voiced advisor),
  GalacticModeClass::Is_Paused, KeyboardClass.

## Names in Ghidra (2026-12-23)

- research/ghidra-symbols.json (local, research/ is not published) is the source of the proven names:
  137 functions, 52 structs, 27 globals of the FoC exe (build 15987880), each with its notes file in
  the comment. A new proven fact goes there the same session, then ghx_apply_symbols on the program
  /StarWarsG_FoC.exe-4327b8 (Ghidra project "empire access"), then `ghx.py names
  research/ghidra-names.json` for Frida.
- Names: ClassWithoutTheWordClass_Method after the debug PDB; structs have the game's class names.
- How checked: every address is a function start in Ghidra; the code was read in the decompiler and
  matched to the PDB name; 16 functions read again after applying; a fresh export
  has every entry of the file unchanged (Ghidra only adds its own types to labels left untyped).
- Offsets: classes built on RefCountClass (GameObjectClass, GameObjectTypeClass, PlayerClass, ability
  data, text crawl) = debug PDB minus 0x40; events minus 0x48; the command bar, menu gadgets, modes,
  story and corruption structs = the debug offsets.
- Found on the way: +294BC0 is Get_Player_By_ID (FoCAPI calls it By_Index); +326A30 is
  Check_Special_Land_Tactical_Map; +398670 Has_Ground_Activated_Abilities; +3A00B0
  On_Deployed_To_Planet. The debug name of +316260 (reinforcement panel) is not confirmed.
- Left out as not proven: the order of the corruption type numbers (+86D1A8) and all of EaW's table.

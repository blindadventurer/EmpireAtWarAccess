# Crashes and their fixes

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

- CRASH 2026-11-29 18:28 (StarWarsG +26F161, access violation in the per-frame draw list loop
  FUN_14026f0f0, entry with a garbage vtable; dump %LOCALAPPDATA%\CrashDumps\StarWarsG.exe.3640.dmp,
  no mod frame on the stack): minutes after the mod had chosen skirmish player-name entries its own
  way (text written in place, message 7 sent with IntParam = index, IntParam2 = EntryID). The game's
  click path (GUIGadgetListboxClass::Handle_Event +1CECA0) instead calls the combobox's select
  +1E9150 (combo, EntryID, &text, &color1, &color2), which rebuilds the shown text and sends message 7
  with IntParam = new EntryID, IntParam2 = old EntryID; the name boxes order entries differently from
  their IDs, so the dialog got wrong slots. Fixed: Choose() calls +1E9150 and the list redraws
  +1D02A0 / +1D01E0 (G->comboSelectEntry, listboxRefresh, listboxScrollbar). Cause PLAUSIBLE, not
  proven; the fix is not yet tested in game.
- Crash 2026-11-29 07:09 (ntdll c0000005) right after a hot reload while the game was minimized:
  likely the watcher thread left blocked in RunOnGameThread inside the freed DLL. Fixed: CoreStop
  refuses new jobs, runs the queued ones, and OrdersStop drains jobs while it waits (up to 5 s)
  for the watcher thread.
- Crash 2026-11-29 07:28 (0xc0000409 in the core): a sprintf_s into a 400-byte buffer with a longer
  Lua command. Long Lua code is built as std::string now.

# Menus and dialogs: gadgets, pressing, lists, skirmish setup

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

- Menu gadgets' own event handlers (2026-11-29, Ghidra, debug vtables mapped by RTTI): Handle_Event
  is virtual slot 14 (+0x70); GadgetEvent 0x40 bytes (+0 kind, +4 mouse Vector2, +0xC bool, +0x10 /
  +0x14 ints, +0x18 float, +0x20 wstring); kinds 0 down, 1 up, 19 cursor over, 20 not over, 21/22/23
  set radio / checkbox / slider. Pushbutton, checkbox and radio act on "up" only with
  FlagMouseButtonDownFocus (+0x90) set; they play GUI_Common_Dialog_Button_Press / _Hilight
  themselves. The mod now clicks buttons, checkboxes and radios by down + up through these handlers
  (menu.cpp Click) and sends over / not-over when its cursor moves (HoverCurrent); lists and
  drop-downs use the game's selection calls (Choose). NOT yet tested in game. Dialog-level
  dispatcher GUIDialogClass::Handle_Event (debug +444B40) not located in release (not needed so far).
- Menus (2026-11-28, live): TheGUIDialogManager at StarWarsG +A78510 (map_globals.py candidate,
  checked by its RC/H file names). ActiveDialogList +0x90; dialog +0x08 IDName, +0xC8 gadgets,
  +0xE8 MessageCallback (static fn of the dialog class, e.g. MainMenu at +C6590). Gadget base
  layout = PDB (IDName +0x10, Kind +0x30, rel. rect +0x44, CaptionTemp wstring +0x58, IsEnabled
  +0x78, IsVisible +0x79). Same as PDB in release: TextClass text +0xB8, Checkbox/Radio State
  +0x98 (radio GroupID +0x9C), Slider Percent +0x9C / Steps +0xA0, Combobox SelectedEntryText
  +0x98 / SelectedEntryID +0xD8 / LinkedListbox +0xE0 (proven live 2026-11-29: FACTION_0 +0xE0 =
  its own Child Listbox; the old lookup by position took the same row's player-name list, which
  broke the skirmish faction choice), Listbox entries vector +0xA8,
  SelectionBarIndex +0xC4. DIFFERENT in release: Pushbutton DrawText caption (use CaptionTemp
  key), ListboxEntryType text fields vector at +0x98 (PDB +0xD8).
- Pressing = calling the dialog's MessageCallback with a GUICallbackMsg (layout of the PDB,
  0x70 bytes): pushbutton 1, checkbox 3, radio 2, slider 4/5, combobox 7, listbox select 11,
  listbox action 10. Lists read IntParam2 = the entry's EntryID (staging map list proven).
- Menus fixed 2026-11-29 (dev): pushbutton text is the wstring at +0x3A0 (quit dialog "Yes"/"No"
  instead of "[[ BUTTON ]]"); template captions "USER STRING n HERE", "[[...]]", "Static",
  "bounty" are skipped; sliders named by the left / above text with "от X до Y" ranges; key boxes
  named by the command left of them ("Select Group 1, поле ввода, 1"); skirmish slots "Место N,
  игрок / фракция / цвет / команда", empty slots only their player box; map list "Карта"; battle
  end loss lines "Ваши потери:" / "Потери врага:". Tutorial list "Урок"; a number right of a
  slider is its value ("Starting Credits, ползунок, 100 процентов, значение 10000"); a combobox
  with no text above takes the label left of it ("Auto-resolve combat, выпадающий список, Ask").
- Load dialog: Load did nothing until a list selection message was sent; the menu now sends the
  current selection of every list of the dialog once before a button press. Loading screens are
  read whole (briefing lines joined) and "Загрузка закончена. Begin, Enter" when Begin appears.
- IDD_DIALOG_BOX2 (the "play the tutorial?" question) read placeholders "[[ BUTTON ]]",
  "USER STRING 1 HERE": its real texts are set elsewhere at runtime. Open.
- Skirmish slots: the game moves an AI chosen in a later slot up into the first open slot (an AI
  set on Место 4 with Место 3 open showed up on Место 3); not a mod bug.
- The player pressed Enter again after "Выбрано: X" (it did not say the list closed), which
  reopened the list; Escape then said "без изменений". Fixed by the wording above.
- A combobox's current choice is its own text, or for color boxes (entries without text) its
  SelectedEntryID matched to the child list's EntryIDs; the child list's selection index is only
  where its highlight was last (said "9 из 9" for color 1).
- Dev "nav" keys: the game thread may believe Ctrl or Alt is still down (key state left from
  another window), which made the menu refuse every dev key; MenuKey now ignores modifiers
  (g_devKey), and waits 15 s for a game in the background.

# Mod keys by screen, and the game's own bindings

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

- Menus (any dialog with something to press): Up/Down all items, Tab/Shift+Tab settings (lists,
  drop-downs, checkboxes, sliders, radios, edits; a player row IDC_PLAYER_*_<n> is one stop, its
  first item), PageDown/PageUp buttons, End the last button (Start / Accept); round the list.
  Tab is left to the game in IDD_STORY_SUMMARY_DIALOG (the holocron closes on it). Enter or Space
  press/toggle, Home repeat, Esc stays the game's. Lists and drop-down lists (2026-11-29, the player's choice): Enter
  opens a mod-side list (menu.cpp PickKey): Up/Down read choices without changing anything ("Империя,
  2 из 3"), PageUp/PageDown by 10, Home/End first/last, a letter or digit jumps to the next choice
  starting with it (map names skip their "(6) "), Enter chooses (a list also gets its activate
  message 10, as Enter did before), Escape closes unchanged; all other keys are held while open.
  Left/Right change nothing on a list (say "Enter открывает список"; the player, 2026-11-29);
  sliders as before. Enter says "<choice>, выбрано, список закрыт"; Escape "Список закрыт, выбор
  прежний: X"; a held arrow at the end speaks once. Each item also speaks the
  game's tooltip (TEXT_GUI_DIALOG_TOOLTIP_<gadget id>, 99 in the text file) and game mode lists
  the mode's description (TEXT_GAME_TYPE_X -> TEXT_GAME_DESCRIPTION_X: "Наземное управление" =
  CAPTURE_CONTROL_POINTS, win by holding strategic points; "Земля" = TEAM_LAND, base, points and
  resources).
- Battle scanner: PageDown/PageUp object, Ctrl+PageDown/PageUp category (enemies, own, others,
  all), Home repeat, End details, Shift+Home own unit becomes the reference, Ctrl+Home camera
  (and select if own), Ctrl+End the reference unit attacks the target or moves to it.
- Galactic map: PageDown/PageUp planet (selected as by a click, camera follows), Ctrl+PageDown/
  PageUp category (own, enemy, neutral, all), Home repeat, End details with credits.
- F2 in a battle follows what was chosen last: the game's selection (group number key, Period,
  a click) or the scanner's object (2026-11-29, the player: a station selected by its group
  number gave a pad from the scanner).
- F2: build menu of the selected planet (galactic), of the scanner's factory (battle: it is
  selected first by the game's own click, then the menu opens 0.4 s later), or of the
  scanner's build pad (turrets, bunkers, mineral processors); Up/Down or PageUp/PageDown,
  Enter orders, Home repeats, End reads the unit (UnitInfo, below), F2 or Esc closes.
- Period (Russian Ю) or Enter in a battle: select the scanner's own object with the game's own
  click (GamePlayUIClass::Select_Object); Shift+Period adds it to the selection.
- F3 in a land or space battle: the reserve grouped by type ("T2-B Tanks, в резерве 2"); Up/Down group,
  Right/Left how many of it to land, Space all/none of it, Enter lands everything chosen (with
  nothing chosen one of the current group), Shift+Enter the whole reserve; one ReinforceEvent per
  company, 150 ms apart, on a ring (70, then 130 units) around the own reinforcement point the
  scanner stands on, else the nearest own one. The mod waits for the game clock to move and then
  says how many left the reserve ("лимит войск" for the rest); while the game is paused it says so.
- [ (Russian Х): status: credits, unit cap ("Войска 5 из 9"), reserve size, selection count.
- Shift+End: the selected units go to the point at the screen centre (the camera, moved with
  the arrows); Ctrl+Shift+End: the same with attack on the way (attack-move).
- Ctrl+End: the selected units go to the scanner's object, attack-move when it is an enemy
  (with nothing selected: the reference unit by Lua, as before).
- Backspace: camera to the last attack on own units (the one the game announced as "base under
  attack" when there is one); the scanner then stands on the attacker.
- End in F2 and F3 (2026-11-29, unitinfo.cpp): the type's own encyclopedia data, spoken as name,
  class, Encyclopedia_Text, "Силён против", "Уязвим к", health/shields/speed, squadron or company
  members with their stats, population. Dev command "unit NAME..." gives the same text.
  NOT yet heard in game.
- The F2 and F3 menus close themselves after 30 s without a key (was 10 s; raised so a long
  unit description can be heard) (the next key goes to the game),
  so the arrows move the camera again (the player, 2026-11-29: arrows did not always move it).
- Cinematic camera (Space, the game's): the mod speaks "Кинокамера включена / выключена" (also
  unit preview and cutscenes; since 2026-12-23 a second after it starts and not over a menu, since the
  battle behind the main menu runs in it too and cut off the first menu item); [ says it when on; Shift+End, Backspace and Ctrl+Home turn it off
  first with the game's End_Cinematic_Mode (Shift+End then asks to aim and repeat). While it is
  on the cinematic drives the camera, so the arrows do nothing: the likely cause of "arrows do not
  always move the camera". Escape turns it off; Space only switches to the next shot.
- F4 on the galactic map (the player chose F4, 2026-11-29; the game binds only F5, F6, F12):
  the army menu. Fleets (with their ships and heroes) and ground armies; Up/Down, PageUp/PageDown
  next planet, Space marks (several go together), Enter -> target planets (enemy first), Enter
  sends (Lua Assemble_Fleet + Move_To), Esc/Backspace back, F4 closes, 15 s idle closes.
  1.5 s of game time later the mod says whether the forces left. Sending proven by the player
  (Felucia) and by Claude (Defiler to Honoghr, 2026-11-29). End on a force: its units use their
  planet ability where they stand (Defiler: spread corruption, sabotage...), the same event as a
  drop on the planet's ability slot (galaxy.cpp, "Planet abilities"). Proven by Claude 09:10.
- Corruption choice (galactic, opens by itself when the game shows the corruption dialog):
  Up/Down the options (type, credits, "можно" or what is missing: credits, earlier missions,
  planet, "нужно у планеты 3 отряда: Merc Assault Squad, сейчас 0"), the game's briefing text;
  Enter chooses (refused with the reason when something is missing), Esc cancels.
- E (Russian У, the game's own retreat key) in a battle: the mod asks the game's retreat
  coordinator and says "Отступление: войска уходят" or "Отступать сейчас нельзя, код N".
  A key posted from outside (dev) did not retreat; the direct call did (Shola, 09:57).
- Leaving a battle: "Бой выигран / проигран / окончен" from the objectives last seen.
  Proven by Claude 2026-11-29 09:12 (Honoghr: intimidation chosen, the battle followed).
- Tab (the game's own key): the mission holocron (IDD_STORY_SUMMARY_DIALOG). The mod reads it
  whole, and again a moment later when the game fills the recap list. Ъ on the galactic map
  says the last "TASK:" line the game showed and the holocron as last read.
- Э (apostrophe, VK_OEM_7; the game binds only Alt+[ / Alt+]): ability menu of the selection
  (src\corebilities.cpp). Up/Down, Enter casts, Home, Э/Esc closes, 15 s idle closes. Enemy
  abilities go to the scanner's current enemy when near, else the nearest enemy whose type
  category matches the ability's own target mask, within max(Effective_Radius, 700 land / 3500
  space); friendly ones to the most damaged own unit; the rest toggle (Activate_Ability(name,
  bool)). Proven live 2026-11-29: Take Cover toggled on (Is_Ability_Active true); Vader's Force
  Crush cast by the menu on an enemy AT-ST 231 away (went to recharge).
- F1: the mod's keys for the current screen (menu, galactic map, battle), src\core\help.cpp.
- Shift+Ъ in a battle: the mission helper (src\core\helper.cpp). Goals from the scanner with their
  task (destroy / reach / protect); Left/Right how: with the selected units, the whole army (heroes
  an objective must keep alive stay back), the objective's heroes, camera only; Enter orders it with
  Lua Attack_Target / Move_To / Point_Camera_At. After a move it checks 4 s of game time later
  whether the units got 40+ units closer; if not: "путь закрыт, ищите пульт двери...". Proven live
  2026-11-29 in Zann mission 1: heroes destroyed the Door Controls, the "Точка задания" goal
  appeared and the heroes walked 171 units to it; a move to the Falcon behind closed doors
  reported "путь закрыт" (moved 0). Earlier the whole army including Tyber Zann was sent ahead
  and he died: that is why heroes now stay back.
- Ctrl+Ъ: reading of character lines, story messages and notices on/off (on by default).
- Ъ (], VK_OEM_6): mission objectives with their state (Shift+Ъ all). Scanner category "цели"
  (after "точки"): objects the story highlights for the player and objects an open objective names;
  End on a goal adds what to do (destroy / protect / reach). Ctrl+End on an enemy now orders every
  selected unit to attack that object (Lua Attack_Target); on others a move to it.
- Scanner subcategories: Shift+PageDown/PageUp; units: все, герои, пехота, техника, корабли,
  истребители, здания; "точки": все точки, можно строить (own empty pads), нейтральные площадки,
  точки подкрепления, занятые и вражеские площадки. Empty ones are skipped. Pads say "можно
  строить", "занята: <what>" (Lua pcall(o.Get_Build_Pad_Contents)), "нейтральная, займите: подведите
  к ней свои юниты", "у врага". F2 on a pad that is not own says so; Enter then refuses until the
  pad's live owner is the player.
- Galactic Ctrl+PageDown last category "мои силы": PageDown browses own fleets and armies;
  then pick a planet and Ctrl+End sends the force browsed last there (the game's drag order).

- Default key bindings of the game: research\default_keys_named.txt (from
  KeyboardMappingClass::Restore_Defaults of StarWarsI, tools\keys_table.py).
- Built-in keyboard commands (GUIDIALOGS.RC keyboard dialogs): next/previous unit,
  select all, select like, control groups 0-9, guard, stop, attack, move, attack move,
  super weapon, reinforce, retreat, camera center/home/reset, tactical overview,
  quick save/load, many unit abilities. No keys to build units or structures.

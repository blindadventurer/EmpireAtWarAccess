# Objectives, story texts, holocron, opening crawl

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

- Objectives (release, live 2026-11-29, Zann mission 1): active mode +0x158 DynamicVector<ObjectiveStruct>
  (array +0x160, count +0x168); element 0x50: +0 key, +0x20 display wstring, +0x40 status (0 open, 1
  done, 2 failed: debug Objective_Completed / Objective_Failed write 1 / 2), +0x48 number. Read
  live: "Tyber Zann must survive.", "Get Tyber Zann to the Millennium Falcon.", "Urai Fen must
  survive.". Highlight(true) creates a neutral OBJECT_HIGHLIGHT(_SMALL) object on the target (debug
  GameObjectClass::Highlight): live markers on Door Controls and the landing Millennium Falcon.
  Story door consoles open their door when destroyed (Register_Death_Event in the mission script);
  attack-move to the console's place did not attack it, Lua Attack_Target did (console gone).
  Objects can have no type for a moment in story scenes: scanner Lua guards Get_Type() == nil.
- Story intro: cinematic mode 4 stands the clock still until Escape (Handle_ESC skips it); the mod
  says "Заставка. Escape: пропустить".
- Advisor / story texts (2026-11-29): character lines (story MULTIMEDIA rewards), story messages and
  galactic notices go through CommandBarClass::Add_Advisor_Text (release +2DD630, found as the call
  in Lua Game_Message: LuaGameMessageClass vtable +892DC0 slot 10 = +6A33E0). Loader API v3 hooks
  it (prologue bytes checked) and calls the core's advisorText; the core speaks each line without
  interrupting (Ctrl+Ъ toggles). Proven live: Game_Message('TEXT_SPEECH_UW_ACT01_M01_01') -> "Han
  Solo: You said it buddy. ..." in the log. The tutorial-text list (CommandBar +0x1168, debug
  Add_Tutorial_Text; element +0x30 FinalText) is read every 150 ms: it carries the story's
  character lines and hints. Proven live in Zann mission 1: "Tyber Zann: Perfect timing as usual
  Urai.", "Urai Fen: We must move quickly...", "Han Solo: There are some stormtroopers here...",
  "HINT: Destroy consoles to activate some doors." (long lines arrive as two entries).
- Opening crawl (2026-11-29): BinkPlayerClass::BinkMovie static +B306D0 (found live with dev
  "findobj UNDERWORLD_TEXT_CRAWL@a8") -> movie +0xA8 crawl name, +0xA0 Draw3DTextCrawlClass;
  crawl +0xE8 current data spec; spec +0x68 TextIDs, +0xB0 HeaderTextIDs (DynamicVector<string>).
  The mod speaks it during story scenes; read live: "FORCES OF CORRUPTION The Galactic Civil War
  has begun...". Story intros stand the clock still until Escape.
- Galactic Conquest keeps its goal in the story summary (IDD_STORY_SUMMARY_DIALOG: goal list +
  recap listbox with the victory planets and the time limit); the objective list at mode +0x158 is
  empty there (live 2026-11-29). The summary is read whole when it opens and remembered: Ъ reads
  it when there are no objectives; planets named by objectives or the summary are said "цель
  задания" when browsed and come first in F4's targets (checked by dev with a set summary).

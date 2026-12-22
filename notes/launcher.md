# The accessible mod launcher (EawLauncher), Workshop, command line

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

- 2026-11-29 the player: an accessible mod launcher as a separate Windows window (not a menu inside
  the game), because UFCP's own page says the in-game Mods menu "doesn't even work on a good day"
  and asks for STEAMMOD=<id>. Built: src/launcher (C# WinForms, net7.0-windows, RollForward
  LatestMajor), output build/launcher/EawLauncher.exe; settings, Workshop cache and launcher.log in
  %LOCALAPPDATA%/EawAccessLauncher. It finds the game library by appmanifest_32470.acf, lists
  workshop/content/32470/<id> and corruption/Mods/<folder> (MODPATH=Mods/<folder>), fetches titles
  and descriptions from GetPublishedFileDetails (ids only), and sorts mods into main mods and
  submods from the launch lines on each mod's own page (base mod last; ids between = mods it needs;
  a submod may have two bases), title words as a fallback. Starts StarWarsG.exe with the args when
  Steam runs (steam_appid.txt is in the game folder), else steam.exe -applaunch 32470. --dump writes
  %TEMP%/eawlauncher_dump.txt (test: EAWLAUNCHER_WORKSHOP=<fake folder>). Proven on a fake folder
  of our 168 listed mods: TR 32 submods, AotR 8, Remake 4.0 8 with CWH pulled in, FotR submods
  reported under a missing base; UI Automation shows named lists and items. NOT yet tested: a real
  game start from it, NVDA reading the window. UFCP subscribed 2026-11-29, not yet downloaded.
  Desktop shortcut "Empire at War с модами.lnk" -> build/launcher/EawLauncher.exe (player approved).
  First real start 22:19 (STEAMMOD=1548018187 alone): the game ran, Options > Mods showed UFCP
  selected, but there was NO game sound and the Sound options button was disabled. Steam itself starts
  "StarWarsG.exe LANGUAGE=ENGLISH NOARTPROCESS IGNOREASSERTS" (mod log cmdline lines); the launcher
  now passes LANGUAGE=<appmanifest UserConfig language> NOARTPROCESS IGNOREASSERTS first. Cause
  PLAUSIBLE (missing LANGUAGE), to confirm by the next start.
  CONFIRMED 22:4x by the player: sound back with Steam's arguments. Then: UFCP text was English
  (its own MasterTextFile_ENGLISH.dat hides the 1C text), voice Russian (1C files in the base game).
- Launcher v2 (2026-11-29, the player's wishes): the mod list is a check-box list (arrows move, Space
  turns one main mod on, the others off); submods check boxes; two drop-down lists "Текст игры" and
  "Озвучка игры" (русский / английский) chosen apart; Tab order mod, submods, text, voice,
  description, launch line, buttons; Enter starts from anywhere. Languages.cs: before a start it
  copies from language/english|russian the files whose size differs, in two groups: voice =
  */Data/englishspeech.meg + */Data/Audio/SFX/SFX2D_english.meg, text = everything else (Text/*.dat,
  GameData ship-name .txt, Config.meg, Patch2.meg; the 1C SFXEVENTSUNITS change in config.meg only
  swaps the Star Destroyer / Victory Destroyer event names, research/megdiff, so it suits either
  voice). Russian text for a mod that has its own text: when the mod ships
  MasterTextFile_RUSSIAN.dat (UFCP does), corruption/Mods/EawAccessRU_<id>/Data/Text gets it as
  MasterTextFile_ENGLISH.dat (+ CreditsText) and MODPATH=Mods\EawAccessRU_<id> goes first on the
  line; such folders are hidden from the mod list. The game must be closed (checked). UI Automation
  read 2026-11-29: check boxes with On/Off, combos with values, line "LANGUAGE=ENGLISH NOARTPROCESS
  IGNOREASSERTS MODPATH=Mods\EawAccessRU_1548018187 STEAMMOD=1548018187". NOT yet tested in game.
- Launcher v3 (2026-11-29, the player): tab "Каталог мастерской" (Ctrl+Tab). Sections: submods of
  the mod that is on, our curated sections (src/launcher/catalog.json, written by
  tools/make_modlist.py with the Russian notes), other popular mods; item text: name, state, current
  subscribers; description: our note, required items with their state, base mod, size, date, the
  Workshop text; buttons Subscribe (with every required item not yet subscribed, after a yes/no
  question with sizes), Open in Steam (steam://url/CommunityFilePage/<id>), Reload. Enter does
  nothing on this tab. Live data through the game's own steam_api64.dll (SteamWorkshop.cs, old
  flat API 03.75.32.07, STEAMUGC_INTERFACE_VERSION009, SteamUtils008, results polled with
  IsAPICallCompleted / GetAPICallResult, callback ids 3401 query, 1313 subscribe): top 300 by
  subscriptions + a search for the mod that is on + details of known ids, with children = the
  Workshop's required items. PROVEN 2026-11-29 (read-only test, PowerShell): 465 items; Rise of
  the Empire -> 1397421866, Clone Wars Unchained -> 1976399102, Gigantic GC compat patch -> 4
  required ids; GetItemState UFCP = 5 (subscribed + installed). SteamAPI_Init needs the game folder
  as the current directory (steam_appid.txt) and fails inside Claude's Bash sandbox: run tests from
  PowerShell. While the API is open Steam shows the game as running; the launcher closes it before
  starting the game. Subscribing NOT yet tested.
- Launcher v4 (2026-11-30, the player): catalog sections "Набирают популярность сейчас" (EUGCQuery 3,
  RankedByTrend) and "Новые моды" (1, RankedByPublicationDate), 2 pages each, kept in Steam's order
  (browse_lists.json); "Только оформление" collects mods that only change looks (Browse.IsVisual:
  a looks word in the title and no gameplay word, or 3+ looks words in title+text and no gameplay
  word; never big mods, required items of others, other universes or 3 GB+). Tested on 468 cached
  items: 22 caught (UI sub-mods, Wreckage & Bodies Stay, Tactical Camera, icon restoration,
  particles); the first plain-word rule caught 10 gameplay mods, the stricter one none seen. Sizes:
  every catalog row, the description (with the not-yet-subscribed required items added) and the
  subscribe question ("Всего скачать"). Launch tab: size in the description; on start it says which
  downloaded mods the Workshop updated since last time (settings Seen); a submod not updated for 90
  days after its base's last update is marked "давно не обновлялся". Built in build/launcher_next
  while the player's launcher was open; copied over build/launcher when it closed.
- Launcher v5 (2026-11-30): speech through Prism (lib/prism/prism.dll copied next to the exe;
  Speech.cs, queued, not interrupting), heard with the window in the background; UIA notification
  as fallback. Downloads: every Steam download of the game is watched (GetSubscribedItems + GetItemState,
  also updates and subscriptions made elsewhere), found at start when
  steamapps/workshop/downloads/32470 is not empty; spoken every 10 percent with "X of Y GB"; F2 (and a
  button) says every download now. PROVEN 2026-11-30 by the player: subscribed to Fall of the Republic
  from the launcher at 02:37, downloaded 02:41 (launcher.log "subscribe" / "downloaded").
- Launcher v6 (2026-11-30): "Отписаться и удалить" (Alt+У) on both tabs (launch tab: the mod or
  submod last focused). ISteamUGC UnsubscribeItem (export present; result callback 1315, EResult +0).
  Asks first; when downloaded submods need the mod, Yes also unsubscribes them, No only the mod,
  Cancel nothing. Removes our Mods/EawAccessRU_<id> folder and the id from saved submod choices;
  then waits up to 2 min for Steam to delete workshop/content/32470/<id> and says "Удалён" or that
  Steam will do it later (files stay while another local account is subscribed: "subscribedby").
  Local corruption/Mods folders are not removed by it. NOT yet tested.
- Launcher 0.1.0 (2026-12-23): Russian and English, combo "Язык мода и лаунчера"; .NET 10
  self-contained; shipped in scripts/EawAccess/launcher. The text and voice combos show only where the
  language sets exist (settings LangRoot remembers their folder; the installed launcher sees them,
  checked with --uidump in the player's own environment). Tests keep apart from the player's settings
  with EAWLAUNCHER_DATA=<folder>; --uidump ru|en writes %TEMP%/eawlauncher_ui.txt without a window.
  build/launcher (the older desktop shortcut) holds the same build.
- The game has its own mod picker (Patch2 GUIDIALOGS.RC): main menu Options > Mods
  (IDC_MAIN_OPTIONS_MODS, TEXT_MODS_OPTIONS) -> IDD_SELECT_MOD_DIALOG: IDC_MODS_LIST,
  IDC_LOAD_MOD_BUTTON (Select), IDC_LOAD_CANCEL_BUTTON. Not yet checked with the mod reading it.
- Command line (Ghidra, 2026-11-29, renamed): ParseCommandLine +67D70 handles MODPATH=, STEAMMOD=,
  LANGUAGE= (DAT +A10BB0), WINDOWED, FULLSCREEN, SAFEMODE, LOWRAM, FPSCAP= and more; MODPATH= calls
  AddModPath +214130 directly, STEAMMOD= calls AddSteamWorkshopMod +72210, which waits for the Steam
  UGC answer and calls the same AddModPath: both kinds land in one list in command-line order, so
  local and Workshop mods mix freely.
- Workshop subscriptions are per Steam account: the client downloads only the signed-in account's
  items. 2026-11-29 a subscription made under another account did not download; logs/workshop_log.txt at
  21:23 said "[AppID 32470] ... Number of items: 0". Check that log line after a new subscription.
  21:59 subscribed from the playing account: downloaded in 9 s, 382 MB, to
  S:/SteamLibrary/steamapps/workshop/content/32470/1548018187; the launcher lists it. One copy per
  library: appworkshop_<app>.acf WorkshopItemDetails "subscribedby" holds every account subscribed
  (several numbers, comma-separated, seen on other games), so a second account adds no second download.
  HYPOTHESIS: an account NOT subscribed may not get the item from STEAMMOD and gets no updates.
- Workshop "required items" are not readable without a key: ISteamRemoteStorage/GetCollectionDetails
  answers result 9 for mods (2026-11-29); use the STEAMMOD launch lines on the pages instead.
- Workshop sizes: the web API file_size is the size ON DISK;
  Steam downloads compressed chunks (Remake 5.0, 2026-11-30, content_log.txt: 9 750 629 532 bytes downloaded in 290 s, 35 541 675 527 on disk, 36968 files).
  GetItemDownloadInfo counts download bytes.
  The launcher now says "на диске" for sizes and "скачано X из Y" for progress.
- "Скачан" = ready to play (PROVEN 2026-11-30, Remake 5.0): Steam decompresses chunks while downloading into workshop/downloads/32470 (done 03:25:30), then commits them into content/32470/<id> (03:25:30-03:25:52, content_log "starting commit");
  the launcher said "downloaded" at 03:25:52, the same second as workshop_log "Finished Workshop download job".
  Its check: GetItemState Installed and not Downloading/Pending/NeedsUpdate.

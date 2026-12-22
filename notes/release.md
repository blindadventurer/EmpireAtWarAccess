# Release: package, installer, languages, publishing

## Languages of the mod (2026-12-23)

- Mod: every phrase is in src/phrases.inc, PHRASE(Id, Russian, English), said with T(P::Id)
  (src/lang.h, lang.cpp). Launcher: src/launcher/Strings.cs (S.Id), catalog notes in English in
  catalog_en.json (by Workshop id). A new phrase always gets both texts.
- One setting for both: corruption/scripts/EawAccess/language.txt = ru / en / auto (no file = auto).
  Auto: Russian on a Russian Windows or when the game's own text is mostly Cyrillic, else English.
  Chosen in the launcher ("Язык мода и лаунчера"); works from the next start.
- Russian words left in the code on purpose: those that recognise the game's Russian text
  (objectives.cpp, scanner.cpp).
- Checked: 445 phrases, the Russian ones identical to the code before the move. English not yet heard in play.

## Package and installer (2026-12-23)

- make_release.ps1 -> release/EmpireAtWarAccess-<version>.zip (mirrors the corruption folder, the
  launcher in scripts/EawAccess/launcher) and release/EmpireAtWarAccess-Setup.exe. The version is
  <Version> in src/launcher/EawLauncher.csproj. It stops when the Windows user name is found in a file.
- The release core has no dev server (EAW_DEV off, /OPT:REF removes its code). deploy.ps1 puts the
  dev build back for work.
- The launcher is .NET 10, self-contained, one exe (49 MB): players install nothing.
- tools/installer/setup.cpp: taken over from AgeOfTheRingAccess. Finds the game through Steam's
  libraries (libraryfolders.vdf) and GOG's registry keys; install / update / remove / collect logs;
  updates itself; keeps a foreign winmm.dll as winmm.dll.before-access; desktop shortcut to the
  launcher; scripts/EawAccess/install.txt lists what was put there. Raise kSetupVersion when it changes.
  tools/installer/proven.txt: add a line after each checked game update.
- Tests: tools/installer/test-setup.ps1 -Zip release/<zip>, about 5 s, on made-up game copies. 2026-12-23:
  all pass, "github" too after publishing (the release found, downloaded and unpacked). The real dialogs
  and the administrator request were NOT tried here (they are the same code as in AgeOfTheRingAccess).
- Never run the installer from Git Bash: it rewrites /auto into a path and real dialogs open.
- Removing deletes the whole scripts/EawAccess folder but never follows folder links in it.

## Publishing

- Repository blindadventurer/EmpireAtWarAccess, public: https://github.com/blindadventurer/EmpireAtWarAccess.
  Published 2026-12-23 at the player's word: main and release v0.1.0 (zip and installer).
- The branch local-history holds the local commits before 2026-12-23 and is NEVER pushed (they carry
  a private e-mail). Push only main: git push origin main. Commits use the noreply address of
  blindadventurer (set in this repository's git config).
- .gitignore is a list of what may be published; everything else in the folder stays local.
- vendor/minhook: MinHook v1.3.4, commit c3fcafdc10146beb5919319d0683e44e3c30d537; its own .git was
  moved to downloads/minhook-upstream.git.
- Next version: raise <Version>, make_release.ps1, tests, push main, then gh release create v<version>
  with the zip and the exe, marked latest and not a prerelease (the installer reads the latest one);
  then test-setup.ps1 again.
- Logs for a bug report: the installer's "Собрать журналы" (/collectto:<folder> in tests). On the player's
  game 2026-12-23: 0.7 s, 8 files, 329 KB; the Windows name in paths is masked, but the player's name in
  the game (spoken in the skirmish list) stays in the mod log.
  The post in Russian: Пост.txt in the project folder (local, 2026-12-23).

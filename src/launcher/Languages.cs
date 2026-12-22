// Text and voice languages, chosen apart.
//
// The game runs LANGUAGE=ENGLISH; the 1C Russian localization replaces the ENGLISH files (fonts live
// in the exe). The project keeps both sets: language\english (the game's own files, saved
// 2026-11-29) and language\russian (1C, teflonny's v1.1.1 "voice + text + FoC fix"). The files split
// cleanly into two groups (compared 2026-11-29):
//   voice: Data\englishspeech.meg and Data\Audio\SFX\SFX2D_english.meg, in GameData and corruption;
//   text:  everything else: Data\Text\*.dat, the ship name lists GameData\Data\*.txt, and
//          Config.meg / Patch2.meg (GUIDIALOGS, COMMANDBARCOMPONENTS, GAMECONSTANTS: fonts and the
//          credit symbol; the 1C SFXEVENTSUNITS change there only swaps the Star Destroyer and Victory
//          Destroyer event names, which suits either voice).
// Before a start the launcher copies the files whose size differs from the chosen set.
//
// A mod with its own MasterTextFile_ENGLISH.dat hides the game's text. When the mod also ships
// MasterTextFile_RUSSIAN.dat (UFCP does), Russian text comes from a small folder
// corruption\Mods\EawAccessRU_<id>\Data\Text holding that file under the ENGLISH name, put first on
// the command line: the game's ParseCommandLine (+67D70) feeds MODPATH= and STEAMMOD= to the same
// AddModPath (+214130) in command-line order (STEAMMOD through AddSteamWorkshopMod +72210), and mod
// authors write the most important mod first.
namespace EawLauncher;

public static class Languages {
    public const string OverlayPrefix = "EawAccessRU_";

    // Whether the game's own text file is Russian now (the 1C localization copied over the game by
    // hand): half of the letters in a sample of the file are Cyrillic (UTF-16).
    public static bool GameTextRussian(string gameDir) {
        try {
            using var f = File.OpenRead(Path.Combine(gameDir, "Data", "Text", "MasterTextFile_ENGLISH.dat"));
            var b = new byte[400000];
            f.Seek(Math.Max(0, f.Length / 2 & ~1L), SeekOrigin.Begin);  // the strings, past the index
            int n = f.Read(b, 0, b.Length), cyr = 0, lat = 0;
            for (int at = 0; at < 2; at++)
                for (int i = at; i + 1 < n; i += 2) {
                    if (b[i + 1] == 4) cyr++;
                    else if (b[i + 1] == 0 && char.IsAsciiLetter((char)b[i])) lat++;
                }
            return cyr > 1000 && cyr > lat;
        } catch { return false; }
    }

    // The two language sets, or null: language\ next to the project's build folder: <project>\build\launcher\EawLauncher.exe
    public static string SetsRoot() {
        var dir = AppContext.BaseDirectory;
        for (int i = 0; i < 4 && dir != null; i++) {
            var p = Path.Combine(dir, "language");
            if (IsSetsRoot(p)) return p;
            dir = Path.GetDirectoryName(dir.TrimEnd('\\'));
        }
        return null;
    }

    public static bool IsSetsRoot(string p) =>
        !string.IsNullOrEmpty(p) && Directory.Exists(Path.Combine(p, "english")) && Directory.Exists(Path.Combine(p, "russian"));

    static bool IsVoice(string rel) {
        var r = rel.ToLowerInvariant();
        return r.EndsWith("speech.meg") || r.Contains("\\audio\\sfx\\sfx2d_english");
    }

    static IEnumerable<(string rel, string src)> Files(string root, string set, bool voice) {
        var dir = Path.Combine(root, set);
        foreach (var f in Directory.GetFiles(dir, "*", SearchOption.AllDirectories)) {
            var rel = f.Substring(dir.Length + 1);
            if (Path.GetFileName(rel).StartsWith("_")) continue;
            if (IsVoice(rel) == voice) yield return (rel, f);
        }
    }

    // Which set the game's files match now: "russian", "english" or null (mixed or unknown).
    public static string Installed(string root, string gameRoot, bool voice) {
        foreach (var set in new[] { "russian", "english" }) {
            bool all = true;
            foreach (var (rel, src) in Files(root, set, voice)) {
                var dst = Path.Combine(gameRoot, rel);
                if (!File.Exists(dst) || new FileInfo(dst).Length != new FileInfo(src).Length) { all = false; break; }
            }
            if (all) return set;
        }
        return null;
    }

    // Copies what differs; returns the number of files copied.
    public static int Apply(string root, string gameRoot, bool textRu, bool voiceRu, Action<string> say) {
        int n = 0;
        foreach (var (voice, ru) in new[] { (false, textRu), (true, voiceRu) }) {
            var set = ru ? "russian" : "english";
            var todo = Files(root, set, voice).Where(x => {
                var dst = Path.Combine(gameRoot, x.rel);
                return !File.Exists(dst) || new FileInfo(dst).Length != new FileInfo(x.src).Length;
            }).ToList();
            if (todo.Count == 0) continue;
            say((voice ? S.InstallingTheVoices : S.InstallingTheText) + (ru ? S.Russian : S.English) + S.PleaseWait);
            foreach (var (rel, src) in todo) {
                var dst = Path.Combine(gameRoot, rel);
                Directory.CreateDirectory(Path.GetDirectoryName(dst));
                File.Copy(src, dst, true);
                n++;
            }
        }
        return n;
    }

    // The Russian text folder for a mod that ships MasterTextFile_RUSSIAN.dat; null when it has none.
    public static string Overlay(string gameDir, ModInfo m) {
        var text = Path.Combine(m.Folder, "Data", "Text");
        var ru = Path.Combine(text, "MasterTextFile_RUSSIAN.dat");
        if (!File.Exists(ru)) return null;
        var name = OverlayPrefix + m.Id.Replace(':', '_');
        var dst = Path.Combine(gameDir, "Mods", name, "Data", "Text");
        Directory.CreateDirectory(dst);
        foreach (var (from, to) in new[] { ("MasterTextFile_RUSSIAN.dat", "MasterTextFile_ENGLISH.dat"),
                                           ("CreditsText_RUSSIAN.dat", "CreditsText_ENGLISH.dat") }) {
            var s = Path.Combine(text, from);
            var d = Path.Combine(dst, to);
            if (!File.Exists(s)) continue;
            if (!File.Exists(d) || new FileInfo(d).Length != new FileInfo(s).Length ||
                File.GetLastWriteTimeUtc(d) < File.GetLastWriteTimeUtc(s))
                File.Copy(s, d, true);
        }
        return "MODPATH=Mods\\" + name;
    }

    public static bool HasOwnText(ModInfo m) =>
        File.Exists(Path.Combine(m.Folder, "Data", "Text", "MasterTextFile_ENGLISH.dat"));
    public static bool HasRussianText(ModInfo m) =>
        File.Exists(Path.Combine(m.Folder, "Data", "Text", "MasterTextFile_RUSSIAN.dat"));
}

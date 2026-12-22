// Finds the game and the installed mods, and works out which mods are submods of which.
//
// Facts this rests on (2026-11-29):
// - Workshop mods of Empire at War (app 32470) download to <library>\steamapps\workshop\content\32470\<id>;
//   the library holding the game has steamapps\appmanifest_32470.acf (S:\SteamLibrary here).
// - A mod runs with STEAMMOD=<id> on the game's command line; the UFCP page says the in-game Mods
//   menu "doesn't even work on a good day" and asks for the launch option instead.
// - Submod authors write their launch lines most specific first, base mod last, e.g. Gigantic GC:
//   "STEAMMOD=2338236635 STEAMMOD=2544515545 STEAMMOD=1976399102" (300 Pop Cap, the mappack, FotR).
//   Those lines are the launcher's main source: who needs whom, and in which order.
// - The public Steam API GetPublishedFileDetails answers without a key (titles, descriptions); the
//   "required items" (GetCollectionDetails) answer result 9 for mods, so they cannot be used.
using System.Net.Http;
using System.Text.Json;
using System.Text.RegularExpressions;
using Microsoft.Win32;

namespace EawLauncher;

public class ModInfo {
    public string Id = "";            // Workshop id, or "local:<folder>" for corruption\Mods\<folder>
    public string Folder = "";
    public string Title = "";
    public string Description = "";   // BBCode as the Workshop has it
    public long Updated;              // unix time
    public long Size;                 // bytes, from the Workshop
    public bool IsLocal;
    public List<List<string>> Lines = new();  // launch lines from its own description
    // set when this is a submod: base mod id -> other submods that must load with it, in order
    // (a submod for two mods, like Shield Penetration for TR and FotR, has two bases)
    public Dictionary<string, List<string>> Bases = new();
    public bool IsSub => Bases.Count > 0;
    public string ParentBy = "";       // how the base was found, for the description
    public string Arg => IsLocal ? "MODPATH=Mods\\" + Path.GetFileName(Folder) : "STEAMMOD=" + Id;
}

public class Catalog {
    public string GameDir = "";       // ...\Star Wars Empire at War\corruption
    public string WorkshopDir = "";
    public Dictionary<string, ModInfo> Mods = new();
    public string Error = "";
    // Steam starts the game as "StarWarsG.exe LANGUAGE=ENGLISH NOARTPROCESS IGNOREASSERTS" (the mod's
    // log, launches of 2026-11-29); started with STEAMMOD alone, the game came up without sound (the
    // Sound options button disabled). The language is the one set for the game in Steam.
    public string Language = "ENGLISH";
    public string SteamArgs => "LANGUAGE=" + Language + " NOARTPROCESS IGNOREASSERTS";

    static readonly string DataDir =
        Lang.DataDir;
    static string CachePath => Path.Combine(DataDir, "workshop_cache.json");

    // Title words that name a big mod, for submods whose page gives no launch line.
    static readonly (string pattern, string id)[] TitleHints = {
        (@"thrawn'?s revenge|\bTR ?3\.\d|\[TR\b|\(TR\b", "1125571106"),
        (@"fall of the republic|\bFotR\b", "1976399102"),
        (@"remake 5\.0", "3689306867"),
        (@"remake reforged", "3372762649"),
        (@"remake 3\.5", "2894927178"),
        (@"\bremake\b|\bCWH\b|clone wars holdout", "1770851727"),
        (@"awakening of the clone wars|\bAotCW\b", "3387971722"),
        (@"awakening of the rebellion|\bAotR\b", "1397421866"),
        (@"republic at war|\bRaW\b", "1129810972"),
        (@"revan'?s revenge", "3417277973"),
        (@"age of legends|\bAoL\b", "1463042552"),
    };

    public static string FindSteam() {
        try {
            using var k = Registry.CurrentUser.OpenSubKey(@"Software\Valve\Steam");
            var p = k?.GetValue("SteamPath") as string;
            if (!string.IsNullOrEmpty(p)) return p.Replace('/', '\\');
        } catch { }
        return @"C:\Program Files (x86)\Steam";
    }

    public void Locate() {
        var steam = FindSteam();
        var libs = new List<string> { steam };
        var vdf = Path.Combine(steam, "steamapps", "libraryfolders.vdf");
        if (File.Exists(vdf))
            foreach (Match m in Regex.Matches(File.ReadAllText(vdf), "\"path\"\\s+\"([^\"]+)\""))
                libs.Add(m.Groups[1].Value.Replace("\\\\", "\\"));
        foreach (var lib in libs.Distinct(StringComparer.OrdinalIgnoreCase)) {
            if (!File.Exists(Path.Combine(lib, "steamapps", "appmanifest_32470.acf"))) continue;
            GameDir = Path.Combine(lib, "steamapps", "common", "Star Wars Empire at War", "corruption");
            WorkshopDir = Path.Combine(lib, "steamapps", "workshop", "content", "32470");
            var lang = Regex.Match(File.ReadAllText(Path.Combine(lib, "steamapps", "appmanifest_32470.acf")),
                                   @"""UserConfig""\s*\{[^}]*""language""\s+""([a-z]+)""", RegexOptions.IgnoreCase);
            if (lang.Success) Language = lang.Groups[1].Value.ToUpperInvariant();
            var test = Environment.GetEnvironmentVariable("EAWLAUNCHER_WORKSHOP");  // Claude's tests only
            if (!string.IsNullOrEmpty(test)) WorkshopDir = test;
            return;
        }
        Error = S.TheGameWasNotFoundIn;
    }

    public void Scan(bool online) {
        Mods.Clear();
        if (GameDir == "") Locate();
        if (GameDir == "") return;
        if (Directory.Exists(WorkshopDir))
            foreach (var d in Directory.GetDirectories(WorkshopDir)) {
                var id = Path.GetFileName(d);
                if (!Regex.IsMatch(id, @"^\d+$")) continue;
                Mods[id] = new ModInfo { Id = id, Folder = d, Title = S.Mod2 + id };
            }
        var local = Path.Combine(GameDir, "Mods");
        if (Directory.Exists(local))
            foreach (var d in Directory.GetDirectories(local)) {
                var name = Path.GetFileName(d);
                if (name.StartsWith(Languages.OverlayPrefix)) continue;  // the launcher's own text folders
                Mods["local:" + name] = new ModInfo { Id = "local:" + name, Folder = d, Title = name + S.ModsFolder, IsLocal = true };
            }
        ReadModinfo();
        var cache = LoadCache();
        var ids = Mods.Values.Where(m => !m.IsLocal).Select(m => m.Id).ToList();
        if (online && ids.Count > 0) {
            try { foreach (var kv in Fetch(ids)) cache[kv.Key] = kv.Value; SaveCache(cache); } catch { }
        }
        foreach (var m in Mods.Values) {
            if (cache.TryGetValue(m.Id, out var c)) {
                if (!string.IsNullOrEmpty(c.Title)) m.Title = c.Title;
                m.Description = c.Description ?? "";
                m.Updated = c.Updated;
                m.Size = c.Size;
            }
        }
        Classify();
        // names of base mods that are not downloaded, so the list can say what to subscribe to
        var missing = Mods.Values.SelectMany(m => m.Bases.Keys.Concat(m.Bases.Values.SelectMany(v => v)))
                                 .Distinct().Where(id => !Mods.ContainsKey(id) && !cache.ContainsKey(id)).ToList();
        if (online && missing.Count > 0) {
            try { foreach (var kv in Fetch(missing)) cache[kv.Key] = kv.Value; SaveCache(cache); } catch { }
        }
        names = cache;
    }

    Dictionary<string, CacheEntry> names = new();

    // modinfo.json (AlamoEngine-Tools format) names the mod; used when Steam has not answered.
    void ReadModinfo() {
        foreach (var m in Mods.Values) {
            var f = Path.Combine(m.Folder, "modinfo.json");
            if (!File.Exists(f)) continue;
            try {
                using var doc = JsonDocument.Parse(File.ReadAllText(f));
                if (doc.RootElement.TryGetProperty("name", out var n) && n.ValueKind == JsonValueKind.String)
                    m.Title = n.GetString() + (m.IsLocal ? S.ModsFolder : "");
            } catch { }
        }
    }

    public class CacheEntry {
        public string Title { get; set; } public string Description { get; set; } public long Updated { get; set; }
        public long Subs { get; set; } public long Size { get; set; }
    }

    Dictionary<string, CacheEntry> LoadCache() {
        try {
            if (File.Exists(CachePath))
                return JsonSerializer.Deserialize<Dictionary<string, CacheEntry>>(File.ReadAllText(CachePath)) ?? new();
        } catch { }
        return new();
    }

    void SaveCache(Dictionary<string, CacheEntry> c) {
        Directory.CreateDirectory(DataDir);
        File.WriteAllText(CachePath, JsonSerializer.Serialize(c));
    }

    // Titles and descriptions of Workshop items (public, no key; only the item ids are sent).
    public static Dictionary<string, CacheEntry> Fetch(List<string> ids) {
        var res = new Dictionary<string, CacheEntry>();
        using var http = new HttpClient { Timeout = TimeSpan.FromSeconds(15) };
        for (int start = 0; start < ids.Count; start += 50) {
            var part = ids.Skip(start).Take(50).ToList();
            var form = new List<KeyValuePair<string, string>> { new("itemcount", part.Count.ToString()) };
            for (int i = 0; i < part.Count; i++) form.Add(new($"publishedfileids[{i}]", part[i]));
            var resp = http.PostAsync("https://api.steampowered.com/ISteamRemoteStorage/GetPublishedFileDetails/v1/",
                                      new FormUrlEncodedContent(form)).Result;
            using var doc = JsonDocument.Parse(resp.Content.ReadAsStringAsync().Result);
            foreach (var it in doc.RootElement.GetProperty("response").GetProperty("publishedfiledetails").EnumerateArray()) {
                if (!it.TryGetProperty("title", out var t)) continue;
                res[it.GetProperty("publishedfileid").GetString()] = new CacheEntry {
                    Title = t.GetString(),
                    Description = it.TryGetProperty("description", out var d) ? d.GetString() : "",
                    Updated = it.TryGetProperty("time_updated", out var u) ? u.GetInt64() : 0,
                    Subs = Num(it, "subscriptions"),
                    Size = Num(it, "file_size"),
                };
            }
        }
        return res;
    }

    static long Num(JsonElement it, string name) {
        if (!it.TryGetProperty(name, out var v)) return 0;
        if (v.ValueKind == JsonValueKind.Number) return v.GetInt64();
        return v.ValueKind == JsonValueKind.String && long.TryParse(v.GetString(), out var n) ? n : 0;
    }

    public static List<List<string>> LaunchLines(string desc) {
        var lines = new List<List<string>>();
        foreach (Match m in Regex.Matches(desc ?? "", @"(?:STEAMMOD\s*=\s*\d+[\s,;]*)+", RegexOptions.IgnoreCase)) {
            var ids = Regex.Matches(m.Value, @"\d+").Select(x => x.Value).ToList();
            if (ids.Count > 0) lines.Add(ids);
        }
        return lines;
    }

    void Classify() {
        foreach (var m in Mods.Values) m.Lines = m.IsLocal ? new() : LaunchLines(m.Description);
        foreach (var m in Mods.Values) {
            if (m.IsLocal) continue;
            // per base: the shortest line of its own page where it stands before that base (lines
            // starting with it first: the others show it combined with an addon)
            var cand = m.Lines.Where(l => l.Count >= 2 && l.Contains(m.Id) && l[^1] != m.Id)
                              .OrderBy(l => l[0] == m.Id ? 0 : 1).ThenBy(l => l.Count);
            foreach (var l in cand) {
                if (m.Bases.ContainsKey(l[^1])) continue;
                int at = l.IndexOf(m.Id);
                m.Bases[l[^1]] = l.Skip(at + 1).Take(l.Count - at - 2).ToList();
            }
            if (m.IsSub) {
                m.ParentBy = S.ByTheLaunchLineOnThe;
                continue;
            }
            // its page launches it alone: a mod of its own, unless its title calls it a submod
            if (m.Lines.Any(l => l.Count == 1 && l[0] == m.Id) &&
                !Regex.IsMatch(m.Title, @"sub-?mod", RegexOptions.IgnoreCase)) continue;
            foreach (var (pattern, id) in TitleHints) {
                if (id == m.Id || !Regex.IsMatch(m.Title, pattern, RegexOptions.IgnoreCase)) continue;
                if (IsKnownBase(m.Id)) break;
                m.Bases[id] = new List<string>();
                m.ParentBy = S.ByItsTitle;
                break;
            }
        }
        // a base that is itself a submod: follow it down to the real base (e.g. a patch for a submod)
        for (int pass = 0; pass < 5; pass++)
            foreach (var m in Mods.Values)
                foreach (var baseId in m.Bases.Keys.ToList()) {
                    if (!Mods.TryGetValue(baseId, out var b) || !b.IsSub) continue;
                    var req = m.Bases[baseId];
                    m.Bases.Remove(baseId);
                    foreach (var kv in b.Bases)
                        if (!m.Bases.ContainsKey(kv.Key))
                            m.Bases[kv.Key] = req.Append(baseId).Concat(kv.Value).Distinct().ToList();
                }
    }

    // The big mod a title names ("... for Thrawn's Revenge"), or null.
    public static string BaseFromTitle(string title, string selfId = null) {
        if (string.IsNullOrEmpty(title)) return null;
        foreach (var (pattern, id) in TitleHints)
            if (id != selfId && Regex.IsMatch(title, pattern, RegexOptions.IgnoreCase)) return id;
        return null;
    }

    public static bool IsBigModId(string id) => IsKnownBase(id);

    static bool IsKnownBase(string id) => TitleHints.Any(h => h.id == id) || id == "1548018187";

    public IEnumerable<ModInfo> MainMods() =>
        Mods.Values.Where(m => !m.IsSub).OrderBy(m => m.IsLocal).ThenBy(m => m.Title, StringComparer.CurrentCultureIgnoreCase);

    public IEnumerable<ModInfo> SubmodsOf(string baseId) =>
        Mods.Values.Where(m => m.Bases.ContainsKey(baseId)).OrderBy(m => m.Title, StringComparer.CurrentCultureIgnoreCase);

    // Submods whose base is not downloaded: shown so the player knows what is missing.
    public IEnumerable<ModInfo> Orphans() =>
        Mods.Values.Where(m => m.IsSub && !m.Bases.Keys.Any(Mods.ContainsKey));

    public string NameOf(string id) =>
        Mods.TryGetValue(id, out var m) ? m.Title
        : names.TryGetValue(id, out var c) && !string.IsNullOrEmpty(c.Title) ? c.Title : S.Mod + id;

    // The command line: chosen submods (plus what they need) most specific first, the base last.
    // The order comes from every launch line on the installed mods' pages (a before b when some
    // line has a before b); the player's own order breaks ties.
    public List<string> Order(string baseId, List<string> chosen, out List<string> missingOut) {
        var missing = new List<string>();
        missingOut = missing;
        var set = new List<string>();
        void Add(string id) {
            if (set.Contains(id) || id == baseId) return;
            if (Mods.TryGetValue(id, out var m)) {
                if (baseId != null && m.Bases.TryGetValue(baseId, out var req)) foreach (var r in req) Add(r);
            }
            else if (!missing.Contains(id)) missing.Add(id);
            set.Add(id);
        }
        foreach (var c in chosen) Add(c);
        var before = new HashSet<(string, string)>();
        foreach (var m in Mods.Values)
            foreach (var l in m.Lines)
                for (int i = 0; i < l.Count; i++)
                    for (int j = i + 1; j < l.Count; j++) before.Add((l[i], l[j]));
        var result = new List<string>();
        var left = new List<string>(set);
        while (left.Count > 0) {
            var next = left.FirstOrDefault(a => !left.Any(b => b != a && before.Contains((b, a)) && !before.Contains((a, b))))
                       ?? left[0];
            result.Add(next);
            left.Remove(next);
        }
        if (baseId != null) result.Add(baseId);
        return result;
    }

    public string ArgOf(string id) => Mods.TryGetValue(id, out var m) ? m.Arg : "STEAMMOD=" + id;

    // A short readable text from the Workshop BBCode.
    public static string Plain(string bb, int max) {
        var s = bb ?? "";
        s = Regex.Replace(s, @"\[img\].*?\[/img\]", "", RegexOptions.IgnoreCase | RegexOptions.Singleline);
        s = Regex.Replace(s, @"\[url=[^\]]*\](.*?)\[/url\]", "$1", RegexOptions.IgnoreCase | RegexOptions.Singleline);
        s = Regex.Replace(s, @"\[\*\]", "- ");
        s = Regex.Replace(s, @"\[/?[a-z0-9]+(=[^\]]*)?\]", "", RegexOptions.IgnoreCase);
        s = Regex.Replace(s, @"[ \t]+", " ");
        s = Regex.Replace(s, @"(\r?\n\s*){3,}", "\r\n\r\n").Trim();
        s = s.Replace("\r\n", "\n").Replace("\n", "\r\n");
        return s.Length > max ? s.Substring(0, max) + " ..." : s;
    }
}

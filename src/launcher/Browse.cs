// The Workshop catalog shown on the launcher's second tab: our curated list (catalog.json, sections
// and Russian notes from tools/make_modlist.py) joined with what Steam says now: the most subscribed
// items, a search for the big mod that is on, their required items (Workshop children), titles,
// descriptions, subscriber counts and sizes (public web API), and the account's subscription state.
using System.Text.Json;

namespace EawLauncher;

public class Entry {
    public string Id = "";
    public string Title = "";
    public string Note = "";          // our Russian note
    public string Category = "";      // our section, or one of the automatic ones
    public string NeedsText = "";     // our note on the base mod
    public string Description = "";
    public long Subs, Size, Updated;
    public List<string> Children = new();  // the Workshop's required items
    public string BaseId;              // the big mod it belongs to, when known
    public bool Visual;                // only looks: textures, interface, icons, wreckage, camera
}

public class Browse {
    public static string CatSubs => S.SubmodsForTheModThatIs;
    public static string CatBig => S.BigModsNewErasFactionsUnits;
    public static string CatOther => S.OtherPopularWorkshopMods;
    public static string CatTrend => S.TrendingNow;
    public static string CatNew => S.NewMods;
    public static string CatVisual => S.LooksOnlyGraphicsInterfaceWreckageCamera;
    public List<string> TrendIds = new(), NewIds = new();
    static readonly string ListsPath = Path.Combine(Lang.DataDir, "browse_lists.json");
    public Dictionary<string, Entry> Items = new();
    public List<string> CuratedCategories = new();
    public string Status = "";

    static readonly string CachePath = Path.Combine(Lang.DataDir, "browse_cache.json");

    class CuratedRow {
        public string id { get; set; } public string category { get; set; } public string note { get; set; }
        public string needs { get; set; } public string title { get; set; } public double size_gb { get; set; }
    }

    // catalog_en.json: our notes by mod id, and the section and base names by their Russian text.
    class English {
        public Dictionary<string, string> categories { get; set; } = new();
        public Dictionary<string, string> needs { get; set; } = new();
        public Dictionary<string, string> notes { get; set; } = new();
    }
    static English LoadEnglish() {
        try { return JsonSerializer.Deserialize<English>(File.ReadAllText(Path.Combine(AppContext.BaseDirectory, "catalog_en.json"))); }
        catch { return null; }
    }

    public void LoadCurated() {
        var p = Path.Combine(AppContext.BaseDirectory, "catalog.json");
        if (!File.Exists(p)) return;
        var en = Lang.Russian ? null : LoadEnglish();
        try {
            foreach (var r in JsonSerializer.Deserialize<List<CuratedRow>>(File.ReadAllText(p)) ?? new()) {
                if (en != null) {
                    if (en.notes.TryGetValue(r.id, out var n)) r.note = n;
                    if (r.category != null && en.categories.TryGetValue(r.category, out var c)) r.category = c;
                    if (r.needs != null && en.needs.TryGetValue(r.needs, out var b)) r.needs = b;
                }
                if (!Items.TryGetValue(r.id, out var e)) Items[r.id] = e = new Entry { Id = r.id };
                e.Title = string.IsNullOrEmpty(e.Title) ? r.title : e.Title;
                e.Note = r.note ?? "";
                e.Category = r.category ?? "";
                e.NeedsText = r.needs ?? "";
                if (e.Size == 0) e.Size = (long)(r.size_gb * 1e9);
                if (!CuratedCategories.Contains(e.Category)) CuratedCategories.Add(e.Category);
            }
        } catch { }
    }

    class Cached { public string Title { get; set; } public string Description { get; set; } public long Subs { get; set; }
                   public long Size { get; set; } public long Updated { get; set; } public List<string> Children { get; set; } }

    public void LoadCache() {
        try {
            if (File.Exists(ListsPath)) {
                var l = JsonSerializer.Deserialize<Dictionary<string, List<string>>>(File.ReadAllText(ListsPath));
                if (l != null) { TrendIds = l.GetValueOrDefault("trend") ?? new(); NewIds = l.GetValueOrDefault("new") ?? new(); }
            }
        } catch { }
        try {
            if (!File.Exists(CachePath)) return;
            foreach (var kv in JsonSerializer.Deserialize<Dictionary<string, Cached>>(File.ReadAllText(CachePath)) ?? new()) {
                if (!Items.TryGetValue(kv.Key, out var e)) Items[kv.Key] = e = new Entry { Id = kv.Key, Category = CatOther };
                Apply(e, kv.Value.Title, kv.Value.Description, kv.Value.Subs, kv.Value.Size, kv.Value.Updated);
                if (kv.Value.Children != null && kv.Value.Children.Count > 0) e.Children = kv.Value.Children;
            }
        } catch { }
    }

    void SaveCache() {
        try {
            Directory.CreateDirectory(Path.GetDirectoryName(CachePath));
            var d = Items.Values.Where(e => e.Description != "" || e.Children.Count > 0).ToDictionary(e => e.Id, e => new Cached {
                Title = e.Title, Description = e.Description, Subs = e.Subs, Size = e.Size, Updated = e.Updated, Children = e.Children });
            File.WriteAllText(CachePath, JsonSerializer.Serialize(d));
            File.WriteAllText(ListsPath, JsonSerializer.Serialize(new Dictionary<string, List<string>> { ["trend"] = TrendIds, ["new"] = NewIds }));
        } catch { }
    }

    static void Apply(Entry e, string title, string desc, long subs, long size, long updated) {
        if (!string.IsNullOrEmpty(title)) e.Title = title;
        if (!string.IsNullOrEmpty(desc)) e.Description = desc;
        if (subs > 0) e.Subs = subs;
        if (size > 0) e.Size = size;
        if (updated > 0) e.Updated = updated;
    }

    // Steam's live data (needs the Steam API open); searchFor: the short name of the big mod that is on.
    public void Refresh(SteamWorkshop w, string searchFor, string baseId) {
        var found = new List<SteamWorkshop.Found>();
        found.AddRange(w.Popular(6));
        if (!string.IsNullOrEmpty(searchFor)) found.AddRange(w.Popular(4, searchFor));
        var trend = w.Query(SteamWorkshop.ByTrend, 2);
        var fresh = w.Query(SteamWorkshop.ByDate, 2);
        if (trend.Count > 0) TrendIds = trend.Select(f => f.Id.ToString()).Distinct().ToList();
        if (fresh.Count > 0) NewIds = fresh.Select(f => f.Id.ToString()).Distinct().ToList();
        found.AddRange(trend);
        found.AddRange(fresh);
        var known = Items.Keys.Select(k => ulong.TryParse(k, out var u) ? u : 0).Where(u => u != 0);
        var have = new HashSet<ulong>(found.Select(f => f.Id));
        found.AddRange(w.Details(known.Where(u => !have.Contains(u))));
        foreach (var f in found) {
            var id = f.Id.ToString();
            if (!Items.TryGetValue(id, out var e)) Items[id] = e = new Entry { Id = id, Category = CatOther };
            if (string.IsNullOrEmpty(e.Title)) e.Title = f.Title;
            e.Children = f.Children.Select(c => c.ToString()).ToList();
        }
        // the required items themselves, so their names can be shown
        var missing = Items.Values.SelectMany(e => e.Children).Distinct().Where(c => !Items.ContainsKey(c)).ToList();
        foreach (var c in missing) Items[c] = new Entry { Id = c, Category = CatOther };
        try {
            foreach (var kv in Catalog.Fetch(Items.Keys.ToList()))
                if (Items.TryGetValue(kv.Key, out var e)) Apply(e, kv.Value.Title, kv.Value.Description, kv.Value.Subs, kv.Value.Size, kv.Value.Updated);
        } catch { Status = S.TheDescriptionsDidNotLoadNo; }
        Classify();
        SaveCache();
    }

    // Which big mod each entry belongs to, and the automatic categories.
    public void Classify() {
        foreach (var e in Items.Values) {
            e.BaseId = null;
            // 1. the Workshop's required items: a big mod among them
            var big = e.Children.FirstOrDefault(c => IsBig(c));
            // 2. the launch lines on its page: the last id is the base
            if (big == null) {
                var line = Catalog.LaunchLines(e.Description).Where(l => l.Count >= 2 && l.Contains(e.Id) && l[^1] != e.Id)
                                  .OrderBy(l => l[0] == e.Id ? 0 : 1).ThenBy(l => l.Count).FirstOrDefault();
                big = line?[^1];
            }
            // 3. our note or its title names the big mod
            big ??= Catalog.BaseFromTitle(e.NeedsText, e.Id);
            if (big == null && !IsBig(e.Id) && System.Text.RegularExpressions.Regex.IsMatch(e.Title ?? "", "sub-?mod|patch|for ", System.Text.RegularExpressions.RegexOptions.IgnoreCase))
                big = Catalog.BaseFromTitle(e.Title, e.Id);
            if (big != e.Id) e.BaseId = big;
            if (e.Category == CatOther || e.Category == CatBig || e.Category == "") {
                if (e.BaseId == null && e.Children.Count == 0 && (IsBig(e.Id) || e.Size >= 1_500_000_000)) e.Category = CatBig;
                else if (e.Category == "" ) e.Category = CatOther;
            }
        }
        foreach (var e in Items.Values) e.Visual = IsVisual(e);
    }

    // Mods that only change looks, by their title and Workshop text (checked on the 468 cached
    // items, 2026-11-30: UI sub-mods, "Wreckage & Bodies Stay", icon restoration, particles, the
    // tactical camera). Never a big mod, another mod's required item, our big mods or other
    // universes, anything of 3 GB or more, or a title that also names gameplay (unit cap...).
    static readonly System.Text.RegularExpressions.Regex VisualWords = new(
        @"\b(textures?|retextur\w*|reskin\w*|skins?|hd|4k|2k|reshade|shaders?|lighting|visuals?|visually|graphics?|graphical|" +
        @"interface|ui|hud|icons?|cursors?|loading screens?|wreck(age)?|wrekage|bodies|explosions?|particles?|" +
        @"laser colou?rs?|portraits?|cosmetic|eye candy|camera)\b", System.Text.RegularExpressions.RegexOptions.IgnoreCase);
    static readonly System.Text.RegularExpressions.Regex GameWords = new(
        @"\b(units?|factions?|heroes|campaigns?|gc|galactic conquest|balance|ai|abilit\w*|planets?|maps?|economy|income|" +
        @"pop cap|unit cap|gameplay|mechanics?|story|missions?|ships?|fleets?|music|voices?|sounds?|audio|playable|clones?|" +
        @"troopers?|frigates?|cruisers?|destroyers?|starfighters?|roster|era)\b", System.Text.RegularExpressions.RegexOptions.IgnoreCase);

    bool IsVisual(Entry e) {
        if (IsBig(e.Id) || e.Size >= 3_000_000_000 || e.Category.StartsWith(S.OtherUniverses)) return false;
        if (Items.Values.Any(o => o.Children.Contains(e.Id))) return false;
        var t = e.Title ?? "";
        var d = e.Description ?? "";
        var all = t + " " + (d.Length > 2000 ? d.Substring(0, 2000) : d);
        if (VisualWords.IsMatch(t) && !GameWords.IsMatch(t)) return true;
        return VisualWords.Matches(all).Count >= 3 && !GameWords.IsMatch(all);
    }

    bool IsBig(string id) =>
        Catalog.IsBigModId(id) || (Items.TryGetValue(id, out var e) && e.Category.StartsWith(S.BigMods));

    // Everything an entry needs, most specific first: its required items, then what its launch lines
    // name before the base, then the base.
    public List<string> Required(Entry e) {
        var req = new List<string>(e.Children);
        foreach (var l in Catalog.LaunchLines(e.Description).Where(l => l.Count >= 2 && l[0] == e.Id).OrderBy(l => l.Count).Take(1))
            foreach (var id in l.Skip(1)) if (!req.Contains(id)) req.Add(id);
        if (e.BaseId != null && !req.Contains(e.BaseId)) req.Add(e.BaseId);
        req.Remove(e.Id);
        return req;
    }

    public IEnumerable<string> Categories(string onTitle) {
        if (onTitle != null) yield return CatSubs + ": " + onTitle;
        yield return CatTrend;
        yield return CatNew;
        foreach (var c in CuratedCategories) yield return c;
        yield return CatOther;
        yield return CatVisual;
    }

    public IEnumerable<Entry> InCategory(string cat, string onId) {
        if (cat == CatTrend || cat == CatNew)  // Steam's own order
            return (cat == CatTrend ? TrendIds : NewIds).Select(id => Items.GetValueOrDefault(id))
                   .Where(e => e != null && !e.Visual && !string.IsNullOrEmpty(e.Title));
        IEnumerable<Entry> list;
        if (cat == CatVisual) list = Items.Values.Where(e => e.Visual);
        else if (cat.StartsWith(CatSubs)) list = Items.Values.Where(e => onId != null && e.BaseId == onId && !e.Visual);
        else list = Items.Values.Where(e => e.Category == cat && !e.Visual);
        return list.Where(e => !string.IsNullOrEmpty(e.Title)).OrderByDescending(e => e.Subs).ThenBy(e => e.Title);
    }

    public string NameOf(string id) => Items.TryGetValue(id, out var e) && !string.IsNullOrEmpty(e.Title) ? e.Title : S.Mod + id;
}

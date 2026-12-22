namespace EawLauncher;

static class Program {
    [STAThread]
    static void Main(string[] args) {
        var where = new Catalog();
        where.Locate();
        Lang.Load(where.GameDir);
        if (args.Length > 0 && args[0] == "--steamtest") {  // for Claude: read-only Workshop check
            var c = new Catalog(); c.Locate();
            var o = new List<string>();
            using (var w = new SteamWorkshop()) {
                if (!w.Open(c.GameDir)) o.Add("open failed: " + w.Error);
                else {
                    var pop = w.Popular(1);
                    o.Add("popular page 1: " + pop.Count);
                    foreach (var f in pop.Take(8)) o.Add($"  {f.Id} {f.Title} children: {string.Join(",", f.Children)}");
                    foreach (var f in w.Details(new ulong[] { 3447786229, 3552341259, 3843264134, 1125571106 }))
                        o.Add($"DETAIL {f.Id} {f.Title} children: {string.Join(",", f.Children)}");
                    var srch = w.Popular(1, "Thrawn");
                    o.Add("search Thrawn: " + srch.Count + " first: " + string.Join(" | ", srch.Take(5).Select(x => x.Title)));
                    o.Add("state UFCP: " + w.State(1548018187) + ", state TR: " + w.State(1125571106));
                }
            }
            File.WriteAllLines(Path.Combine(Path.GetTempPath(), "eawlauncher_steam.txt"), o);
            return;
        }
        if (args.Length > 0 && args[0] == "--browsetest") {  // for Claude: the catalog, read-only
            var c = new Catalog(); c.Locate();
            var b = new Browse(); b.LoadCurated(); b.LoadCache();
            var o = new List<string>();
            using (var w = new SteamWorkshop()) {
                if (!w.Open(c.GameDir)) o.Add("open failed: " + w.Error);
                else b.Refresh(w, "Thrawn's Revenge", "1125571106");
            }
            o.Add("items: " + b.Items.Count + " status: " + b.Status);
            foreach (var cat in b.Categories("EaWX: Thrawn's Revenge")) {
                var list = b.InCategory(cat, "1125571106").ToList();
                o.Add("== " + cat + ": " + list.Count);
                foreach (var e in list.Take(6))
                    o.Add($"   {e.Id} {e.Title} | subs {e.Subs} | size {e.Size} | base {e.BaseId} | needs {string.Join(",", b.Required(e).Select(b.NameOf))}");
            }
            File.WriteAllLines(Path.Combine(Path.GetTempPath(), "eawlauncher_browse.txt"), o);
            return;
        }
        if (args.Length > 0 && args[0] == "--dump") {  // for Claude: print what the scan found
            Dump(args.Length > 1 && args[1] == "--offline");
            return;
        }
        if (args.Length > 1 && args[0] == "--uidump") {  // for Claude: the window's controls, never shown
            Lang.Russian = args[1] == "ru";
            ApplicationConfiguration.Initialize();
            using var form = new MainForm();
            File.WriteAllLines(Path.Combine(Path.GetTempPath(), "eawlauncher_ui.txt"), form.DumpControls());
            return;
        }
        ApplicationConfiguration.Initialize();
        Application.Run(new MainForm());
    }

    static void Dump(bool offline) {
        var c = new Catalog();
        c.Scan(!offline);
        var o = new List<string> { "game: " + c.GameDir, "workshop: " + c.WorkshopDir, "error: " + c.Error, "mods: " + c.Mods.Count, "steam args: " + c.SteamArgs };
        foreach (var m in c.MainMods()) {
            o.Add("MAIN " + m.Id + " " + m.Title);
            foreach (var s in c.SubmodsOf(m.Id))
                o.Add("   SUB " + s.Id + " " + s.Title + " [" + s.ParentBy + "] needs: " + string.Join(",", s.Bases[m.Id]) +
                      " -> " + string.Join(" ", c.Order(m.Id, new List<string> { s.Id }, out _).Select(c.ArgOf)));
        }
        var lr = Languages.SetsRoot();
        if (lr != null && c.GameDir != "") {
            var gr = Path.GetDirectoryName(c.GameDir);
            o.Add("language sets: " + lr + ", text now: " + Languages.Installed(lr, gr, false) + ", voice now: " + Languages.Installed(lr, gr, true));
        }
        foreach (var m in c.Mods.Values) o.Add("TEXT " + m.Id + " own " + Languages.HasOwnText(m) + " ru " + Languages.HasRussianText(m));
        foreach (var s in c.Orphans()) o.Add("ORPHAN " + s.Id + " " + s.Title + " bases: " + string.Join(",", s.Bases.Keys));
        var path = Path.Combine(Path.GetTempPath(), "eawlauncher_dump.txt");
        File.WriteAllLines(path, o);
    }
}

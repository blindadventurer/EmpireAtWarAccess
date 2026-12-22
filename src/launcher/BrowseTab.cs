// The "Каталог мастерской" tab. Tab goes: Section list, Mods of the section, Description, buttons.
//   Section       our sections (big mods, submods of the mod that is on, vanilla improvements,
//                 Russian translations, unit caps and cheats, other universes, other popular mods)
//   Mods          name, state (downloaded / subscribed, downloading / not subscribed), subscribers
//   Description   our Russian note, what must be installed with it and whether it is there, size,
//                 date, the Workshop text
//   Subscribe     subscribes the mod and every required item not yet subscribed, for the account
//                 signed in to Steam, after a yes/no question listing them with sizes; then the
//                 launcher reports the download as it goes
//   Open in Steam opens the mod's page in the Steam client (steam://url/CommunityFilePage/<id>)
// Enter does nothing here (no accidental subscription); Escape closes the launcher.
using System.Diagnostics;

namespace EawLauncher;

public partial class MainForm {
    readonly Browse browse = new();
    readonly SteamWorkshop steam = new();
    readonly object steamLock = new();
    readonly System.Windows.Forms.Timer watchTimer = new() { Interval = 2000 };
    readonly ListBox catList = new() { IntegralHeight = false };
    readonly ListBox itemList = new() { IntegralHeight = false };
    readonly TextBox itemInfo = new() { Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Vertical, WordWrap = true };
    readonly Button subscribe = new() { Text = S.SubscribeWithTheRequiredMods, AutoSize = true };
    readonly Button openPage = new() { Text = S.OpenThePageInSteam, AutoSize = true };
    readonly Button reload = new() { Text = S.ReloadTheCatalog, AutoSize = true };
    readonly Button status = new() { Text = S.DownloadStateF2, AutoSize = true };
    readonly Button unsubscribe = new() { Text = S.UnsubscribeAndDelete, AutoSize = true };
    readonly Dictionary<string, (string folder, long until)> removing = new();  // id -> folder, deadline
    bool browseLoaded, browseBusy;
    readonly Dictionary<string, int> watching = new();  // id -> last spoken percent (steps of 10)

    class ItemRow {
        public string Id; public string Text;
        public override string ToString() => Text;
    }

    Control BuildBrowse() {
        var lCat = new Label { Text = S.Section, AutoSize = true };
        var lItems = new Label { Text = S.ModsInTheSection, AutoSize = true };
        var lInfo = new Label { Text = S.ModDescription, AutoSize = true };
        catList.AccessibleName = S.Section2;
        itemList.AccessibleName = S.ModsInTheSection2;
        itemInfo.AccessibleName = S.ModDescription2;
        var grid = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 1, Padding = new Padding(8) };
        foreach (var (t, v) in new (SizeType, float)[] { (SizeType.AutoSize, 0), (SizeType.Percent, 20), (SizeType.AutoSize, 0),
                     (SizeType.Percent, 35), (SizeType.AutoSize, 0), (SizeType.Percent, 45), (SizeType.AutoSize, 0) })
            grid.RowStyles.Add(new RowStyle(t, v));
        foreach (Control c in new Control[] { catList, itemList, itemInfo }) c.Dock = DockStyle.Fill;
        var buttons = new FlowLayoutPanel { AutoSize = true, Dock = DockStyle.Fill };
        buttons.Controls.AddRange(new Control[] { subscribe, unsubscribe, openPage, reload, status });
        foreach (var c in new Control[] { lCat, catList, lItems, itemList, lInfo, itemInfo, buttons }) grid.Controls.Add(c);

        catList.SelectedIndexChanged += (s, e) => FillItems();
        itemList.SelectedIndexChanged += (s, e) => ShowItem();
        itemList.Enter += (s, e) => ShowItem();
        subscribe.Click += (s, e) => Subscribe();
        openPage.Click += (s, e) => OpenPage();
        reload.Click += (s, e) => RefreshBrowse();
        watchTimer.Tick += (s, e) => WatchTick();
        status.Click += (s, e) => SayDownloads();
        unsubscribe.Click += (s, e) => { if (Current() is Entry x) Unsubscribe(x.Id); };
        return grid;
    }

    // Spoken through the screen reader (heard with the window in the background too), queued behind
    // what it is reading; a UI Automation notification when Prism is not there.
    void Say(string s) {
        if (Speech.Say(s)) return;
        try {
            itemInfo.AccessibilityObject.RaiseAutomationNotification(System.Windows.Forms.Automation.AutomationNotificationKind.Other,
                System.Windows.Forms.Automation.AutomationNotificationProcessing.ImportantMostRecent, s);
        } catch { }
    }

    void BrowseShown() {
        if (browseLoaded) return;
        browseLoaded = true;
        browse.LoadCurated();
        browse.LoadCache();
        browse.Classify();
        FillCategories();
        RefreshBrowse();
    }

    void BrowseOnChanged() {
        if (!browseLoaded) return;
        FillCategories();
    }

    string OnTitle() => onId != null && cat.Mods.TryGetValue(onId, out var m) ? m.Title : null;

    // The text to search the Workshop for the submods of the mod that is on.
    static readonly Dictionary<string, string> SearchNames = new() {
        ["1125571106"] = "Thrawn's Revenge", ["1976399102"] = "Fall of the Republic", ["1129810972"] = "Republic at War",
        ["1770851727"] = "Remake", ["3689306867"] = "Remake 5.0", ["1397421866"] = "Awakening of the Rebellion",
        ["3387971722"] = "Awakening of the Clone Wars", ["3417277973"] = "Revan's Revenge", ["1548018187"] = "UFCP",
    };

    string SearchText() {
        if (onId == null) return null;
        if (SearchNames.TryGetValue(onId, out var n)) return n;
        var t = OnTitle() ?? "";
        t = System.Text.RegularExpressions.Regex.Replace(t, @"\(.*?\)|\[.*?\]|\bv?\d+(\.\d+)+\w*|EaWX:|Empire at War Expanded:", " ");
        var words = t.Split(new[] { ' ', ':', '-', '|' }, StringSplitOptions.RemoveEmptyEntries).Take(3);
        return string.Join(" ", words);
    }

    void FillCategories() {
        var keep = catList.SelectedItem as string;
        catList.Items.Clear();
        foreach (var c in browse.Categories(OnTitle())) catList.Items.Add(c);
        int i = keep == null ? -1 : catList.Items.IndexOf(keep);
        if (i < 0 && keep != null && keep.StartsWith(Browse.CatSubs)) i = 0;
        catList.SelectedIndex = catList.Items.Count == 0 ? -1 : Math.Max(0, i);
    }

    string StateText(string id) {
        if (cat.Mods.ContainsKey(id)) return S.Downloaded;
        uint st = 0;
        if (ulong.TryParse(id, out var u) && Monitor.TryEnter(steamLock)) {
            try { st = steam.State(u); } finally { Monitor.Exit(steamLock); }
        }
        if ((st & SteamWorkshop.StateInstalled) != 0) return S.Downloaded;
        if ((st & (SteamWorkshop.StateDownloading | SteamWorkshop.StatePending)) != 0) return S.Downloading;
        if ((st & SteamWorkshop.StateSubscribed) != 0) return S.SubscribedWaitingForTheDownload;
        return S.NotSubscribed;
    }

    static new string Size(long b) => b <= 0 ? "" : b >= 1_000_000_000 ? $"{b / 1e9:0.#} {S.Gb}" : $"{Math.Max(1, b / 1_000_000)} {S.Mb}";

    void FillItems() {
        itemList.Items.Clear();
        if (catList.SelectedItem is not string c) return;
        foreach (var e in browse.InCategory(c, onId)) {
            var t = e.Title + ", " + StateText(e.Id);
            if (e.Size > 0) t += S.OnDisk + Size(e.Size);
            if (e.Subs > 0) t += S.Subscribers + e.Subs.ToString("N0");
            itemList.Items.Add(new ItemRow { Id = e.Id, Text = t });
        }
        if (itemList.Items.Count == 0)
            itemList.Items.Add(new ItemRow { Id = null, Text = c.StartsWith(Browse.CatSubs) ? S.NoSubmodsFoundReloadTheCatalog : S.Empty });
        itemList.SelectedIndex = 0;
    }

    Entry Current() => itemList.SelectedItem is ItemRow r && r.Id != null && browse.Items.TryGetValue(r.Id, out var e) ? e : null;

    void ShowItem() {
        var e = Current();
        if (e == null) { itemInfo.Text = browse.Status; return; }
        var t = e.Title + S.State + StateText(e.Id);
        if (e.Note != "") t += "\r\n" + e.Note;
        var req = browse.Required(e);
        if (req.Count > 0)
            t += S.MustBeInstalledWithIt + string.Join("; ", req.Select(r => browse.NameOf(r) + " (" + StateText(r) + ")"));
        else
            t += S.NoRequiredModsAreNamed;
        if (e.BaseId != null) t += S.AddOnFor + browse.NameOf(e.BaseId);
        if (e.Visual) t += S.ByItsDescriptionItChangesOnly;
        var reqSize = req.Where(r => StateText(r) == S.NotSubscribed).Sum(r => browse.Items.TryGetValue(r, out var x) ? x.Size : 0);
        if (e.Size > 0) t += S.OnDiskItTakes + Size(e.Size) + (reqSize > 0 ? S.WithTheRequiredModsNotYet + Size(e.Size + reqSize) : "") +
                             S.TheDownloadIsUsuallySmallerSteam;
        var meta = new List<string>();
        if (e.Subs > 0) meta.Add(S.Subscribers2 + e.Subs.ToString("N0"));
        if (e.Updated > 0) meta.Add(S.Updated + DateTimeOffset.FromUnixTimeSeconds(e.Updated).LocalDateTime.ToString("d MMMM yyyy"));
        meta.Add(S.Number + e.Id);
        t += "\r\n" + string.Join(", ", meta);
        var d = Catalog.Plain(e.Description, 6000);
        t += d.Length > 0 ? S.WorkshopDescription + d : S.TheWorkshopDescriptionIsNotLoaded;
        itemInfo.Text = t;
    }

    async void RefreshBrowse() {
        if (browseBusy) return;
        browseBusy = true;
        reload.Enabled = false;
        Say(S.LoadingTheCatalogFromSteamThis);
        string search = SearchText(), on = onId, err = "";
        await Task.Run(() => {
            lock (steamLock) {
                if (!steam.Open(cat.GameDir)) { err = steam.Error; return; }
                browse.Refresh(steam, search, on);
            }
        });
        browseBusy = false;
        reload.Enabled = true;
        FillCategories();
        if (err != "") { browse.Status = err + S.TheSavedCatalogIsShown; Say(browse.Status); }
        else Say(S.CatalogReloadedMods + browse.Items.Count);
    }

    void OpenPage() {
        var e = Current();
        if (e == null) return;
        try { Process.Start(new ProcessStartInfo("steam://url/CommunityFilePage/" + e.Id) { UseShellExecute = true }); }
        catch (Exception x) { Tell(S.CouldNotOpenThePage + x.Message); }
    }

    void Subscribe() {
        var e = Current();
        if (e == null) return;
        var all = new List<string> { e.Id };
        all.AddRange(browse.Required(e));
        var todo = all.Where(id => StateText(id) == S.NotSubscribed).ToList();
        if (todo.Count == 0) { Tell(S.YouAreAlreadySubscribedToThis); return; }
        var list = string.Join("\r\n", todo.Select(id => {
            var s = browse.Items.TryGetValue(id, out var x) ? Size(x.Size) : "";
            return "- " + browse.NameOf(id) + (s != "" ? ", " + s : "");
        }));
        long sum = todo.Sum(id => browse.Items.TryGetValue(id, out var x) ? x.Size : 0);
        if (MessageBox.Show(this, S.SubscribeInSteamTo + list + (sum > 0 ? S.ItTakesOnDisk + Size(sum) + S.TheDownloadIsUsuallySmallerSteam : "") +
                                  S.SteamDownloadsThemByItselfContinue,
                            S.Subscription, MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return;
        var bad = new List<string>();
        lock (steamLock) {
            if (!steam.Open(cat.GameDir)) { Tell(steam.Error); return; }
            foreach (var id in todo) {
                if (steam.Subscribe(ulong.Parse(id), out var why)) watching[id] = -1;
                else bad.Add(browse.NameOf(id) + ": " + why);
            }
        }
        Log("subscribe: " + string.Join(",", todo) + (bad.Count > 0 ? " failed: " + string.Join("; ", bad) : ""));
        if (bad.Count > 0) Tell(S.CouldNotSubscribe + string.Join("; ", bad));
        int ok = todo.Count - bad.Count;
        if (ok > 0) {
            Say(S.SubscribedMods + ok + S.SteamIsDownloadingIWillTell);
            watchTimer.Start();
        }
        FillItems();
    }

    // Downloads Steam is doing for this game: started here, elsewhere, or updates. Called at start
    // when Steam's download folder for the game is not empty, and by F2.
    void FindDownloads() {
        lock (steamLock) {
            if (!steam.Open(cat.GameDir)) return;
            foreach (var u in steam.Subscribed())
                if (SteamWorkshop.Busy(steam.State(u)) && !watching.ContainsKey(u.ToString())) watching[u.ToString()] = -1;
        }
        if (watching.Count > 0) watchTimer.Start();
    }

    // Steam keeps a download in steamapps\workshop\downloads\32470 until it is done.
    bool DownloadsPending() {
        try {
            var d = Path.Combine(Path.GetDirectoryName(cat.WorkshopDir), "..", "downloads", "32470");
            return Directory.Exists(d) && Directory.EnumerateFileSystemEntries(d).Any();
        } catch { return false; }
    }

    string ProgressText(string id) {
        var u = ulong.Parse(id);
        uint st = steam.State(u);
        if (steam.Progress(u, out var done, out var total) && total > 0)
            return browse.NameOf(id) + ": " + (done * 100 / total) + S.PercentDownloaded + Size((long)done) + S.Of + Size((long)total);
        if ((st & SteamWorkshop.StatePending) != 0) return browse.NameOf(id) + S.WaitingInSteamsQueue;
        return browse.NameOf(id) + ": " + ((st & SteamWorkshop.StateDownloading) != 0 ? S.StartingTheDownload : S.Preparing);
    }

    // F2: every download now.
    void SayDownloads() {
        if (DownloadsPending() || watching.Count > 0) FindDownloads();
        var parts = new List<string>();
        lock (steamLock) {
            foreach (var id in watching.Keys.ToList()) parts.Add(ProgressText(id));
        }
        Say(parts.Count == 0 ? S.NoDownloads : S.Downloads + string.Join(". ", parts));
    }

    // Unsubscribe: the mod itself, and on request the downloaded submods that need it. Steam deletes the
    // files; the launcher removes its own Russian-text folder for the mod and reports when the files
    // are gone (or that Steam will do it later, e.g. while another account here is subscribed).
    public void Unsubscribe(string id) {
        if (!ulong.TryParse(id, out var u)) {
            Tell(S.ThisModIsInTheGames);
            return;
        }
        var name = cat.Mods.TryGetValue(id, out var m) ? m.Title : browse.NameOf(id);
        var deps = cat.Mods.Values.Where(x => x.Id != id &&
                       (x.Bases.ContainsKey(id) || x.Bases.Values.Any(r => r.Contains(id)))).ToList();
        var ids = new List<string> { id };
        string q = S.UnsubscribeFrom + name + S.AndDeleteItsFiles;
        if (m != null && m.Size > 0) q += S.ItFreesAbout + Size(m.Size) + ".";
        if (deps.Count > 0) {
            q += S.WithoutItTheseDownloadedSubmodsWill + string.Join("\r\n", deps.Select(d => "- " + d.Title)) +
                 S.YesUnsubscribeFromThemTooNo;
            var a = MessageBox.Show(this, q, S.Unsubscribing, MessageBoxButtons.YesNoCancel, MessageBoxIcon.Question);
            if (a == DialogResult.Cancel) return;
            if (a == DialogResult.Yes) ids.AddRange(deps.Select(d => d.Id));
        } else if (MessageBox.Show(this, q, S.Unsubscribing, MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return;

        var bad = new List<string>();
        lock (steamLock) {
            if (!steam.Open(cat.GameDir)) { Tell(steam.Error); return; }
            foreach (var x in ids) {
                if (steam.Unsubscribe(ulong.Parse(x), out var why)) {
                    watching.Remove(x);
                    var folder = Path.Combine(cat.WorkshopDir, x);
                    removing[x] = (folder, Environment.TickCount64 + 120000);
                    try {  // our Russian-text folder for this mod
                        var ov = Path.Combine(cat.GameDir, "Mods", Languages.OverlayPrefix + x);
                        if (Directory.Exists(ov)) Directory.Delete(ov, true);
                    } catch { }
                    foreach (var subs in settings.Subs.Values) subs.Remove(x);
                } else bad.Add(browse.NameOf(x) + ": " + why);
            }
        }
        Log("unsubscribe: " + string.Join(",", ids) + (bad.Count > 0 ? " failed: " + string.Join("; ", bad) : ""));
        SaveSettings();
        if (bad.Count > 0) Tell(S.CouldNotUnsubscribe + string.Join("; ", bad));
        if (ids.Count > bad.Count) {
            Say(S.UnsubscribedMods + (ids.Count - bad.Count) + S.SteamIsDeletingTheFiles);
            watchTimer.Start();
        }
        if (browseLoaded) FillItems();
    }

    void RemoveTick() {
        var gone = new List<string>();
        foreach (var (id, (folder, until)) in removing.ToList()) {
            if (!Directory.Exists(folder)) { gone.Add(id); Say(S.Deleted + browse.NameOf(id)); }
            else if (Environment.TickCount64 > until) {
                gone.Add(id);
                Say(browse.NameOf(id) + S.UnsubscribedButSteamHasNotDeleted +
                    S.OrTheFilesStayWhenAnother);
            }
        }
        foreach (var id in gone) removing.Remove(id);
        if (gone.Count > 0) { Rescan(false); if (browseLoaded) FillItems(); }
    }

    // Reports the downloads every 10 percent, and when each is done.
    void WatchTick() {
        if (removing.Count > 0) RemoveTick();
        if (watching.Count == 0) { if (removing.Count == 0) watchTimer.Stop(); return; }
        if (!Monitor.TryEnter(steamLock)) return;
        var finished = new List<string>();
        try {
            foreach (var id in watching.Keys.ToList()) {
                var u = ulong.Parse(id);
                uint st = steam.State(u);
                if ((st & SteamWorkshop.StateInstalled) != 0 && !SteamWorkshop.Busy(st)) { finished.Add(id); continue; }
                if (steam.Progress(u, out var done, out var total) && total > 0) {
                    int step = (int)(done * 100 / total) / 10 * 10;
                    if (step > watching[id]) {
                        bool first = watching[id] < 0;
                        watching[id] = step;
                        if (step > 0 || first) Say(ProgressText(id));
                    }
                }
            }
        } finally { Monitor.Exit(steamLock); }
        foreach (var id in finished) {
            watching.Remove(id);
            Say(S.Downloaded2 + browse.NameOf(id));
            Log("downloaded: " + id);
        }
        if (finished.Count > 0) {
            Rescan(false);
            FillItems();
        }
    }
}

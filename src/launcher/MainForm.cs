// The launcher window: standard Windows controls only, so NVDA reads every one by itself.
// Tab goes through the parts in this order:
//   Mod            a list with check boxes: arrows move, Space turns a mod on (one at a time;
//                  "the game without mods" is the first row)
//   Submods        check boxes for the submods of the mod that is on (Space turns each on or off)
//   Text, Voice    the language of each, chosen apart (arrows); shown only where both language sets
//                  are on the disk (Languages.cs)
//   Mod language   the language of the access mod and of this launcher (Lang.cs)
//   Description    the focused mod's Workshop text, read-only
//   Launch line    what the game will be started with
//   buttons        Start, Rescan (F5), Exit
// Enter anywhere starts the game, Escape closes.
using System.Diagnostics;
using System.Text.Json;

namespace EawLauncher;

public partial class MainForm : Form {
    readonly Catalog cat = new();
    readonly CheckedListBox mainList = new() { IntegralHeight = false, CheckOnClick = true };
    readonly CheckedListBox subList = new() { IntegralHeight = false, CheckOnClick = true };
    readonly ComboBox textLang = new() { DropDownStyle = ComboBoxStyle.DropDownList };
    readonly ComboBox voiceLang = new() { DropDownStyle = ComboBoxStyle.DropDownList };
    readonly ComboBox modLang = new() { DropDownStyle = ComboBoxStyle.DropDownList };
    static readonly string[] LangChoices = { "auto", "ru", "en" };
    readonly TextBox info = new() { Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Vertical, WordWrap = true };
    readonly TextBox cmd = new() { ReadOnly = true };
    readonly Button run = new() { Text = S.StartTheGame, AutoSize = true };
    readonly Button refresh = new() { Text = S.RescanTheListF5, AutoSize = true };
    readonly Button remove = new() { Text = S.UnsubscribeAndDelete, AutoSize = true };
    string lastFocusedMod;  // the mod or submod last focused on this tab, for the remove button
    readonly Button exit = new() { Text = S.Exit, AutoSize = true };
    string langRoot = Languages.SetsRoot();
    bool gameTextRu;      // no language sets: what the game's own text file is

    // rows of the mod list: a main mod (Id), the plain game (Id null) or a missing base (Missing)
    class Row {
        public string Id; public string Text; public bool Missing;
        public override string ToString() => Text;
    }
    class SubRow {
        public string Id; public string Text;
        public override string ToString() => Text;
    }

    class Settings {
        public string Last { get; set; }
        public Dictionary<string, List<string>> Subs { get; set; } = new();
        public bool? TextRu { get; set; }
        public bool? VoiceRu { get; set; }
        public string LangRoot { get; set; }  // where the language sets were found last
        public Dictionary<string, long> Seen { get; set; } = new();  // mod id -> Workshop update time seen
    }
    Settings settings = new();
    static readonly string SettingsPath = Path.Combine(Lang.DataDir, "settings.json");
    bool filling;
    string onId;          // the main mod that is on (null: the game without mods)
    bool busy;
    Control[] languageControls;

    public MainForm() {
        Text = S.StarWarsEmpireAtWarStart;
        Width = 900; Height = 760;
        StartPosition = FormStartPosition.CenterScreen;
        KeyPreview = true;
        var lMain = new Label { Text = S.ModSpaceTurnsItOn, AutoSize = true };
        var lSub = new Label { Text = S.SubmodsSpaceTurnsEachOnOr, AutoSize = true };
        var lText = new Label { Text = S.GameText, AutoSize = true };
        var lVoice = new Label { Text = S.GameVoices, AutoSize = true };
        var lLang = new Label { Text = S.ModLanguageLabel, AutoSize = true };
        var lInfo = new Label { Text = S.Description, AutoSize = true };
        var lCmd = new Label { Text = S.LaunchLine, AutoSize = true };
        mainList.AccessibleName = S.Mod3;
        subList.AccessibleName = S.Submods;
        textLang.AccessibleName = S.GameText2;
        voiceLang.AccessibleName = S.GameVoices2;
        modLang.AccessibleName = S.ModLanguage;
        modLang.Items.AddRange(new object[] { S.LanguageAuto, "русский", "English" });
        info.AccessibleName = S.Description2;
        cmd.AccessibleName = S.LaunchLine2;
        foreach (var c in new[] { textLang, voiceLang }) c.Items.AddRange(new object[] { S.Russian, S.English });

        var grid = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 1, Padding = new Padding(8) };
        var sizes = new (SizeType, float)[] {
            (SizeType.AutoSize, 0), (SizeType.Percent, 30), (SizeType.AutoSize, 0), (SizeType.Percent, 25),
            (SizeType.AutoSize, 0), (SizeType.AutoSize, 0), (SizeType.AutoSize, 0), (SizeType.AutoSize, 0),
            (SizeType.AutoSize, 0), (SizeType.AutoSize, 0),
            (SizeType.AutoSize, 0), (SizeType.Percent, 45), (SizeType.AutoSize, 0), (SizeType.AutoSize, 0),
            (SizeType.AutoSize, 0) };
        foreach (var (t, v) in sizes) grid.RowStyles.Add(new RowStyle(t, v));
        foreach (Control c in new Control[] { mainList, subList, info, cmd, textLang, voiceLang, modLang }) c.Dock = DockStyle.Fill;
        languageControls = new Control[] { lText, textLang, lVoice, voiceLang };
        var buttons = new FlowLayoutPanel { AutoSize = true, Dock = DockStyle.Fill };
        buttons.Controls.AddRange(new Control[] { run, refresh, remove, exit });
        // the order here is the Tab order: each label right before its control (for the Alt letters)
        int row = 0;
        foreach (var c in new Control[] { lMain, mainList, lSub, subList, lText, textLang, lVoice, voiceLang, lLang, modLang,
                                          lInfo, info, lCmd, cmd, buttons })
            grid.Controls.Add(c, 0, row++);  // its own row, so hidden language boxes do not shift the rest
        var tabs = new TabControl { Dock = DockStyle.Fill };
        var pLaunch = new TabPage(S.StartTheGame2);
        pLaunch.Controls.Add(grid);
        var pBrowse = new TabPage(S.WorkshopCatalog);
        pBrowse.Controls.Add(BuildBrowse());
        tabs.TabPages.Add(pLaunch);
        tabs.TabPages.Add(pBrowse);
        Controls.Add(tabs);
        AcceptButton = run;
        CancelButton = exit;
        // Enter starts the game on the first tab only; on the catalog it must never subscribe or start
        tabs.SelectedIndexChanged += (s, e) => {
            AcceptButton = tabs.SelectedIndex == 0 ? run : null;
            if (tabs.SelectedIndex == 1) BrowseShown();
        };
        FormClosed += (s, e) => { watchTimer.Stop(); lock (steamLock) steam.Dispose(); };

        mainList.ItemCheck += MainItemCheck;
        mainList.SelectedIndexChanged += (s, e) => ShowMainInfo();
        mainList.Enter += (s, e) => ShowMainInfo();
        subList.SelectedIndexChanged += (s, e) => ShowSubInfo();
        subList.Enter += (s, e) => ShowSubInfo();
        subList.ItemCheck += (s, e) => BeginInvoke(new Action(UpdateCmd));
        textLang.SelectedIndexChanged += (s, e) => { if (!filling) UpdateCmd(); };
        voiceLang.SelectedIndexChanged += (s, e) => { if (!filling) UpdateCmd(); };
        modLang.SelectedIndexChanged += (s, e) => {
            if (filling || modLang.SelectedIndex < 0) return;
            Notify(Lang.Save(cat.GameDir, LangChoices[modLang.SelectedIndex]) ? S.LanguageSaved : S.LanguageNotSaved);
        };
        run.Click += (s, e) => Launch();
        refresh.Click += (s, e) => Rescan(true);
        remove.Click += (s, e) => {
            if (lastFocusedMod == null) { Tell(S.FirstChooseAModInThe); return; }
            Unsubscribe(lastFocusedMod);
        };
        exit.Click += (s, e) => Close();
        KeyDown += (s, e) => {
            if (e.KeyCode == Keys.F5) { Rescan(true); e.Handled = true; }
            if (e.KeyCode == Keys.F2) { SayDownloads(); e.Handled = true; }
        };
        Shown += (s, e) => {
            LoadSettings(); SetLanguages(); Rescan(true); CheckUpdates(); mainList.Focus();
            if (DownloadsPending()) BeginInvoke(new Action(FindDownloads));  // Steam is downloading for this game
        };
    }

    // Tests: fills the window without showing it (no Steam, no speech) and lists every control.
    public List<string> DumpControls() {
        CreateControl();
        LoadSettings(); SetLanguages(); Rescan(false);
        browse.LoadCurated(); browse.LoadCache(); browse.Classify(); browseLoaded = true; FillCategories();
        var o = new List<string>();
        void Walk(Control c, int depth) {
            o.Add(new string(' ', depth) + c.GetType().Name + " | " + c.AccessibleName + " | " + c.Text);
            if (c is ListBox l) foreach (var x in l.Items) o.Add(new string(' ', depth + 2) + "- " + x);
            if (c is ComboBox b) foreach (var x in b.Items) o.Add(new string(' ', depth + 2) + "- " + x);
            foreach (Control k in c.Controls) Walk(k, depth + 1);
        }
        Walk(this, 0);
        return o;
    }

    void LoadSettings() {
        try { if (File.Exists(SettingsPath)) settings = JsonSerializer.Deserialize<Settings>(File.ReadAllText(SettingsPath)) ?? new(); } catch { }
    }

    void SaveSettings() {
        try {
            Directory.CreateDirectory(Path.GetDirectoryName(SettingsPath));
            File.WriteAllText(SettingsPath, JsonSerializer.Serialize(settings));
        } catch { }
    }

    // The language boxes start on the last choice, else on what the game's files are now.
    void SetLanguages() {
        filling = true;
        if (cat.GameDir == "") cat.Locate();
        // a launcher installed elsewhere finds the sets where an earlier one saw them
        if (langRoot == null && Languages.IsSetsRoot(settings.LangRoot)) langRoot = settings.LangRoot;
        if (langRoot != null && settings.LangRoot != langRoot) { settings.LangRoot = langRoot; SaveSettings(); }
        var gameRoot = cat.GameDir == "" ? "" : Path.GetDirectoryName(cat.GameDir);
        bool textRu = settings.TextRu ?? (langRoot != null && gameRoot != "" && Languages.Installed(langRoot, gameRoot, false) == "russian");
        bool voiceRu = settings.VoiceRu ?? (langRoot != null && gameRoot != "" && Languages.Installed(langRoot, gameRoot, true) == "russian");
        textLang.SelectedIndex = textRu ? 0 : 1;
        voiceLang.SelectedIndex = voiceRu ? 0 : 1;
        foreach (var c in languageControls) c.Visible = langRoot != null;
        gameTextRu = langRoot == null && cat.GameDir != "" && Languages.GameTextRussian(cat.GameDir);
        modLang.SelectedIndex = Math.Max(0, Array.IndexOf(LangChoices, Lang.Choice));
        filling = false;
    }

    // Which downloaded mods the Workshop updated since the launcher last saw them (Steam updates
    // subscribed mods by itself; the first sighting only records the date).
    void CheckUpdates() {
        var changed = new List<string>();
        foreach (var m in cat.Mods.Values.Where(m => !m.IsLocal && m.Updated > 0)) {
            if (settings.Seen.TryGetValue(m.Id, out var seen) && m.Updated > seen)
                changed.Add(m.Title + ", " + DateTimeOffset.FromUnixTimeSeconds(m.Updated).LocalDateTime.ToString("d MMMM"));
            settings.Seen[m.Id] = m.Updated;
        }
        SaveSettings();
        if (changed.Count == 0) return;
        var t = S.UpdatedSinceLastTime + string.Join("; ", changed);
        Notify(t);
        Log("updated: " + string.Join("; ", changed));
    }

    static string SizeText(long b) => b <= 0 ? "" : b >= 1_000_000_000 ? $"{b / 1e9:0.#} {S.Gb}" : $"{Math.Max(1, b / 1_000_000)} {S.Mb}";

    // A submod not updated for 90 days after its base mod's last update may not fit the base's version.
    string Stale(ModInfo sub, string baseId) {
        if (!cat.Mods.TryGetValue(baseId, out var b) || b.Updated == 0 || sub.Updated == 0) return null;
        if (b.Updated - sub.Updated < 90L * 86400) return null;
        return S.TheMainModWasUpdatedOn + DateTimeOffset.FromUnixTimeSeconds(b.Updated).LocalDateTime.ToString("d MMMM yyyy") +
               S.AndTheSubmodLastOn + DateTimeOffset.FromUnixTimeSeconds(sub.Updated).LocalDateTime.ToString("d MMMM yyyy") +
               S.ItMayNotWorkWithThe;
    }

    bool TextRu => langRoot != null ? textLang.SelectedIndex == 0 : gameTextRu;
    bool VoiceRu => voiceLang.SelectedIndex == 0;

    void Rescan(bool online) {
        UseWaitCursor = true;
        cat.Scan(online);
        UseWaitCursor = false;
        filling = true;
        mainList.Items.Clear();
        mainList.Items.Add(new Row { Id = null, Text = S.ThePlainGameNoMods });
        foreach (var m in cat.MainMods()) {
            int n = cat.SubmodsOf(m.Id).Count();
            mainList.Items.Add(new Row { Id = m.Id, Text = m.Title + (n > 0 ? S.SubmodCount + n : "") });
        }
        foreach (var b in cat.Orphans().SelectMany(o => o.Bases.Keys).Distinct().Where(b => !cat.Mods.ContainsKey(b))) {
            int n = cat.SubmodsOf(b).Count();
            mainList.Items.Add(new Row { Id = b, Missing = true, Text = cat.NameOf(b) + S.NotDownloadedButSubmods + n });
        }
        int sel = 0;
        for (int i = 0; i < mainList.Items.Count; i++)
            if (((Row)mainList.Items[i]).Id == settings.Last) sel = i;
        onId = ((Row)mainList.Items[sel]).Id;
        mainList.SetItemChecked(sel, true);
        mainList.SelectedIndex = sel;
        filling = false;
        FillSubs();
    }

    // One main mod at a time: turning one on turns the others off; turning the only one off leaves the
    // game without mods on.
    void MainItemCheck(object s, ItemCheckEventArgs e) {
        if (filling) return;
        var row = (Row)mainList.Items[e.Index];
        if (e.NewValue == CheckState.Checked) {
            onId = row.Id;
        } else {
            if (row.Id == null) { e.NewValue = CheckState.Checked; return; }  // the plain game stays on
            onId = null;
        }
        BeginInvoke(new Action(() => {
            filling = true;
            for (int i = 0; i < mainList.Items.Count; i++)
                mainList.SetItemChecked(i, ((Row)mainList.Items[i]).Id == onId);
            filling = false;
            FillSubs();
        }));
    }

    Row OnRow => mainList.Items.Cast<Row>().FirstOrDefault(r => r.Id == onId);

    void FillSubs() {
        subList.Items.Clear();
        if (onId != null) {
            settings.Subs.TryGetValue(onId, out var saved);
            foreach (var s in cat.SubmodsOf(onId)) {
                var text = s.Title;
                if (s.Bases.TryGetValue(onId, out var req) && req.Count > 0)
                    text += S.BringsWithIt + string.Join(", ", req.Select(cat.NameOf));
                if (Stale(s, onId) != null) text += S.NotUpdatedForALongTime;
                int i = subList.Items.Add(new SubRow { Id = s.Id, Text = text });
                if (saved != null && saved.Contains(s.Id)) subList.SetItemChecked(i, true);
            }
        }
        BrowseOnChanged();
        if (subList.Items.Count == 0)
            subList.Items.Add(new SubRow { Id = null, Text = onId == null ? S.NoSubmodsThePlainGameIs : S.NoSubmodsFoundForThisMod });
        UpdateCmd();
    }

    string ModText(ModInfo m) {
        var t = m.Title;
        if (m.Updated > 0) t += S.Updated2 + DateTimeOffset.FromUnixTimeSeconds(m.Updated).LocalDateTime.ToString("d MMMM yyyy");
        if (m.Size > 0) t += S.OnDisk2 + SizeText(m.Size);
        t += "\r\n" + (m.IsLocal ? S.Folder + m.Folder : S.WorkshopNumber + m.Id);
        if (onId != null && m.Id != onId && Stale(m, onId) is string st) t += S.Attention + st + ".";
        if (m.IsSub)
            t += S.SubmodFor + string.Join(", ", m.Bases.Keys.Select(cat.NameOf)) + S.Found + m.ParentBy + ")";
        if (Languages.HasOwnText(m))
            t += S.ItsOwnTextYes + (Languages.HasRussianText(m) ? S.WithARussianTranslationInsideThe : S.NoRussianTranslationInsideTheMod);
        var d = Catalog.Plain(m.Description, 4000);
        if (d.Length > 0) t += "\r\n\r\n" + d;
        else if (!m.IsLocal) t += S.TheDescriptionIsNotLoadedNo;
        return t;
    }

    void ShowMainInfo() {
        if (mainList.SelectedItem is not Row row) return;
        lastFocusedMod = row.Id != null && !row.Missing ? row.Id : null;
        if (row.Id == null) {
            info.Text = cat.Error != "" ? cat.Error
                : S.ForcesOfCorruptionWithoutModsMods + cat.Mods.Count +
                  (cat.Mods.Count == 0 ? S.NoWorkshopModsAreDownloadedYet : "") +
                  S.GameFolder + cat.GameDir + S.WorkshopFolder + cat.WorkshopDir;
        } else if (row.Missing) {
            info.Text = cat.NameOf(row.Id) + S.IsNotDownloadedSubscribeToIt + row.Id +
                        S.AndPressF5WhenSteamHas;
        } else if (cat.Mods.TryGetValue(row.Id, out var m)) {
            info.Text = ModText(m);
        }
    }

    void ShowSubInfo() {
        if (subList.SelectedItem is SubRow r && r.Id != null && cat.Mods.TryGetValue(r.Id, out var m)) {
            info.Text = ModText(m);
            lastFocusedMod = r.Id;
        }
    }

    List<string> Checked() => subList.CheckedItems.Cast<SubRow>().Where(r => r.Id != null).Select(r => r.Id).ToList();

    // The mods in launch order (most important first) and what is missing.
    List<string> ModOrder(out List<string> missing) {
        missing = new();
        if (onId == null) return new();
        return cat.Order(onId, Checked(), out missing);
    }

    // The mod whose text the game will show: the first one in launch order that has its own.
    ModInfo TextMod(List<string> order) =>
        order.Select(id => cat.Mods.TryGetValue(id, out var m) ? m : null).FirstOrDefault(m => m != null && Languages.HasOwnText(m));

    string Line(List<string> order, string overlay) =>
        string.Join(" ", new[] { cat.SteamArgs, overlay }.Concat(order.Select(cat.ArgOf)).Where(x => !string.IsNullOrEmpty(x)));

    void UpdateCmd() {
        var order = ModOrder(out var missing);
        var tm = TextMod(order);
        string overlay = null, note = "";
        if (TextRu && tm != null) {
            if (Languages.HasRussianText(tm)) overlay = "MODPATH=Mods\\" + Languages.OverlayPrefix + tm.Id.Replace(':', '_');
            else note = S.TheTextWillBeEnglishThe + tm.Title + S.HasNoRussianTranslationInsideLook;
        }
        cmd.Text = Line(order, overlay) + note;
        if (missing.Count > 0) cmd.Text += S.Missing + string.Join(", ", missing.Select(cat.NameOf));
    }

    void Notify(string s) {
        if (Speech.Say(s)) { info.Text = s; return; }
        try {
            info.AccessibilityObject.RaiseAutomationNotification(System.Windows.Forms.Automation.AutomationNotificationKind.Other,
                System.Windows.Forms.Automation.AutomationNotificationProcessing.ImportantMostRecent, s);
        } catch { }
        info.Text = s;
    }

    async void Launch() {
        if (busy) return;
        var row = OnRow;
        if (row == null) return;
        if (row.Missing) { Tell(cat.NameOf(row.Id) + S.IsNotDownloadedItCannotBe); return; }
        var order = ModOrder(out var missing);
        if (missing.Count > 0) {
            Tell(S.ModsNeededByTheChosenSubmods +
                 string.Join(", ", missing.Select(id => cat.NameOf(id) + S.Number2 + id)) +
                 S.SubscribeToThemInTheWorkshop);
            return;
        }
        if (Process.GetProcessesByName("StarWarsG").Length > 0) { Tell(S.TheGameIsAlreadyRunningClose); return; }
        var exe = Path.Combine(cat.GameDir, "StarWarsG.exe");
        if (!File.Exists(exe)) { Tell(S.TheGameFileWasNotFound + exe); return; }
        settings.Last = row.Id;
        if (row.Id != null) settings.Subs[row.Id] = Checked();
        if (langRoot != null) { settings.TextRu = TextRu; settings.VoiceRu = VoiceRu; }
        SaveSettings();

        busy = true;
        UseWaitCursor = true;
        bool textRu = TextRu, voiceRu = VoiceRu;
        var tm = TextMod(order);
        string overlay = null;
        try {
            var gameRoot = Path.GetDirectoryName(cat.GameDir);
            int copied = 0;
            await Task.Run(() => {
                if (langRoot != null) copied = Languages.Apply(langRoot, gameRoot, textRu, voiceRu, s => BeginInvoke(new Action(() => Notify(s))));
                if (textRu && tm != null) overlay = Languages.Overlay(cat.GameDir, tm);
            });
            watchTimer.Stop();
            lock (steamLock) steam.Dispose();  // Steam must not see the launcher as the running game
            var line = Line(order, overlay);
            if (Process.GetProcessesByName("steam").Length > 0) {
                // Steam is running: the game itself, with Steam's own arguments and the mods
                // (steam_appid.txt in the game folder lets it join the running Steam).
                Process.Start(new ProcessStartInfo(exe, line) { WorkingDirectory = cat.GameDir, UseShellExecute = false });
            } else {
                var steam = Path.Combine(Catalog.FindSteam(), "steam.exe");
                Process.Start(new ProcessStartInfo(steam, "-applaunch 32470 " + line) { UseShellExecute = false });
            }
            Log($"start: {line} (text {(textRu ? "ru" : "en")}, voice {(voiceRu ? "ru" : "en")}, files copied {copied})");
            Close();
        } catch (Exception e) {
            busy = false;
            UseWaitCursor = false;
            Log("start failed: " + e);
            Tell(S.TheGameDidNotStart + e.Message);
        }
    }

    void Tell(string s) => MessageBox.Show(this, s, S.Start, MessageBoxButtons.OK, MessageBoxIcon.Information);

    static void Log(string s) {
        try {
            var p = Path.Combine(Path.GetDirectoryName(SettingsPath), "launcher.log");
            File.AppendAllText(p, DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss ") + s + "\r\n");
        } catch { }
    }
}

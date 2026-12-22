// The Workshop through the game's own steam_api64.dll (corruption folder): search, the items each mod
// requires ("required items" are its children), subscribing for the account signed in to Steam, and
// download progress. Checked 2026-11-29: the DLL is Steam Client API 03.75.32.07 with the old flat
// API (functions take the interface pointer; interfaces come from SteamClient()); the game uses
// STEAMUGC_INTERFACE_VERSION009 and SteamUtils008 (strings in StarWarsG.exe), exports present:
// CreateQueryAllUGCRequest, CreateQueryUGCDetailsRequest, SetSearchText, SetReturnChildren,
// SendQueryUGCRequest, GetQueryUGCResult, GetQueryUGCChildren, ReleaseQueryUGCRequest, SubscribeItem,
// GetItemState, GetItemDownloadInfo, ISteamUtils IsAPICallCompleted / GetAPICallResult.
// Results are polled (IsAPICallCompleted), no callbacks. SteamUGCDetails_t is read only at offset 0
// (PublishedFileId) and 24 (title, for a check); everything else comes from the public web API.
// While the API is open Steam shows the game as running, so it is opened only for a job and closed
// before the game starts.
using System.Runtime.InteropServices;
using System.Text;

namespace EawLauncher;

public sealed class SteamWorkshop : IDisposable {
    const string Dll = "steam_api64";
    [DllImport("kernel32", CharSet = CharSet.Unicode)] static extern bool SetDllDirectory(string path);
    [DllImport(Dll)] static extern bool SteamAPI_Init();
    [DllImport(Dll)] static extern void SteamAPI_Shutdown();
    [DllImport(Dll)] static extern void SteamAPI_RunCallbacks();
    [DllImport(Dll)] static extern IntPtr SteamClient();
    [DllImport(Dll)] static extern int SteamAPI_GetHSteamUser();
    [DllImport(Dll)] static extern int SteamAPI_GetHSteamPipe();
    [DllImport(Dll)] static extern IntPtr SteamAPI_ISteamClient_GetISteamUGC(IntPtr client, int user, int pipe, string version);
    [DllImport(Dll)] static extern IntPtr SteamAPI_ISteamClient_GetISteamUtils(IntPtr client, int pipe, string version);
    [DllImport(Dll)] static extern bool SteamAPI_ISteamUtils_IsAPICallCompleted(IntPtr utils, ulong call, out bool failed);
    [DllImport(Dll)] static extern bool SteamAPI_ISteamUtils_GetAPICallResult(IntPtr utils, ulong call, byte[] buf, int size, int callbackId, out bool failed);
    [DllImport(Dll)] static extern ulong SteamAPI_ISteamUGC_CreateQueryAllUGCRequest(IntPtr ugc, int queryType, int matchingType, uint creatorApp, uint consumerApp, uint page);
    [DllImport(Dll)] static extern ulong SteamAPI_ISteamUGC_CreateQueryUGCDetailsRequest(IntPtr ugc, ulong[] ids, uint count);
    [DllImport(Dll)] static extern bool SteamAPI_ISteamUGC_SetSearchText(IntPtr ugc, ulong handle, string text);
    [DllImport(Dll)] static extern bool SteamAPI_ISteamUGC_SetReturnChildren(IntPtr ugc, ulong handle, bool on);
    [DllImport(Dll)] static extern ulong SteamAPI_ISteamUGC_SendQueryUGCRequest(IntPtr ugc, ulong handle);
    [DllImport(Dll)] static extern bool SteamAPI_ISteamUGC_GetQueryUGCResult(IntPtr ugc, ulong handle, uint index, byte[] details);
    [DllImport(Dll)] static extern bool SteamAPI_ISteamUGC_GetQueryUGCChildren(IntPtr ugc, ulong handle, uint index, ulong[] ids, uint max);
    [DllImport(Dll)] static extern bool SteamAPI_ISteamUGC_ReleaseQueryUGCRequest(IntPtr ugc, ulong handle);
    [DllImport(Dll)] static extern ulong SteamAPI_ISteamUGC_SubscribeItem(IntPtr ugc, ulong id);
    [DllImport(Dll)] static extern ulong SteamAPI_ISteamUGC_UnsubscribeItem(IntPtr ugc, ulong id);
    [DllImport(Dll)] static extern uint SteamAPI_ISteamUGC_GetItemState(IntPtr ugc, ulong id);
    [DllImport(Dll)] static extern uint SteamAPI_ISteamUGC_GetNumSubscribedItems(IntPtr ugc);
    [DllImport(Dll)] static extern uint SteamAPI_ISteamUGC_GetSubscribedItems(IntPtr ugc, ulong[] ids, uint max);
    [DllImport(Dll)] static extern bool SteamAPI_ISteamUGC_GetItemDownloadInfo(IntPtr ugc, ulong id, out ulong done, out ulong total);

    const uint App = 32470;
    const int QueryCompletedId = 3401;     // SteamUGCQueryCompleted_t (k_iClientUGCCallbacks + 1)
    const int SubscribeResultId = 1313;    // RemoteStorageSubscribePublishedFileResult_t (1300 + 13)
    const int UnsubscribeResultId = 1315;  // RemoteStorageUnsubscribePublishedFileResult_t (1300 + 15)
    public const uint StateSubscribed = 1, StateInstalled = 4, StateNeedsUpdate = 8, StateDownloading = 16, StatePending = 32;

    IntPtr ugc, utils;
    bool open;
    public string Error = "";

    public bool Open(string gameDir) {
        if (open) return true;
        try {
            SetDllDirectory(gameDir);
            Environment.SetEnvironmentVariable("SteamAppId", App.ToString());
            Environment.SetEnvironmentVariable("SteamGameId", App.ToString());
            // the old steam_api reads steam_appid.txt from the current folder (the game folder has one)
            var cwd = Directory.GetCurrentDirectory();
            Directory.SetCurrentDirectory(gameDir);
            bool ok;
            try { ok = SteamAPI_Init(); } finally { Directory.SetCurrentDirectory(cwd); }
            if (!ok) { Error = S.SteamDoesNotAnswerStartSteam; return false; }
            var client = SteamClient();
            int user = SteamAPI_GetHSteamUser(), pipe = SteamAPI_GetHSteamPipe();
            ugc = SteamAPI_ISteamClient_GetISteamUGC(client, user, pipe, "STEAMUGC_INTERFACE_VERSION009");
            utils = SteamAPI_ISteamClient_GetISteamUtils(client, pipe, "SteamUtils008");
            if (ugc == IntPtr.Zero || utils == IntPtr.Zero) { Error = S.SteamGaveNoAccessToThe; SteamAPI_Shutdown(); return false; }
            open = true;
            return true;
        } catch (Exception e) {
            Error = S.CouldNotOpenTheSteamLibrary + e.Message;
            return false;
        }
    }

    public void Dispose() {
        if (!open) return;
        open = false;
        try { SteamAPI_Shutdown(); } catch { }
    }

    bool Wait(ulong call, int callbackId, byte[] result, int timeoutMs = 20000) {
        if (call == 0) return false;
        var until = Environment.TickCount64 + timeoutMs;
        while (Environment.TickCount64 < until) {
            SteamAPI_RunCallbacks();
            if (SteamAPI_ISteamUtils_IsAPICallCompleted(utils, call, out bool failed)) {
                if (failed) return false;
                return SteamAPI_ISteamUtils_GetAPICallResult(utils, call, result, result.Length, callbackId, out failed) && !failed;
            }
            Thread.Sleep(50);
        }
        return false;
    }

    public class Found { public ulong Id; public string Title; public List<ulong> Children = new(); }

    // Runs a query and reads each result's id, title and required items.
    List<Found> Run(ulong handle) {
        var res = new List<Found>();
        if (handle == 0 || handle == ulong.MaxValue) return res;
        SteamAPI_ISteamUGC_SetReturnChildren(ugc, handle, true);
        var done = new byte[24];  // SteamUGCQueryCompleted_t: handle u64, result, count, total, cached
        if (Wait(SteamAPI_ISteamUGC_SendQueryUGCRequest(ugc, handle), QueryCompletedId, done)) {
            int eresult = BitConverter.ToInt32(done, 8);
            uint count = BitConverter.ToUInt32(done, 12);
            var buf = new byte[16384];  // larger than SteamUGCDetails_t (about 9.8 KB)
            var kids = new ulong[64];
            for (uint i = 0; eresult == 1 && i < count; i++) {
                Array.Clear(buf);
                if (!SteamAPI_ISteamUGC_GetQueryUGCResult(ugc, handle, i, buf)) continue;
                var f = new Found { Id = BitConverter.ToUInt64(buf, 0) };
                int end = Array.IndexOf(buf, (byte)0, 24);
                f.Title = Encoding.UTF8.GetString(buf, 24, Math.Max(0, Math.Min(end, 24 + 129) - 24));
                Array.Clear(kids);
                if (SteamAPI_ISteamUGC_GetQueryUGCChildren(ugc, handle, i, kids, (uint)kids.Length))
                    f.Children = kids.Where(k => k != 0).ToList();
                res.Add(f);
            }
        }
        SteamAPI_ISteamUGC_ReleaseQueryUGCRequest(ugc, handle);
        return res;
    }

    // EUGCQuery: 1 RankedByPublicationDate, 3 RankedByTrend, 11 RankedByTextSearch,
    // 12 RankedByTotalUniqueSubscriptions
    public const int ByDate = 1, ByTrend = 3, BySubscriptions = 12;

    // The most subscribed items of the game, page by page (50 each); with text, a search instead.
    public List<Found> Popular(int pages, string text = null) => Query(text == null ? BySubscriptions : 11, pages, text);

    public List<Found> Query(int type, int pages, string text = null) {
        var all = new List<Found>();
        for (uint p = 1; p <= pages; p++) {
            var h = SteamAPI_ISteamUGC_CreateQueryAllUGCRequest(ugc, type, 0, App, App, p);  // 0 = items
            if (text != null) SteamAPI_ISteamUGC_SetSearchText(ugc, h, text);
            var got = Run(h);
            all.AddRange(got);
            if (got.Count < 50) break;
        }
        return all;
    }

    // Required items of given items (batches of 50).
    public List<Found> Details(IEnumerable<ulong> ids) {
        var res = new List<Found>();
        var list = ids.Distinct().ToList();
        for (int i = 0; i < list.Count; i += 50) {
            var part = list.Skip(i).Take(50).ToArray();
            res.AddRange(Run(SteamAPI_ISteamUGC_CreateQueryUGCDetailsRequest(ugc, part, (uint)part.Length)));
        }
        return res;
    }

    // Subscribes the signed-in account; true when Steam accepted it.
    public bool Subscribe(ulong id, out string why) {
        why = "";
        var r = new byte[16];  // EResult, then the id
        if (!Wait(SteamAPI_ISteamUGC_SubscribeItem(ugc, id), SubscribeResultId, r)) { why = S.SteamDidNotAnswer; return false; }
        int eresult = BitConverter.ToInt32(r, 0);
        if (eresult != 1) { why = S.SteamRefusedCode + eresult; return false; }
        return true;
    }

    // Unsubscribes the signed-in account; Steam then removes the files itself (unless another account
    // on this computer is subscribed too).
    public bool Unsubscribe(ulong id, out string why) {
        why = "";
        var r = new byte[16];
        if (!Wait(SteamAPI_ISteamUGC_UnsubscribeItem(ugc, id), UnsubscribeResultId, r)) { why = S.SteamDidNotAnswer; return false; }
        int eresult = BitConverter.ToInt32(r, 0);
        if (eresult != 1) { why = S.SteamRefusedCode + eresult; return false; }
        return true;
    }

    public uint State(ulong id) => open ? SteamAPI_ISteamUGC_GetItemState(ugc, id) : 0;

    public bool Progress(ulong id, out ulong done, out ulong total) {
        done = total = 0;
        if (!open) return false;
        SteamAPI_RunCallbacks();
        return SteamAPI_ISteamUGC_GetItemDownloadInfo(ugc, id, out done, out total);
    }

    public bool IsOpen => open;

    // The account's subscriptions for this game.
    public List<ulong> Subscribed() {
        if (!open) return new();
        uint n = SteamAPI_ISteamUGC_GetNumSubscribedItems(ugc);
        var ids = new ulong[Math.Max(1, n)];
        uint got = SteamAPI_ISteamUGC_GetSubscribedItems(ugc, ids, (uint)ids.Length);
        return ids.Take((int)got).ToList();
    }

    public static bool Busy(uint st) => (st & (StateDownloading | StatePending | StateNeedsUpdate)) != 0;
}

// EawAccess loader: the thin part of the mod that stays in the game
// (corruption\scripts\EawAccess.asi, loaded by Ultimate ASI Loader x64 as winmm.dll). It owns what
// must not be swapped (see loader_api.h): the lua_open / lua_close hooks, the window subclass and
// speech. The mod itself is the core, scripts\EawAccess\EawAccessCore.dll: the loader copies it to
// scripts\EawAccess\live\ under a fresh name, loads the copy and calls CoreStart. When a new
// EawAccessCore.dll appears (deploy.ps1 while the game runs) or the core asks for it (dev server
// "reload"), the loader cuts the core off on the game thread, calls CoreStop, frees it and loads the
// new one: no game restart.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#include "MinHook.h"
#include "../loader_api.h"
#include "../lang.h"
#include "../log.h"
#include "../memory.h"
#include "../speech.h"

#pragma comment(lib, "version.lib")

namespace {

std::wstring g_modDir, g_logPath;
HWND g_wnd = nullptr;
WNDPROC g_original = nullptr;
bool g_unicode = true;
CoreCallbacks g_cb = {};
LoaderApi g_api = {};
volatile LONG g_reloadRequested = 0;
volatile LONG g_started = 0;

// ---- the build table ---------------------------------------------------------------------------

// Forces of Corruption StarWarsG.exe, Steam, October 2024 patch (PE TimeDateStamp 0x67002393,
// SizeOfImage 0xCC0000). RVAs from StarWarsI.pdb names matched by bytes (tools\match_funcs.py),
// the first five also in FoCAPI's rvas.h.
struct Build {
    const wchar_t* name;
    DWORD timeStamp, sizeOfImage;
    uint32_t lua_open, lua_close, lua_pcall, luaL_loadbuffer, lua_gettop, lua_settop, lua_tostring,
        lua_type, lua_pushvalue, lua_gettable, lua_pushstring, lua_settable, lua_pushcclosure,
        lua_toboolean, lua_tonumber, lua_next, lua_pushnil, lua_pushnumber;
    uint8_t openBytes[16], closeBytes[16];
    uint32_t advisorText;        // CommandBarClass::Add_Advisor_Text (0 = none)
    uint8_t advisorBytes[16];
};
const Build kBuilds[] = {
    {L"FoC StarWarsG 2024-10-04", 0x67002393, 0xCC0000,
     0x7B8930, 0x7B8890, 0x7B9280, 0x7CE5B0, 0x7B8EF0, 0x7B9AB0, 0x7B9CC0,
     0x7B9E00, 0x7B9600, 0x7B8E90, 0x7B9540, 0x7B9A60, 0x7B9340,
     0x7B9B70, 0x7B9BC0, 0x7B9220, 0x7B9510, 0x7B9520,
     {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20, 0x41, 0xb9, 0xd0, 0x00, 0x00, 0x00},
     {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0x59, 0x20, 0x48, 0x8b},
     // Add_Advisor_Text: the call in the Lua Game_Message command (LuaGameMessageClass vtable
     // +892DC0 slot 10 = +6A33E0 calls +2DD630 (&TheCommandBar, text, color, 1, 0)), 2026-11-29.
     0x2DD630,
     {0x48, 0x8b, 0xc4, 0x55, 0x53, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8b, 0xec, 0x48, 0x83}},
    // Empire at War (GameData\StarWarsG.exe, same patch): every RVA ported from the FoC row by
    // tools\port_rvas.py with a 1.00 byte match or 5-12 matching references (research\port_eaw.txt),
    // 2026-11-29; prologues identical to FoC's. Not yet run in the game.
    {L"EaW StarWarsG 2024-10-04", 0x670021BB, 0xBD8000,
     0x71AB40, 0x71AAB0, 0x71B430, 0x730630, 0x71B0A0, 0x71BC60, 0x71BE70,
     0x71BFB0, 0x71B7B0, 0x71B040, 0x71B6F0, 0x71BC10, 0x71B4F0,
     0x71BD20, 0x71BD70, 0x71B3D0, 0x71B6C0, 0x71B6D0,
     {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20, 0x41, 0xb9, 0xd0, 0x00, 0x00, 0x00},
     {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0x59, 0x20, 0x48, 0x8b},
     0x2AE120,
     {0x48, 0x8b, 0xc4, 0x55, 0x53, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8b, 0xec, 0x48, 0x83}},
};
const Build* g_build = nullptr;

const Build* RecogniseBuild(uintptr_t base) {
    auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    for (const Build& b : kBuilds) {
        if (nt->FileHeader.TimeDateStamp != b.timeStamp || nt->OptionalHeader.SizeOfImage != b.sizeOfImage) continue;
        if (memcmp(reinterpret_cast<void*>(base + b.lua_open), b.openBytes, 16) != 0 ||
            memcmp(reinterpret_cast<void*>(base + b.lua_close), b.closeBytes, 16) != 0) {
            LogLine(L"loader: build stamp matches but the Lua code bytes differ, no hooks");
            return nullptr;
        }
        return &b;
    }
    wchar_t s[120];
    swprintf_s(s, L"loader: unknown build (TimeDateStamp %08X, SizeOfImage %08X), no hooks",
               nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage);
    LogLine(s);
    return nullptr;
}

// ---- Lua state tracking ------------------------------------------------------------------------

std::mutex g_luaLock;
std::vector<LuaStateInfo> g_states;
int g_serial = 0;
typedef void* (*LuaOpenFn)();
typedef void (*LuaCloseFn)(void*);
LuaOpenFn g_realOpen = nullptr;
LuaCloseFn g_realClose = nullptr;
volatile LONG g_loggedOpens = 0;

void* HookLuaOpen() {
    void* L = g_realOpen();
    if (L) {
        LuaStateInfo info = {L, 0, GetCurrentThreadId(), GetTickCount()};
        {
            std::lock_guard<std::mutex> l(g_luaLock);
            info.serial = ++g_serial;
            g_states.push_back(info);
        }
        if (InterlockedIncrement(&g_loggedOpens) <= 3) {
            wchar_t s[120];
            swprintf_s(s, L"lua: state %d opened %p on thread %lu", info.serial, L, info.thread);
            LogLine(s);
        }
    }
    return L;
}

void HookLuaClose(void* L) {
    {
        std::lock_guard<std::mutex> l(g_luaLock);
        for (size_t i = 0; i < g_states.size(); ++i)
            if (g_states[i].state == L) {
                g_states.erase(g_states.begin() + i);
                break;
            }
    }
    g_realClose(L);
}

int __cdecl ApiLuaStates(LuaStateInfo* out, int max) {
    std::lock_guard<std::mutex> l(g_luaLock);
    int n = (int)g_states.size();
    for (int i = 0; i < n && i < max; ++i) out[i] = g_states[i];
    return n;
}

bool __cdecl ApiLuaAlive(void* L) {
    std::lock_guard<std::mutex> l(g_luaLock);
    for (const auto& s : g_states)
        if (s.state == L) return true;
    return false;
}

// Add_Advisor_Text(CommandBarClass*, const std::wstring*, const RGBAClass*, bool, const SFXEventClass*)
typedef void(__fastcall* AdvisorFn)(void*, const void*, const void*, bool, const void*);
AdvisorFn g_realAdvisor = nullptr;

// MSVC x64 std::wstring: buffer or pointer at +0, size +0x10, capacity +0x18.
bool ReadWString(const void* s, std::wstring& out) {
    __try {
        const uint8_t* p = (const uint8_t*)s;
        size_t size = *(const size_t*)(p + 0x10), cap = *(const size_t*)(p + 0x18);
        if (size > 4096 || cap < size) return false;
        const wchar_t* data = cap > 7 ? *(const wchar_t* const*)p : (const wchar_t*)p;
        out.assign(data, size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void CallAdvisorCallback(void (*cb)(const wchar_t*), const wchar_t* t) {
    __try {
        cb(t);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void __fastcall HookAdvisor(void* bar, const void* text, const void* color, bool flag, const void* sfx) {
    if (auto cb = g_cb.advisorText) {
        std::wstring t;
        if (text && ReadWString(text, t) && !t.empty()) CallAdvisorCallback(cb, t.c_str());
    }
    g_realAdvisor(bar, text, color, flag, sfx);
}

void InstallAdvisorHook(uintptr_t base) {
    if (!g_build->advisorText) return;
    void* f = reinterpret_cast<void*>(base + g_build->advisorText);
    if (memcmp(f, g_build->advisorBytes, 16) != 0) {
        LogLine(L"loader: Add_Advisor_Text bytes differ, no advisor hook");
        return;
    }
    if (MH_CreateHook(f, reinterpret_cast<void*>(&HookAdvisor), reinterpret_cast<void**>(&g_realAdvisor)) != MH_OK ||
        MH_EnableHook(f) != MH_OK) {
        LogLine(L"loader: advisor hook failed");
        return;
    }
    LogLine(L"loader: Add_Advisor_Text hooked");
}

void InstallLuaHooks(uintptr_t base) {
    if (MH_Initialize() != MH_OK) {
        LogLine(L"loader: MinHook did not start, no hooks");
        return;
    }
    void* open = reinterpret_cast<void*>(base + g_build->lua_open);
    void* close = reinterpret_cast<void*>(base + g_build->lua_close);
    if (MH_CreateHook(open, reinterpret_cast<void*>(&HookLuaOpen), reinterpret_cast<void**>(&g_realOpen)) != MH_OK ||
        MH_CreateHook(close, reinterpret_cast<void*>(&HookLuaClose), reinterpret_cast<void**>(&g_realClose)) != MH_OK ||
        MH_EnableHook(MH_ALL_HOOKS) != MH_OK) {
        LogLine(L"loader: lua_open / lua_close hooks failed");
        return;
    }
    g_api.luaHooks = true;
    LogLine(L"loader: lua_open and lua_close hooked");
    InstallAdvisorHook(base);
}

// ---- the game thread ---------------------------------------------------------------------------

void ClearCallbacks() {
    g_cb.runJobs = nullptr;
    g_cb.key = nullptr;
    g_cb.advisorText = nullptr;
}  // on the game thread: no job is inside the core

void (*volatile g_loaderJob)() = nullptr;
HANDLE g_loaderJobDone = nullptr;

bool RunGuarded(void (*job)()) {
    __try {
        job();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

LRESULT CALLBACK WindowHook(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == kRunJobsMessage) {
        if (auto run = g_cb.runJobs) run();
        return 0;
    }
    if (msg == WM_KEYDOWN || msg == WM_KEYUP || msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP || msg == WM_CHAR) {
        if (auto key = g_cb.key)
            if (key(msg, wp, lp)) return 0;
    }
    if (msg == kLoaderJobMessage) {
        if (auto job = g_loaderJob) {
            g_loaderJob = nullptr;
            if (!RunGuarded(job)) LogLine(L"loader: a game-thread job faulted");
            SetEvent(g_loaderJobDone);
        }
        return 0;
    }
    return g_unicode ? CallWindowProcW(g_original, h, msg, wp, lp) : CallWindowProcA(g_original, h, msg, wp, lp);
}

// Runs job on the game thread and waits for it, without a limit: freeing the core before the game
// thread has passed the cut would leave a job calling freed code. Logs every 10 s of waiting.
void RunOnGameThreadBlocking(void (*job)()) {
    ResetEvent(g_loaderJobDone);
    g_loaderJob = job;
    PostMessageW(g_wnd, kLoaderJobMessage, 0, 0);
    for (int waited = 0; WaitForSingleObject(g_loaderJobDone, 10000) == WAIT_TIMEOUT;) {
        waited += 10;
        LogLine(L"loader: still waiting for the game thread, " + std::to_wstring(waited) + L" s");
        PostMessageW(g_wnd, kLoaderJobMessage, 0, 0);
    }
}

// ---- speech and the core -----------------------------------------------------------------------

void __cdecl ApiSpeak(const wchar_t* text, bool interrupt) {
    if (text) Speak(text, interrupt);
}
void __cdecl ApiRequestReload() { InterlockedExchange(&g_reloadRequested, 1); }

std::wstring CorePath() { return g_modDir + L"\\EawAccessCore.dll"; }
std::wstring LiveDir() { return g_modDir + L"\\live"; }

HMODULE g_core = nullptr;
CoreStopFn g_coreStop = nullptr;
std::wstring g_coreCopy;
FILETIME g_coreTime = {};

bool FileTimeOf(const std::wstring& path, FILETIME& t, DWORD64* size = nullptr) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a)) return false;
    t = a.ftLastWriteTime;
    if (size) *size = ((DWORD64)a.nFileSizeHigh << 32) | a.nFileSizeLow;
    return true;
}

void DeleteOldCopies() {
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW((LiveDir() + L"\\*.dll").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring p = LiveDir() + L"\\" + fd.cFileName;
        if (_wcsicmp(p.c_str(), g_coreCopy.c_str()) != 0) DeleteFileW(p.c_str());  // a loaded one refuses
    } while (FindNextFileW(f, &fd));
    FindClose(f);
}

bool LoadCore() {
    FILETIME t;
    if (!FileTimeOf(CorePath(), t)) {
        LogLine(L"loader: no " + CorePath() + L", the mod stays off");
        return false;
    }
    CreateDirectoryW(LiveDir().c_str(), nullptr);
    wchar_t name[64];
    swprintf_s(name, L"\\core-%d-%lu.dll", g_api.generation + 1, GetTickCount());
    std::wstring copy = LiveDir() + name;
    if (!CopyFileW(CorePath().c_str(), copy.c_str(), FALSE)) {
        LogLine(L"loader: cannot copy the core (error " + std::to_wstring(GetLastError()) + L")");
        return false;
    }
    HMODULE m = LoadLibraryW(copy.c_str());
    if (!m) {
        LogLine(L"loader: cannot load " + copy + L" (error " + std::to_wstring(GetLastError()) + L")");
        DeleteFileW(copy.c_str());
        return false;
    }
    auto start = reinterpret_cast<CoreStartFn>(GetProcAddress(m, "CoreStart"));
    auto stop = reinterpret_cast<CoreStopFn>(GetProcAddress(m, "CoreStop"));
    if (!start || !stop) {
        LogLine(L"loader: the core lacks CoreStart or CoreStop");
        FreeLibrary(m);
        DeleteFileW(copy.c_str());
        return false;
    }
    ++g_api.generation;
    g_core = m;
    g_coreStop = stop;
    g_coreCopy = copy;
    g_coreTime = t;
    LogLine(L"loader: core generation " + std::to_wstring(g_api.generation) + L" loaded from " + copy);
    if (!start(&g_api)) {
        LogLine(L"loader: CoreStart refused (API version?)");
        return false;
    }
    DeleteOldCopies();
    return true;
}

void UnloadCore() {
    if (!g_core) return;
    RunOnGameThreadBlocking(ClearCallbacks);
    if (g_coreStop) g_coreStop();
    FreeLibrary(g_core);
    g_core = nullptr;
    g_coreStop = nullptr;
    DeleteFileW(g_coreCopy.c_str());
    g_coreCopy.clear();
    LogLine(L"loader: core stopped and freed");
}

// True when the core file has a new write time and has held it (and its size) for a second, so
// a copy still being written is not loaded.
bool NewCoreReady() {
    FILETIME t;
    DWORD64 size = 0;
    if (!FileTimeOf(CorePath(), t, &size) || CompareFileTime(&t, &g_coreTime) == 0) return false;
    Sleep(1000);
    FILETIME t2;
    DWORD64 size2 = 0;
    if (!FileTimeOf(CorePath(), t2, &size2) || CompareFileTime(&t, &t2) != 0 || size != size2) return false;
    HANDLE f = CreateFileW(CorePath().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;  // still open for writing
    CloseHandle(f);
    return true;
}

// ---- start -------------------------------------------------------------------------------------

std::wstring ModulePath(HMODULE m) {
    wchar_t p[MAX_PATH] = L"";
    GetModuleFileNameW(m, p, MAX_PATH);
    return p;
}

std::wstring FileVersion(const std::wstring& path) {
    DWORD dummy = 0, size = GetFileVersionInfoSizeW(path.c_str(), &dummy);
    if (!size) return L"none";
    std::string buf(size, '\0');
    if (!GetFileVersionInfoW(path.c_str(), 0, size, &buf[0])) return L"none";
    VS_FIXEDFILEINFO* fi = nullptr;
    UINT len = 0;
    if (!VerQueryValueW(&buf[0], L"\\", (void**)&fi, &len) || !fi) return L"none";
    wchar_t v[64];
    swprintf_s(v, L"%u.%u.%u.%u", HIWORD(fi->dwFileVersionMS), LOWORD(fi->dwFileVersionMS), HIWORD(fi->dwFileVersionLS),
               LOWORD(fi->dwFileVersionLS));
    return v;
}

BOOL CALLBACK FindVisibleWindow(HWND h, LPARAM found) {
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid == GetCurrentProcessId() && IsWindowVisible(h)) {
        *(HWND*)found = h;
        return FALSE;
    }
    return TRUE;
}

// Early part, on the thread that loaded us (Ultimate ASI Loader's InitializeASI, else DllMain's
// worker): recognise the build and hook lua_open before the game makes its first Lua state.
void EarlyStart() {
    if (InterlockedExchange(&g_started, 1)) return;
    std::wstring exe = ModulePath(nullptr);
    LogLine(L"EawAccess loader loaded | bits=" + std::to_wstring(sizeof(void*) * 8) + L" | build=" +
            std::wstring(_CRT_WIDE(__DATE__) L" " _CRT_WIDE(__TIME__)) + L" | pid=" +
            std::to_wstring(GetCurrentProcessId()) + L" | exe=" + exe + L" (" + FileVersion(exe) + L")");
    LogLine(L"cmdline: " + std::wstring(GetCommandLineW()));
    uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    g_api.gameBase = base;
    g_build = RecogniseBuild(base);
    if (g_build) {
        LogLine(std::wstring(L"loader: game build ") + g_build->name);
        g_api.build = g_build->name;
        GameFunctions& f = g_api.fn;
        const Build& b = *g_build;
        f.lua_open = base + b.lua_open; f.lua_close = base + b.lua_close; f.lua_pcall = base + b.lua_pcall;
        f.luaL_loadbuffer = base + b.luaL_loadbuffer; f.lua_gettop = base + b.lua_gettop;
        f.lua_settop = base + b.lua_settop; f.lua_tostring = base + b.lua_tostring; f.lua_type = base + b.lua_type;
        f.lua_pushvalue = base + b.lua_pushvalue; f.lua_gettable = base + b.lua_gettable;
        f.lua_pushstring = base + b.lua_pushstring; f.lua_settable = base + b.lua_settable;
        f.lua_pushcclosure = base + b.lua_pushcclosure; f.lua_toboolean = base + b.lua_toboolean;
        f.lua_tonumber = base + b.lua_tonumber; f.lua_next = base + b.lua_next; f.lua_pushnil = base + b.lua_pushnil;
        f.lua_pushnumber = base + b.lua_pushnumber;
        InstallLuaHooks(base);
    } else {
        g_api.build = L"unknown";
    }
}

DWORD WINAPI LoaderMain(LPVOID) {
    EarlyStart();
    SpeechStart(g_modDir);
    for (int i = 0; i < 3000 && !g_wnd; ++i) {  // up to 5 minutes for the first visible window
        EnumWindows(FindVisibleWindow, (LPARAM)&g_wnd);
        if (!g_wnd) Sleep(100);
    }
    if (!g_wnd) {
        LogLine(L"loader: no visible window after 5 minutes, the mod stays off");
        return 0;
    }
    g_api.windowThread = GetWindowThreadProcessId(g_wnd, nullptr);
    g_unicode = IsWindowUnicode(g_wnd) != FALSE;
    g_original = reinterpret_cast<WNDPROC>(g_unicode ? SetWindowLongPtrW(g_wnd, GWLP_WNDPROC, (LONG_PTR)WindowHook)
                                                     : SetWindowLongPtrA(g_wnd, GWLP_WNDPROC, (LONG_PTR)WindowHook));
    if (!g_original) {
        LogLine(L"loader: subclassing the window failed, the mod stays off");
        return 0;
    }
    wchar_t s[160];
    swprintf_s(s, L"window visible %p, thread %lu, unicode %d", (void*)g_wnd, g_api.windowThread, (int)g_unicode);
    LogLine(s);
    g_loaderJobDone = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    g_api.version = kLoaderApiVersion;
    g_api.window = g_wnd;
    g_api.modDir = g_modDir.c_str();
    g_api.logPath = g_logPath.c_str();
    g_api.speak = ApiSpeak;
    g_api.requestReload = ApiRequestReload;
    g_api.luaStates = ApiLuaStates;
    g_api.luaAlive = ApiLuaAlive;
    g_api.callbacks = &g_cb;
    if (!g_build) Speak(T(P::AccessibilityModThisGameVersionIs2), true);
    LoadCore();

    for (;;) {
        Sleep(500);
        bool asked = InterlockedExchange(&g_reloadRequested, 0) != 0;
        if (!asked && !NewCoreReady()) continue;
        LogLine(asked ? L"loader: reload asked by the core" : L"loader: a new core file, reloading");
        UnloadCore();
        if (!LoadCore()) Speak(T(P::CouldNotLoadTheModSee), true);
    }
}

bool IsGameExe() {
    std::wstring exe = ModulePath(nullptr);
    std::wstring name = exe.substr(exe.find_last_of(L"\\/") + 1);
    return _wcsicmp(name.c_str(), L"StarWarsG.exe") == 0;
}

}  // namespace

// Ultimate ASI Loader calls this after LoadLibrary, outside the loader lock, on the thread that
// loads plugins (the game has not started its own code yet).
extern "C" __declspec(dllexport) void InitializeASI() {
    if (IsGameExe()) EarlyStart();
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        std::wstring self = ModulePath(module);  // ...\corruption\scripts\EawAccess.asi
        std::wstring base = self.substr(0, self.rfind(L'.'));
        g_logPath = base + L".log";
        g_modDir = base;  // ...\corruption\scripts\EawAccess
        if (!IsGameExe()) return TRUE;  // only StarWarsG.exe (not a launcher or another tool)
        LogInit(g_logPath);
        LangInit(g_modDir);
        HANDLE t = CreateThread(nullptr, 0, LoaderMain, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
    }
    return TRUE;
}

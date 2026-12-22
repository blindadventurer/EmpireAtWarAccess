#pragma once
// The bridge between the thin loader (corruption\scripts\EawAccess.asi, stays in the game for the
// whole session) and the core (scripts\EawAccess\EawAccessCore.dll, swapped while the game runs:
// hot reload).
//
// The loader owns everything that must outlive a core: the hooks of game code (lua_open and
// lua_close, which keep the list of live Lua states), the game window's subclass
// (kRunJobsMessage runs the core's game-thread jobs), and the speech thread with Prism. The core
// fills CoreCallbacks in CoreStart; the loader clears them on the game thread before it stops and
// frees the core. A change of this file needs a loader rebuild and a game restart: bump
// kLoaderApiVersion so an old loader refuses a new core.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>

constexpr int kLoaderApiVersion = 3;  // 3: advisorText
constexpr UINT kRunJobsMessage = WM_APP + 0x4541;    // the core's game-thread jobs
constexpr UINT kLoaderJobMessage = WM_APP + 0x4542;  // the loader's own game-thread job

struct CoreCallbacks {
    void(__cdecl* runJobs)();  // the window procedure got kRunJobsMessage
    // Keyboard messages of the game window (WM_KEYDOWN/UP, WM_SYSKEYDOWN/UP, WM_CHAR), on the game
    // thread; true swallows the message (the game never sees it).
    bool(__cdecl* key)(UINT msg, WPARAM wp, LPARAM lp);
    // v3: every advisor / story / notice text the game shows (CommandBarClass::Add_Advisor_Text,
    // release +2DD630): character lines, story messages, "fleet approaching", production done.
    // On the game thread, before the game shows it.
    void(__cdecl* advisorText)(const wchar_t* text);
};

// One live Lua state of the game, as the loader saw it created by lua_open.
struct LuaStateInfo {
    void* state;     // lua_State*
    int serial;      // 1 for the first state of the session, +1 per lua_open
    DWORD thread;    // thread that called lua_open
    DWORD tick;      // GetTickCount at creation
};

// Game functions the loader resolved for this build (absolute addresses, 0 = unknown).
struct GameFunctions {
    uintptr_t lua_open, lua_close, lua_pcall, luaL_loadbuffer, lua_gettop, lua_settop, lua_tostring,
        lua_type, lua_pushvalue, lua_gettable, lua_pushstring, lua_settable, lua_pushcclosure,
        lua_toboolean, lua_tonumber, lua_next, lua_pushnil, lua_pushnumber;
};

struct LoaderApi {
    int version;                 // kLoaderApiVersion of the loader
    HWND window;                 // the game window (visible)
    DWORD windowThread;          // the thread that owns it (runs kRunJobsMessage)
    const wchar_t* modDir;       // corruption\scripts\EawAccess
    const wchar_t* logPath;      // corruption\scripts\EawAccess.log
    const wchar_t* build;        // the game build the loader recognised, or "unknown"
    int generation;              // 1 for the core loaded at game start, +1 per reload
    bool luaHooks;               // lua_open / lua_close hooked
    uintptr_t gameBase;          // StarWarsG.exe image base
    GameFunctions fn;
    void(__cdecl* speak)(const wchar_t* text, bool interrupt);
    void(__cdecl* requestReload)();  // the loader reloads the core soon (from its own thread)
    // Copies up to max live states, oldest first; returns how many there are in all.
    int(__cdecl* luaStates)(LuaStateInfo* out, int max);
    bool(__cdecl* luaAlive)(void* state);
    CoreCallbacks* callbacks;
};

// Exports of the core.
typedef bool(__cdecl* CoreStartFn)(const LoaderApi* api);  // starts the core's threads
typedef void(__cdecl* CoreStopFn)();                       // stops them and waits

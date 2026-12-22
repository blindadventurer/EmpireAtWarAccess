// Runs Lua chunks inside the game's own Lua states (Lua 5.0.2 linked into StarWarsG.exe).
//
// Every access to a state goes through luaL_loadbuffer + lua_pcall on the game thread: an
// unprotected error in Lua 5.0 calls the panic function, which ends the process. The only
// unprotected calls are lua_gettop / lua_settop / lua_pushstring / lua_tostring on our own values.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include "core.h"
#include "gameaddr.h"
#include "luanative.h"
#include "../log.h"

namespace {

typedef struct lua_State lua_State;
typedef int (*fn_loadbuffer)(lua_State*, const char*, size_t, const char*);
typedef int (*fn_pcall)(lua_State*, int, int, int);
typedef int (*fn_gettop)(lua_State*);
typedef void (*fn_settop)(lua_State*, int);
typedef const char* (*fn_tostring)(lua_State*, int);
typedef void (*fn_pushstring)(lua_State*, const char*);

// A function(src, native) that compiles src (first as an expression) into a function of
// "native", runs it protected and returns all its values as one tab-separated string. Lua 5.0:
// varargs come as the table arg with arg.n. native is a C function of the core, passed per call
// and never stored, so nothing in Lua can call into a core that was unloaded.
const char kHarness[] = R"LUA(return function(src, native)
  local f, err = loadstring('return function(native) return ' .. src .. '\nend', '=EawAccess')
  if not f then f, err = loadstring('return function(native) ' .. src .. '\nend', '=EawAccess') end
  if not f then return 'compile error: ' .. tostring(err) end
  local ok, fn = pcall(f)
  if not ok then return 'error: ' .. tostring(fn) end
  local function pack(...) return arg end
  local r = pack(pcall(fn, native))
  if not r[1] then return 'error: ' .. tostring(r[2]) end
  if r.n < 2 then return '(no value)' end
  local out = {}
  for i = 2, r.n do out[i - 1] = tostring(r[i]) end
  return table.concat(out, '\t')
end
)LUA";

typedef int (*lua_CFunction)(lua_State*);
typedef void (*fn_pushcclosure)(lua_State*, lua_CFunction, int);
typedef void* (*fn_touserdata)(lua_State*, int);
constexpr uintptr_t kTouserdata = 0x7B9DA0;  // lua_touserdata, tools\match_funcs.py (score 1.00)

// native(op, value): services of the core to the chunk (game thread, inside our pcall).
//   "ud", u      the userdata's block address, its RTTI names and 0x60 bytes (exploration)
//   "typetext", t  display name of a GameObjectTypeWrapper (see NativeTypeText)
int Native(lua_State* L) {
    auto tostring = (fn_tostring)g_api->fn.lua_tostring;
    auto pushstring = (fn_pushstring)g_api->fn.lua_pushstring;
    auto touserdata = (fn_touserdata)(g_api->gameBase + G->luaTouserdata);
    const char* op = tostring(L, 1);
    std::string out;
    if (op && strcmp(op, "ud") == 0) {
        void* p = touserdata(L, 2);
        out = NativeDescribe((uintptr_t)p);
    } else if (op && strcmp(op, "typetext") == 0) {
        out = NativeTypeText((uintptr_t)touserdata(L, 2));
    } else if (op && strcmp(op, "typeptr") == 0) {
        out = NativeTypePointer((uintptr_t)touserdata(L, 2));
    } else if (op && strcmp(op, "objptr") == 0) {
        out = NativeObjectPointer((uintptr_t)touserdata(L, 2));
    } else {
        out = "unknown op";
    }
    pushstring(L, out.c_str());
    return 1;
}

// On the game thread. Returns false (and err) if the state could not run the harness.
bool RunInState(lua_State* L, const std::string& code, std::string& answer) {
    const GameFunctions& f = g_api->fn;
    auto loadbuffer = (fn_loadbuffer)f.luaL_loadbuffer;
    auto pcall = (fn_pcall)f.lua_pcall;
    auto gettop = (fn_gettop)f.lua_gettop;
    auto settop = (fn_settop)f.lua_settop;
    auto tostring = (fn_tostring)f.lua_tostring;
    auto pushstring = (fn_pushstring)f.lua_pushstring;
    auto pushcclosure = (fn_pushcclosure)f.lua_pushcclosure;
    int top = gettop(L);
    int r = loadbuffer(L, kHarness, sizeof kHarness - 1, "=EawAccessHarness");
    if (r == 0) r = pcall(L, 0, 1, 0);
    if (r == 0) {
        pushstring(L, code.c_str());
        pushcclosure(L, Native, 0);
        r = pcall(L, 2, 1, 0);
    }
    const char* s = tostring(L, -1);
    answer = s ? s : "(not a string)";
    if (r != 0) answer = "harness error " + std::to_string(r) + ": " + answer;
    settop(L, top);
    return r == 0;
}

std::wstring Hex(const void* p) {
    wchar_t b[32];
    swprintf_s(b, L"%p", p);
    return b;
}

}  // namespace

std::wstring LuaRun(int serial, const std::string& code) {
    if (!g_api->luaHooks) return L"no Lua hooks on this build\n";
    LuaStateInfo st[256];
    int n = g_api->luaStates(st, 256);
    if (n == 0) return L"no live Lua state yet\n";
    if (n > 256) n = 256;
    const LuaStateInfo* pick = nullptr;
    for (int i = n - 1; i >= 0 && !pick; --i)
        if (serial == 0 ? st[i].thread == g_api->windowThread : st[i].serial == serial) pick = &st[i];
    if (!pick) return L"no such state (or none on the window thread); see states\n";
    if (pick->thread != g_api->windowThread)
        return L"state " + std::to_wstring(pick->serial) + L" was made on another thread; refused\n";
    std::string answer;
    bool alive = true, ok = false;
    void* L = pick->state;
    bool ran = RunOnGameThread([&] {
        if (!g_api->luaAlive(L)) {
            alive = false;
            return;
        }
        ok = RunInState((lua_State*)L, code, answer);
    });
    if (!ran) return L"the game thread did not take the job in 5 s\n";
    if (!alive) return L"the state closed meanwhile\n";
    return L"[state " + std::to_wstring(pick->serial) + L"] " + Widen(answer.c_str()) + L"\n";
}

std::wstring LuaStatesText() {
    if (!g_api->luaHooks) return L"no Lua hooks on this build\n";
    LuaStateInfo st[256];
    int n = g_api->luaStates(st, 256);
    std::wstring out = std::to_wstring(n) + L" live Lua states; window thread " +
                       std::to_wstring(g_api->windowThread) + L"\n";
    if (n > 256) n = 256;
    DWORD now = GetTickCount();
    // Which game commands each state carries tells what kind of script it is.
    const std::string probe =
        "(Find_All_Objects_Of_Type and 'objects ' or '') .. (FindPlanet and 'planets ' or '') .. "
        "(Story_Event and 'story ' or '') .. (Object and 'object ' or '') .. "
        "(Get_Game_Mode and ('mode=' .. tostring(Get_Game_Mode())) or '')";
    for (int i = 0; i < n; ++i) {
        out += L"  " + std::to_wstring(st[i].serial) + L" " + Hex(st[i].state) + L" thread " +
               std::to_wstring(st[i].thread) + L" age " + std::to_wstring((now - st[i].tick) / 1000) + L" s";
        if (st[i].thread == g_api->windowThread && i >= n - 40) {  // probe the newest 40 only
            std::string a;
            void* L = st[i].state;
            bool alive = true;
            RunOnGameThread([&] {
                if (!g_api->luaAlive(L)) { alive = false; return; }
                RunInState((lua_State*)L, probe, a);
            });
            out += alive ? L": " + Widen(a.c_str()) : L": closed";
        }
        out += L"\n";
    }
    return out;
}

// ---- for the mod's own features (game thread) ---------------------------------------------------

namespace {
void* g_gameState = nullptr;  // the last state found carrying the game's commands
std::string g_gameMode;
DWORD g_gameStateChecked = 0;
}  // namespace

bool LuaRunIn(void* L, const std::string& code, std::string& out) {
    if (!L || !g_api->luaAlive(L)) return false;
    return RunInState((lua_State*)L, code, out);
}

// The newest live state on the game thread whose Get_Game_Mode answers; cached for 2 s, and the
// cache is dropped when its state closes. mode gets "Land", "Space", "Galactic" or "".
void* LuaGameState(std::string& mode) {
    DWORD now = GetTickCount();
    if (g_gameState && g_api->luaAlive(g_gameState) && now - g_gameStateChecked < 2000) {
        mode = g_gameMode;
        return g_gameState;
    }
    g_gameState = nullptr;
    g_gameMode.clear();
    LuaStateInfo st[512];
    int n = g_api->luaStates(st, 512);
    if (n > 512) n = 512;
    const std::string probe = "(Find_All_Objects_Of_Type and Get_Game_Mode and Get_Game_Mode()) or ''";
    for (int i = n - 1; i >= 0 && i >= n - 120; --i) {
        if (st[i].thread != g_api->windowThread) continue;
        std::string a;
        if (RunInState((lua_State*)st[i].state, probe, a) && !a.empty() && a.find("error") == std::string::npos &&
            a != "(no value)") {
            g_gameState = st[i].state;
            g_gameMode = a;
            break;
        }
    }
    g_gameStateChecked = now;
    mode = g_gameMode;
    return g_gameState;
}

// Game thread: the game's clock (Lua GetCurrentTime, seconds), -1 when no game Lua state answers.
double GameTime() {
    std::string mode, out;
    void* L = LuaGameState(mode);
    if (!L || !LuaRunIn(L, "GetCurrentTime()", out)) return -1;
    return atof(out.c_str());
}

// Any thread: waits until the game's clock has moved by at least seconds after "since" (or up
// to timeoutMs). False when the game stays paused (an inactive window pauses it).
bool WaitGameTime(double since, double seconds, DWORD timeoutMs) {
    for (DWORD start = GetTickCount(); GetTickCount() - start < timeoutMs; Sleep(100)) {
        double now = -1;
        RunOnGameThread([&] { now = GameTime(); }, 2000);
        if (now >= 0 && now - since >= seconds) return true;
    }
    return false;
}

// Ctrl+Shift+F9: the training menu, an idea taken from the Age of the Ring access mod (the player's
// wish there: cheats so that a blind player new to RTS games can learn the game without pressure).
// Items: +10000 credits (Lua PlayerWrapper Give_Money), own units invulnerable on/off (Lua
// GameObjectWrapper Make_Invulnerable, battles only: "may only be used in tactical modes"; new units
// get it once a second while it is on). The game binds only F5, F6, F12 among the F keys.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>
#include <vector>
#include <cstdio>
#include "core.h"
#include "../lang.h"
#include "../log.h"

namespace {

bool g_open = false;
int g_index = 0;
DWORD g_lastKey = 0;
volatile bool g_immortal = false;

std::wstring ItemText(int i) {
    if (i == 0) return T(P::Add10000Credits);
    return std::wstring(T(P::InvulnerableOwnTroopsInBattle)) + (g_immortal ? T(P::On4) : T(P::Off2));
}
const int kItems = 2;

std::string Mode() {
    std::string mode;
    LuaGameState(mode);
    return mode;
}

// Runs a Lua chunk in the game's state, returns its text answer ("" on failure). Game thread.
std::string Lua(const std::string& code) {
    std::string mode, r;
    void* L = LuaGameState(mode);
    if (!L || !LuaRunIn(L, code, r)) return "";
    return r;
}

void ApplyImmortal(bool on) {
    Lua(std::string("local on = ") + (on ? "true" : "false") + R"LUA(
local n = 0
for _, o in ipairs(Find_All_Objects_Of_Type(Find_Player('local'))) do
  if o.Get_Type() and not o.Is_Category('Structure') then
    if pcall(o.Make_Invulnerable, on) then n = n + 1 end
  end
end
return n
)LUA");
}

void Activate() {
    if (g_index == 0) {
        std::string r = Lua("local p = Find_Player('local') local a = p.Get_Credits() p.Give_Money(10000) "
                            "return string.format('%d %d', a, p.Get_Credits())");
        LogLine(L"training: money -> " + Widen(r.c_str()));
        int before = 0, after = 0;
        if (r.empty() || r.rfind("error", 0) == 0 || sscanf_s(r.c_str(), "%d %d", &before, &after) != 2) {
            Say(T(P::TheGameGaveNoCredits));
        } else if (after <= before) {
            // the galactic treasury has a ceiling (40000 in the Zann campaign, 2026-11-29)
            Say(T(P::Credits4) + std::to_wstring(after) + T(P::ThisIsTheTreasuryLimitThe));
        } else {
            Say(T(P::CreditsNow) + std::to_wstring(after));
        }
        return;
    }
    std::string mode = Mode();
    if (mode != "Land" && mode != "Space") {
        Say(T(P::InvulnerabilityIsTurnedOnInA));
        return;
    }
    g_immortal = !g_immortal;
    ApplyImmortal(g_immortal);
    LogLine(std::wstring(L"training: immortal ") + (g_immortal ? L"on" : L"off"));
    Say(ItemText(1));
}

}  // namespace

// Once a second from the watcher, game thread: new units of a battle get the invulnerability too;
// leaving the battle ends it.
void TrainingTick() {
    if (!g_immortal) return;
    std::string mode = Mode();
    if (mode != "Land" && mode != "Space") {
        g_immortal = false;
        LogLine(L"training: immortal off (left the battle)");
        return;
    }
    ApplyImmortal(true);
}

bool TrainingHandleKey(UINT msg, WPARAM vk, LPARAM lp) {
    if (msg != WM_KEYDOWN && msg != WM_KEYUP) return false;
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0;
    if (g_open && GetTickCount() - g_lastKey > 15000) g_open = false;
    if (vk == VK_F9 && ctrl && shift) {
        if (msg == WM_KEYDOWN && !(lp & (1 << 30))) {
            g_open = !g_open;
            g_lastKey = GetTickCount();
            g_index = 0;
            Say(g_open ? T(P::Training) + ItemText(0) + T(P::ArrowsItemsEnterDoItEscape)
                       : std::wstring(T(P::TrainingClosed)));
        }
        return true;
    }
    if (!g_open) return false;
    if (vk != VK_UP && vk != VK_DOWN && vk != VK_RETURN && vk != VK_ESCAPE && vk != VK_HOME) return false;
    if (msg == WM_KEYUP || (lp & (1 << 30))) return true;
    g_lastKey = GetTickCount();
    switch (vk) {
    case VK_UP: g_index = (g_index + kItems - 1) % kItems; Say(ItemText(g_index)); break;
    case VK_DOWN: g_index = (g_index + 1) % kItems; Say(ItemText(g_index)); break;
    case VK_HOME: Say(ItemText(g_index)); break;
    case VK_RETURN: Activate(); break;
    case VK_ESCAPE: g_open = false; Say(T(P::TrainingClosed)); break;
    }
    return true;
}

// dev server: the same keys without real modifiers ("tkey open|up|down|enter|esc")
std::wstring TrainingKey(const std::wstring& k) {
    if (k == L"open") {
        g_open = !g_open;
        g_index = 0;
        g_lastKey = GetTickCount();
        Say(g_open ? T(P::Training) + ItemText(0) : std::wstring(T(P::TrainingClosed)));
        return L"ok";
    }
    unsigned vk = k == L"up" ? VK_UP : k == L"down" ? VK_DOWN : k == L"enter" ? VK_RETURN : k == L"esc" ? VK_ESCAPE : 0;
    if (!vk) return L"usage: tkey open|up|down|enter|esc";
    TrainingHandleKey(WM_KEYDOWN, vk, 1);
    return L"ok";
}

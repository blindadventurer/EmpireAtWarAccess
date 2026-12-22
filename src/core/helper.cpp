// The mission helper (Shift+Ъ in a battle): the mission's goals with what each asks for, and a
// choice of how to go about it, carried out with the game's own Lua orders (Move_To,
// Attack_Target, Point_Camera_At), as Age of the Ring's "route to the goal" did for BFME2.
//   Up/Down: goal. Left/Right: how (with the selected units, with the whole army, with the
//   objective's heroes, camera only). Enter: do it. Home: repeat. Shift+Ъ or Escape: close.
// The first line before the goals is the list of open objectives. 20 s idle closes it.
// Goals come from the scanner (story highlights and objects an open objective names).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "core.h"
#include "../lang.h"
#include "gameaddr.h"
#include "orders.h"
#include "scanner.h"
#include "../log.h"
#include "../memory.h"

namespace {

enum How { kSelected, kArmy, kHeroes, kCamera, kHowCount };

bool g_open = false;
DWORD g_lastKey = 0;
std::vector<GoalInfo> g_goals;
int g_index = 0;  // -1 = the objectives line
int g_how = 0;

std::wstring Task(const GoalInfo& g) {
    if (g.rel == "enemy") return T(P::Destroy);
    if (g.rel == "own") return T(P::Protect);
    return T(P::Reach);
}

std::wstring HowWord(int how, const GoalInfo& g) {
    bool attack = g.rel == "enemy";
    switch (how) {
    case kSelected: return attack ? T(P::AttackWithTheSelectedUnits) : T(P::GoWithTheSelectedUnits);
    case kArmy: return attack ? T(P::AttackWithAllTroops) : T(P::GoWithAllTroops);
    case kHeroes: return attack ? T(P::AttackWithTheHeroes) : T(P::GoWithTheHeroes);
    default: return T(P::CameraOnly);
    }
}

std::wstring Line(int i) {
    if (i < 0) {
        std::wstring s;
        int n = 0;
        for (const std::wstring& t : OpenObjectiveTexts()) s += (n ? L" " : L"") + std::to_wstring(++n) + L". " + t;
        std::wstring hint = LastHint();
        return (n ? T(P::Objectives) + s : std::wstring(T(P::NoOpenObjectives))) +
               (hint.empty() ? std::wstring() : T(P::LastHint) + hint);
    }
    const GoalInfo& g = g_goals[i];
    if (g.rel == "own") return g.display + L", " + g.where + T(P::Protect2);
    return g.display + L", " + g.where + L", " + Task(g) + L". " + HowWord(g_how, g);
}

void Close(bool speak) {
    g_open = false;
    if (speak) Say(T(P::HelperClosed));
}

void Open() {
    std::string mode;
    LuaGameState(mode);
    if (mode != "Land" && mode != "Space") {
        Say(T(P::TheMissionHelperWorksInA));
        return;
    }
    g_goals = ScannerGoals();
    g_open = true;
    g_lastKey = GetTickCount();
    g_how = kSelected;
    g_index = g_goals.empty() ? -1 : 0;
    std::wstring s = T(P::MissionHelper);
    if (g_goals.empty())
        s += T(P::NoGoalsAreVisibleOnThe) + Line(-1);
    else
        s += std::to_wstring(g_goals.size()) + T(P::Goals) + Line(0) +
             T(P::LeftAndRightHowToDo);
    Say(s);
}

// Which own units act: the selection, every own mobile unit, or the own goals (heroes named by the
// objectives). Returned as Lua ids.
std::string ActorIds(int how) {
    std::string ids;
    if (how == kSelected) {
        int n = SelectionCount();
        uintptr_t arr = 0;
        SafeRead(g_api->gameBase + G->gamePlayUI + 0x48, &arr, 8);
        for (int i = 0; arr && i < n && i < 80; ++i) {
            uintptr_t so = 0;
            int id = 0;
            SafeRead(arr + (uintptr_t)i * 8, &so, 8);
            if (so && SafeRead(so + 0x50, &id, 4)) ids += std::to_string(id) + ",";
        }
    } else if (how == kHeroes) {
        for (const GoalInfo& g : g_goals)
            if (g.rel == "own") ids += std::to_string(g.id) + ",";
    }
    return ids;  // kArmy: chosen in Lua
}

void Do() {
    if (g_index < 0 || g_index >= (int)g_goals.size()) {
        Say(Line(-1));
        return;
    }
    const GoalInfo& g = g_goals[g_index];
    std::string mode, r;
    void* L = LuaGameState(mode);
    if (!L) return;
    int how = g.rel == "own" ? kCamera : g_how;
    std::string ids = ActorIds(how);
    // Heroes an objective says must survive stay back when the whole army goes (Tyber Zann died
    // walking ahead with the army, Zann mission 1, 2026-11-29).
    std::string keep;
    for (const GoalInfo& x : g_goals)
        if (x.rel == "own") keep += std::to_string(x.id) + ",";
    if ((how == kSelected || how == kHeroes) && ids.empty()) {
        Say(how == kSelected ? T(P::NothingIsSelectedChooseAnotherWay)
                             : T(P::TheObjectivesHeroesWereNotFound));
        return;
    }
    std::string code = "local me = Find_Player('local') local tid = " + std::to_string(g.id) +
                       " local how = " + std::to_string(how) + " local keep = {" + keep + "} local want = {" + ids + R"LUA(}
local kept = {}
for _, id in ipairs(keep) do kept[id] = true end
local t = nil
local seen = {}
local function scan(l) if l then for i = 1, table.getn(l) do if l[i].Get_Object_ID() == tid then t = l[i] end end end end
for _, n in ipairs({'Neutral', 'Hostile', 'Empire', 'Rebel', 'Underworld', 'Pirates', 'Hutts'}) do
  local ok, p = pcall(Find_Player, n) if ok and p then scan(Find_All_Objects_Of_Type(p)) end
end
scan(Find_All_Objects_Of_Type(me))
if not t then return 'gone' end
if how == 3 then Point_Camera_At(t) return 'camera' end
local set = {}
for _, id in ipairs(want) do set[id] = true end
local enemy = t.Get_Owner().Is_Enemy(me)
local n = 0
for _, u in ipairs(Find_All_Objects_Of_Type(me)) do
  local ty = u.Get_Type()
  local ok = false
  if how == 1 then
    ok = ty and not u.Is_Category('Structure') and not u.Get_Parent_Object() and u.Get_Object_ID() ~= tid and
         not kept[u.Get_Object_ID()] and
         (u.Is_Category('Infantry') or u.Is_Category('Vehicle') or u.Is_Category('LandHero') or
          u.Is_Category('SpaceHero') or u.Is_Category('Capital') or u.Is_Category('Frigate') or
          u.Is_Category('Corvette') or u.Is_Category('Fighter') or u.Is_Category('Bomber') or u.Is_Category('Air'))
  else
    ok = set[u.Get_Object_ID()]
  end
  if ok then
    local done = false
    if enemy then done = pcall(u.Attack_Target, t) else done = pcall(u.Move_To, t) end
    if done then n = n + 1 end
  end
end
if n == 0 then return 'none' end
if enemy then return 'attack' .. n end
return 'move' .. n
)LUA";
    // the average distance of the acting units to the goal, before and a few seconds after
    std::string distCode = "local me = Find_Player('local') local tid = " + std::to_string(g.id) +
                           " local how = " + std::to_string(how) + " local keep = {" + keep + "} local want = {" + ids + R"LUA(}
local kept = {}
for _, id in ipairs(keep) do kept[id] = true end
local t = nil
local function scan(l) if l then for i = 1, table.getn(l) do if l[i].Get_Object_ID() == tid then t = l[i] end end end end
for _, n in ipairs({'Neutral', 'Hostile', 'Empire', 'Rebel', 'Underworld', 'Pirates', 'Hutts'}) do
  local ok, p = pcall(Find_Player, n) if ok and p then scan(Find_All_Objects_Of_Type(p)) end
end
scan(Find_All_Objects_Of_Type(me))
if not t then return 'gone' end
local tx, ty = t.Get_Position().Get_XYZ()
local set = {}
for _, id in ipairs(want) do set[id] = true end
local sum, n = 0, 0
for _, u in ipairs(Find_All_Objects_Of_Type(me)) do
  local ok = set[u.Get_Object_ID()]
  if how == 1 then ok = not u.Is_Category('Structure') and not u.Get_Parent_Object() and u.Get_Object_ID() ~= tid and not kept[u.Get_Object_ID()] end
  if ok then
    local x, y = u.Get_Position().Get_XYZ()
    sum = sum + (x - tx) * (x - tx) + (y - ty) * (y - ty)
    n = n + 1
  end
end
if n == 0 then return 'none' end
return tostring(sum / n)
)LUA";
    if (!LuaRunIn(L, code, r)) r = "error";
    LogLine(L"helper: " + g.display + L" how " + std::to_wstring(how) + L" -> " + Widen(r.c_str()));
    if (r == "gone") Say(g.display + T(P::TheGoalIsGone));
    else if (r == "camera") Say(T(P::CameraAtTheGoal) + g.display);
    else if (r == "none")
        Say(how == kArmy && !keep.empty() ? T(P::ThereAreNoOtherTroopsOnly)
                                          : T(P::NobodyCanCarryOutTheOrder));
    else if (r.rfind("attack", 0) == 0)
        Say(Widen(r.substr(6).c_str()) + T(P::AttackingTheGoal) + g.display +
            (how == kArmy && !keep.empty() ? T(P::TheObjectivesHeroesStayWhereThey) : L""));
    else if (r.rfind("move", 0) == 0) {
        Say(Widen(r.substr(4).c_str()) + T(P::MovingToTheGoal) + g.display +
            (how == kArmy && !keep.empty() ? T(P::TheObjectivesHeroesStayWhereThey) : L""));
        // Did they get closer? A closed door leaves them standing (Zann mission 1, 2026-11-29).
        struct Check {
            std::string code;
            std::wstring name;
            double before, t0;
        };
        std::string b;
        LuaRunIn(L, distCode, b);
        Check* c = new Check{distCode, g.display, atof(b.c_str()), GameTime()};
        HANDLE th = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
            Check* c = (Check*)p;
            if (WaitGameTime(c->t0, 4.0, 15000)) {
                RunOnGameThread([c] {
                    std::string mode, a;
                    void* L = LuaGameState(mode);
                    if (!L || !LuaRunIn(L, c->code, a)) return;
                    double after = atof(a.c_str());
                    // squared distances: moving at least ~40 units closer counts as moving
                    double moved = std::sqrt((std::max)(0.0, c->before)) - std::sqrt((std::max)(0.0, after));
                    LogLine(L"helper: moved " + std::to_wstring((int)moved) + L" toward " + c->name);
                    if (c->before > 0 && moved < 40 && after > 200 * 200)
                    {
                        std::wstring hint = LastHint();
                        Say(T(P::CannotGetThroughTo) + c->name +
                            T(P::TheWayIsClosedLookIn) +
                            (hint.empty() ? std::wstring() : T(P::TheGamesLastHint) + hint));
                    }
                }, 5000);
            }
            delete c;
            return 0;
        }, c, 0, nullptr);
        if (th) CloseHandle(th);
        else delete c;
    }
    else Say(T(P::TheOrderFailed));
}

}  // namespace

bool HelperHandleKey(UINT msg, WPARAM vk, LPARAM lp) {
    if (msg != WM_KEYDOWN && msg != WM_KEYUP) return false;
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0, alt = GetKeyState(VK_MENU) < 0;
    if (ctrl || alt) return false;
    if (g_open && GetTickCount() - g_lastKey > 20000) Close(false);
    if (!g_open) {
        if (vk != VK_OEM_6 || !shift) return false;
        if (msg == WM_KEYDOWN && !(lp & (1 << 30))) Open();
        return true;
    }
    if (vk != VK_UP && vk != VK_DOWN && vk != VK_LEFT && vk != VK_RIGHT && vk != VK_RETURN && vk != VK_HOME &&
        vk != VK_ESCAPE && vk != VK_OEM_6)
        return false;
    if (msg == WM_KEYUP) return true;
    g_lastKey = GetTickCount();
    int n = (int)g_goals.size();
    switch (vk) {
    case VK_UP:
        g_index = g_index <= -1 ? n - 1 : g_index - 1;
        Say(Line(g_index));
        break;
    case VK_DOWN:
        g_index = g_index >= n - 1 ? -1 : g_index + 1;
        Say(Line(g_index));
        break;
    case VK_LEFT:
    case VK_RIGHT:
        if (g_index >= 0 && g_goals[g_index].rel != "own") {
            g_how = (g_how + (vk == VK_RIGHT ? 1 : kHowCount - 1)) % kHowCount;
            Say(HowWord(g_how, g_goals[g_index]));
        }
        break;
    case VK_HOME: Say(Line(g_index)); break;
    case VK_RETURN: if (!(lp & (1 << 30))) Do(); break;
    case VK_ESCAPE: case VK_OEM_6: Close(true); break;
    }
    return true;
}

bool HelperKey(unsigned vk, bool shift) {
    // dev server: Shift cannot be faked as a key state; the menu opens directly
    bool r = false;
    RunOnGameThread([&] {
        if (!g_open && vk == VK_OEM_6) {
            Open();
            r = true;
        } else {
            r = HelperHandleKey(WM_KEYDOWN, vk, 1);
        }
    }, 10000);
    (void)shift;
    return r;
}

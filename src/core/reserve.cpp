// Reinforcements in land and space battles (F3).
//
// The reserve is grouped by unit type. In the menu:
//   Up / Down (or PageUp / PageDown)  group
//   Right / Left                      how many of this group to land (0 .. all of it)
//   Space                             this group: all of it, or none again
//   Enter                             land everything chosen; with nothing chosen, one of this group
//   Shift+Enter                       land the whole reserve
//   Home                              this group again; F3 or Esc closes
//
// Skirmish: units bought at factories and heroes from the command center wait in the local
// player's skirmish reinforcement list, PlayerClass +0x2C0 in the release build (PDB +0x300):
// DynamicVectorClass<GameObjectTypeClass const*>: vtable, array +0x2C8, count +0x2D0. Proven
// 2026-11-29 by Add_Skirmish_Reinforcement (release +27FAD0, which appends there) and live.
// Landing = the game's ReinforceEvent, as GamePlayUIClass::Land_Reinforcements (release +36300)
// sends it for each click: 0x58 bytes from operator new +769C58, constructor +403AB0, Init +404100
// (event, id, Vector3*); the id is the type's name CRC (type +0xEC), which the executor looks the
// type up by; then OutgoingEventQueue (+B2ED18).Add (+3B01F0). One event lands one company with
// its transport (GameObjectManagerClass::Reinforce). The executor checks only the unit cap
// (Is_Room_For_Reinforcements; the faction's "unit cap reached" sound when full). There is no
// cooldown, so several companies are several events; the mod spreads their landing places on a
// ring next to an own reinforcement point, as the game's placement would allow.
// Space battles (2026-11-29, debug kit TacticalBuildQueueClass::Service and ReinforceEventClass::
// Execute): every unit built in a battle, in space too, goes to the same list (only types that
// behave like 0x65, upgrades and station levels, appear at once); the same ReinforceEvent brings
// them in, the executor calls GameObjectManagerClass::Space_Reinforce, which looks for free space
// near the position itself (Find_Free_Space_Near_Position_For_Object). The mod calls them next to
// the own space station (or the scanner's own object), on wider rings.
// Campaign battles (persistent units from orbit) use another list: not done yet.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "core.h"
#include "../lang.h"
#include "gameaddr.h"
#include "galaxy.h"
#include "orders.h"
#include "memtools.h"
#include "scanner.h"
#include "text.h"
#include "../log.h"
#include "../memory.h"

namespace {

uintptr_t A(uintptr_t rva) { return g_api->gameBase + rva; }

template <class T> T Rd(uintptr_t a) {
    T v{};
    SafeRead(a, &v, sizeof v);
    return v;
}

std::wstring TypeDisplay(uintptr_t type) {
    std::string key, name;
    ReadStdString(type + 0x120, key);
    std::wstring text;
    if (!key.empty() && GameText(key, text) && !text.empty()) return text;
    ReadStdString(type + 0xF8, name);
    return Widen(name.c_str());
}

uintptr_t LocalPlayer() {
    typedef uintptr_t (*Fn)(uintptr_t);
    return ((Fn)A(G->localPlayer))(A(G->playerList));
}

// One waiting company: its type and the id the ReinforceEvent takes (the type's name CRC in a
// skirmish, the galactic object id in a campaign battle).
struct Entry {
    uintptr_t type = 0;
    int id = 0;
};

// A battle of a galactic game (not skirmish): Is_Multiplayer_Tactical_Game (+28AFB0, &GameModeManager
// +B153E0) is false. The ReinforceEvent then looks its id up as a galactic object (release
// ReinforceEvent::Execute +403CB0: Get_Parent_Mode_Object_By_ID +28AA50).
bool CampaignBattle() {
    typedef char (*Fn)(uintptr_t);
    return ((Fn)A(G->isMultiplayerTactical))(A(G->gameModeManager)) == 0;
}

// Campaign battles (release, Ghidra + live 2026-11-29, Felucia): the battle's ObjectPersistenceClass
// = Get_Parent_Mode_Persistent_Objects +28AAA0 (&GameModeManager, active mode); +0x40
// ReinforcementsByPlayer, an MSVC hash_map whose element list is at +0x48 (head node) / +0x50
// (size); node: next +0, key (player id) +0x10, DynamicVector<int ObjectID>: array +0x20, count
// +0x28. A landed entry becomes 0x3FFFFF (Space_Reinforce +2BF2D0 does that). Read live: player 1
// had [236, 231, 193, 168, 494, 496] = the companies waiting in orbit over Felucia.
std::vector<Entry> ReadEntries() {
    std::vector<Entry> out;
    uintptr_t player = LocalPlayer();
    if (!player) return out;
    if (!CampaignBattle()) {
        uintptr_t arr = Rd<uintptr_t>(player + 0x2C8);
        int n = Rd<int>(player + 0x2D0);
        for (int i = 0; i < n && i < 200; ++i) {
            uintptr_t t = Rd<uintptr_t>(arr + (uintptr_t)i * 8);
            if (t) out.push_back({t, Rd<int>(t + 0xEC)});
        }
        return out;
    }
    uintptr_t mode = Rd<uintptr_t>(A(G->activeMode));
    typedef uintptr_t (*PersFn)(uintptr_t, uintptr_t);
    typedef uintptr_t (*ObjFn)(uintptr_t, uintptr_t, int);
    typedef uintptr_t (*TypeFn)(uintptr_t);
    typedef int (*IdFn)(uintptr_t);
    uintptr_t pers = mode ? ((PersFn)A(G->gmmPersistence))(A(G->gameModeManager), mode) : 0;
    if (!pers) return out;
    int me = ((IdFn)A(G->localPlayerId))(A(G->playerList));
    uintptr_t head = Rd<uintptr_t>(pers + 0x48);
    int size = Rd<int>(pers + 0x50);
    uintptr_t node = head ? Rd<uintptr_t>(head) : 0;
    for (int k = 0; node && node != head && k < size && k < 64; ++k, node = Rd<uintptr_t>(node)) {
        if (Rd<int>(node + 0x10) != me) continue;
        uintptr_t arr = Rd<uintptr_t>(node + 0x20);
        int n = Rd<int>(node + 0x28);
        for (int i = 0; arr && i < n && i < 500; ++i) {
            int id = Rd<int>(arr + (uintptr_t)i * 4);
            if (id == 0x3FFFFF) continue;
            uintptr_t obj = ((ObjFn)A(G->gmmObjectById))(A(G->gameModeManager), mode, id);
            uintptr_t t = obj ? ((TypeFn)A(G->objectType))(obj) : 0;
            if (t) out.push_back({t, id});
        }
    }
    return out;
}

// The reserve as a flat list of types, one entry per waiting company.
std::vector<uintptr_t> ReadReserveTypes() {
    std::vector<uintptr_t> out;
    for (const Entry& e : ReadEntries()) out.push_back(e.type);
    return out;
}

struct Group {
    uintptr_t type = 0;
    std::wstring name;
    int available = 0;
    int chosen = 0;
};

bool g_open = false;
DWORD g_lastKey = 0;  // the menu closes itself after 10 s without a key
std::vector<Group> g_groups;
int g_index = 0;
volatile LONG g_landing = 0;  // a batch is being sent

std::vector<Group> ReadGroups() {
    std::vector<Group> out;
    for (uintptr_t t : ReadReserveTypes()) {
        bool found = false;
        for (Group& g : out)
            if (g.type == t) {
                ++g.available;
                found = true;
            }
        if (!found) {
            Group g;
            g.type = t;
            g.name = TypeDisplay(t);
            g.available = 1;
            out.push_back(g);
        }
    }
    return out;
}

int CountOf(const std::vector<uintptr_t>& list, uintptr_t t) {
    int n = 0;
    for (uintptr_t x : list) n += x == t;
    return n;
}

std::wstring GroupLine(const Group& g) {
    std::wstring s = g.name + T(P::InReserve2) + std::to_wstring(g.available);
    if (g.chosen > 0) s += T(P::ToLand) + std::to_wstring(g.chosen);
    return s;
}

int TotalChosen() {
    int n = 0;
    for (const Group& g : g_groups) n += g.chosen;
    return n;
}

const char kPointLua[] = R"LUA(
local pts, ref = {}, nil
local l = Find_All_Objects_Of_Type(me)
for i = 1, table.getn(l) do
  local o = l[i]
  if string.find(o.Get_Type().Get_Name(), 'REINFORCEMENT_POINT') then table.insert(pts, o) end
  if o.Get_Object_ID() == cur then ref = o end
end
if not ref then
  for i = 1, table.getn(l) do if not l[i].Is_Category('Structure') then ref = l[i] break end end
end
if table.getn(pts) == 0 then return 'none' end
local best, bd = pts[1], nil
if ref then
  local rx, ry = ref.Get_Position().Get_XYZ()
  for _, p in ipairs(pts) do
    local x, y = p.Get_Position().Get_XYZ()
    local d = (x - rx) * (x - rx) + (y - ry) * (y - ry)
    if p.Get_Object_ID() == cur then d = -1 end
    if not bd or d < bd then best, bd = p, d end
  end
end
local x, y, z = best.Get_Position().Get_XYZ()
return x .. ' ' .. y .. ' ' .. z
)LUA";

// Space: the scanner's own object, else the own space station, else any own object.
const char kSpacePointLua[] = R"LUA(
local l = Find_All_Objects_Of_Type(me)
local best = nil
for i = 1, table.getn(l) do if l[i].Get_Object_ID() == cur then best = l[i] end end
if not best then
  for i = 1, table.getn(l) do
    if string.find(l[i].Get_Type().Get_Name(), 'STATION') then best = l[i] break end
  end
end
if not best then best = l[1] end
if not best then return 'none' end
local x, y, z = best.Get_Position().Get_XYZ()
local s = x .. ' ' .. y .. ' ' .. z
for i = 1, table.getn(l) do
  if l[i] ~= best then
    local a, b, c = l[i].Get_Position().Get_XYZ()
    s = s .. ';' .. a .. ' ' .. b .. ' ' .. c
  end
end
return s
)LUA";

struct V3 {
    float x, y, z;
};

bool g_space = false;  // the menu was opened in a space battle

// The own reinforcement point to land at: the scanner's current object if it is one, else the
// own point nearest to it (or to the first own unit). In space: see kSpacePointLua.
bool LandingPoint(float pos[3], std::vector<V3>* anchors = nullptr) {
    std::string mode, text;
    void* L = LuaGameState(mode);
    if (!L || (mode != "Land" && mode != "Space")) return false;
    std::string code = "local me = Find_Player('local') local cur = " + std::to_string(ScannerCurrentOwnId()) +
                       (mode == "Space" ? kSpacePointLua : kPointLua);
    if (!LuaRunIn(L, code, text) || text == "none" || text.rfind("error", 0) == 0) {
        LogLine(L"reserve: no landing point (" + Widen(text.c_str()) + L")");
        return false;
    }
    if (anchors) {  // space: every own object, the preferred one first
        anchors->clear();
        size_t at = 0;
        while (at < text.size()) {
            size_t e = text.find(';', at);
            std::string one = text.substr(at, e == std::string::npos ? std::string::npos : e - at);
            V3 v;
            if (sscanf_s(one.c_str(), "%f %f %f", &v.x, &v.y, &v.z) == 3) anchors->push_back(v);
            at = e == std::string::npos ? text.size() : e + 1;
        }
    }
    return sscanf_s(text.c_str(), "%f %f %f", &pos[0], &pos[1], &pos[2]) == 3;
}

// Game thread. The game's own test of a reinforcement place (the executor's
// Can_Land_Reinforcements, SpaceModeClass vtable +8792F8 slot +0x280 = +4D6FD0): not fogged for
// the player, no reinforcement-blocking object there, inside the map, free hyperspace lane.
// It only reads (a collision query into a local list).
bool CanReinforceAt(uintptr_t type, const V3& p) {
    uintptr_t mode = Rd<uintptr_t>(A(G->activeMode));
    if (!mode || Rd<uintptr_t>(mode) != A(G->spaceModeVtable)) return false;  // the space mode object only
    typedef int (*IdFn)(uintptr_t);
    int id = ((IdFn)A(G->localPlayerId))(A(G->playerList));
    typedef bool (*CanFn)(uintptr_t, int, const float*, uintptr_t, bool, bool);
    float v[3] = {p.x, p.y, p.z};
    return ((CanFn)A(G->spaceCanReinforce))(mode, id, v, type, false, true);
}

// Space: the nearest place to the anchors (preferred one first) the game accepts, at least 350
// units from places already used by this batch. Rings of 12 at 500 to 2500 units.
bool FindSpacePlace(uintptr_t type, const std::vector<V3>& anchors, std::vector<V3>& used, V3& out) {
    for (const V3& c : anchors) {
        for (float r = 500.0f; r <= 2500.0f; r += 400.0f) {
            for (int k = 0; k < 12; ++k) {
                float a = (float)(k * (3.14159265 / 6) + r * 0.001);
                V3 p{c.x + r * std::cos(a), c.y + r * std::sin(a), 0.0f};
                bool tooClose = false;
                for (const V3& u : used)
                    if ((u.x - p.x) * (u.x - p.x) + (u.y - p.y) * (u.y - p.y) < 350.0f * 350.0f) tooClose = true;
                if (tooClose || !CanReinforceAt(type, p)) continue;
                used.push_back(p);
                out = p;
                return true;
            }
        }
    }
    return false;
}

// The i-th landing place of a batch: rings of 6 around the point, 70 game units and then 130 out.
void RingPlace(const float center[3], int i, float out[3]) {
    int ring = i / 6, k = i % 6;
    float r = g_space ? 450.0f + 300.0f * ring : 70.0f + 60.0f * ring;
    float a = (float)(k * (3.14159265 / 3) + ring * 0.5);
    out[0] = center[0] + r * std::cos(a);
    out[1] = center[1] + r * std::sin(a);
    out[2] = center[2];
}

bool SendReinforce(int id, const float pos[3]) {
    typedef uintptr_t (*NewFn)(size_t);
    typedef uintptr_t (*CtorFn)(uintptr_t);
    typedef void (*InitFn)(uintptr_t, int, const float*);
    typedef bool (*AddFn)(uintptr_t, uintptr_t);
    uintptr_t mem = ((NewFn)A(G->gameNew))(0x58);
    if (!mem) return false;
    uintptr_t ev = ((CtorFn)A(G->reinforceEventCtor))(mem);
    float v[3] = {pos[0], pos[1], pos[2]};
    ((InitFn)A(G->reinforceEventInit))(ev, id, v);
    ((AddFn)A(G->outgoingQueueAdd))(A(G->outgoingQueue), ev);
    wchar_t b[160];
    swprintf_s(b, L"order: reinforce id %d at %.0f %.0f %.0f", id, pos[0], pos[1], pos[2]);
    LogLine(b);
    return true;
}

// Sends one event per company, 150 ms apart (as separate clicks would come), then counts what
// left the reserve and says it: the game refuses the rest only when the unit cap is reached.
struct Batch {
    std::vector<uintptr_t> types;
    std::vector<int> ids;  // the ReinforceEvent ids, one per company
    std::vector<std::wstring> names;
    float center[3];
    std::vector<V3> anchors;  // space
};

DWORD WINAPI BatchThread(LPVOID p) {
    Batch* b = (Batch*)p;
    std::vector<uintptr_t> before;
    double t0 = -1;
    RunOnGameThread([&] {
        before = ReadReserveTypes();
        t0 = GameTime();
    });
    int noPlace = 0;
    std::vector<V3> used;
    for (size_t i = 0; i < b->types.size(); ++i) {
        float place[3];
        RingPlace(b->center, (int)i, place);
        uintptr_t t = b->types[i];
        RunOnGameThread([&] {
            if (g_space) {
                V3 p;
                if (!FindSpacePlace(t, b->anchors, used, p)) {
                    ++noPlace;
                    LogLine(L"reserve: no free space place for " + b->names[i]);
                    return;
                }
                place[0] = p.x, place[1] = p.y, place[2] = p.z;
            }
            SendReinforce(b->ids[i], place);
        });
        Sleep(150);
    }
    if (!WaitGameTime(t0, 0.6, 8000)) {
        Say(T(P::TheGameIsPausedTheLanding));
        delete b;
        InterlockedExchange(&g_landing, 0);
        return 0;
    }
    RunOnGameThread([&] {
        std::vector<uintptr_t> after = ReadReserveTypes();
        int landed = (int)before.size() - (int)after.size();
        int asked = (int)b->types.size();
        std::wstring s;
        if (landed >= asked)
            s = asked == 1 ? b->names[0] + T(P::LandingStarted) : T(P::LandingStarted2) + std::to_wstring(asked) + T(P::Companies2);
        else if (landed <= 0 && noPlace >= asked)
            s = T(P::NoRoomToArriveFogOf);
        else if (landed <= 0)
            s = T(P::TheGameLandedNoCompanyThe);
        else
            s = T(P::Landed) + std::to_wstring(landed) + T(P::Of) + std::to_wstring(asked) +
                T(P::TheRestWaitTheUnitCap);
        Say(s);
        LogLine(L"reserve: asked " + std::to_wstring(asked) + L", reserve " + std::to_wstring(before.size()) + L" -> " +
                std::to_wstring(after.size()));
    }, 10000);
    delete b;
    InterlockedExchange(&g_landing, 0);
    return 0;
}

void LandBatch(bool everything) {
    if (InterlockedCompareExchange(&g_landing, 1, 0) != 0) {
        Say(T(P::ALandingIsAlreadyUnderWay));
        return;
    }
    std::vector<Entry> entries = ReadEntries();
    Batch* b = new Batch();
    auto take = [&](uintptr_t type, const std::wstring& name, int want) {
        for (auto it = entries.begin(); it != entries.end() && want > 0;) {
            if (it->type == type) {
                b->types.push_back(type);
                b->ids.push_back(it->id);
                b->names.push_back(name);
                it = entries.erase(it);
                --want;
            } else {
                ++it;
            }
        }
    };
    for (Group& g : g_groups) take(g.type, g.name, everything ? 1000 : g.chosen);
    if (b->types.empty() && !everything && g_index < (int)g_groups.size())  // nothing chosen: one of this group
        take(g_groups[g_index].type, g_groups[g_index].name, 1);
    if (b->types.empty()) {
        Say(T(P::NothingToLand));
        delete b;
        InterlockedExchange(&g_landing, 0);
        return;
    }
    if (!LandingPoint(b->center, g_space ? &b->anchors : nullptr)) {
        Say(g_space ? T(P::FoundNoOwnStationOrShip)
                    : T(P::YouHaveNoReinforcementPointTake));
        delete b;
        InterlockedExchange(&g_landing, 0);
        return;
    }
    Say((g_space ? T(P::CallingIn) : T(P::Landing)) + std::to_wstring(b->types.size()));
    for (Group& g : g_groups) g.chosen = 0;
    g_open = false;
    HANDLE t = CreateThread(nullptr, 0, BatchThread, b, 0, nullptr);
    if (t) {
        CloseHandle(t);
    } else {
        delete b;
        InterlockedExchange(&g_landing, 0);
    }
}

void Open() {
    std::string mode;
    LuaGameState(mode);
    if (mode != "Land" && mode != "Space") {
        Say(T(P::TheReserveWorksInABattle));
        return;
    }
    g_space = mode == "Space";
    g_groups = ReadGroups();
    if (g_groups.empty()) {
        Say(CampaignBattle() ? T(P::NobodyIsLeftInOrbitAll)
            : g_space ? T(P::TheReserveIsEmptyShipsBuilt)
                      : T(P::TheReserveIsEmptyTheGame));
        return;
    }
    g_open = true;
    g_lastKey = GetTickCount();
    g_index = 0;
    int total = 0;
    for (const Group& g : g_groups) total += g.available;
    Say(T(P::Reserve) + std::to_wstring(total) + T(P::Companies3) + std::to_wstring(g_groups.size()) + T(P::Types) +
        GroupLine(g_groups[0]) + T(P::RightAndLeftArrowsHowMany));
}

void Adjust(int d) {
    if (g_groups.empty()) return;
    Group& g = g_groups[g_index];
    g.chosen = (std::max)(0, (std::min)(g.available, g.chosen + d));
    Say(g.name + T(P::ToLand2) + std::to_wstring(g.chosen) + T(P::Of) + std::to_wstring(g.available) +
        T(P::ChosenInAll) + std::to_wstring(TotalChosen()));
}

}  // namespace

bool ReserveHandleKey(UINT msg, WPARAM vk, LPARAM lp) {
    if (msg != WM_KEYDOWN && msg != WM_KEYUP && msg != WM_CHAR) return false;
    if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0) return false;
    if (g_open && GetTickCount() - g_lastKey > 30000) {  // idle: give the keys back to the game
        g_open = false;
        Say(T(P::ReserveClosed));
    }
    if (g_open) {
        if (msg == WM_KEYDOWN) g_lastKey = GetTickCount();
        if (msg == WM_CHAR) return vk == L' ' || vk == L'\r';  // keep Space and Enter from the game
        if (vk != VK_UP && vk != VK_DOWN && vk != VK_NEXT && vk != VK_PRIOR && vk != VK_RETURN && vk != VK_HOME &&
            vk != VK_ESCAPE && vk != VK_F3 && vk != VK_LEFT && vk != VK_RIGHT && vk != VK_SPACE && vk != VK_END)
            return false;
        if (msg == WM_KEYUP) return true;
        int n = (int)g_groups.size();
        bool shift = GetKeyState(VK_SHIFT) < 0;
        switch (vk) {
        case VK_UP:
        case VK_PRIOR:
            if (n) Say(GroupLine(g_groups[g_index = (g_index - 1 + n) % n]));
            break;
        case VK_DOWN:
        case VK_NEXT:
            if (n) Say(GroupLine(g_groups[g_index = (g_index + 1) % n]));
            break;
        case VK_RIGHT: Adjust(1); break;
        case VK_LEFT: Adjust(-1); break;
        case VK_SPACE:
            if (n && !(lp & (1 << 30))) Adjust(g_groups[g_index].chosen < g_groups[g_index].available ? 1000 : -1000);
            break;
        case VK_HOME:
            if (n) Say(GroupLine(g_groups[g_index]));
            break;
        case VK_END:
            if (n && !(lp & (1 << 30))) Say(UnitInfo(g_groups[g_index].type));
            break;
        case VK_RETURN:
            if (!(lp & (1 << 30))) LandBatch(shift);
            break;
        case VK_ESCAPE:
        case VK_F3:
            g_open = false;
            Say(T(P::ReserveClosed));
            break;
        }
        return true;
    }
    if (msg == WM_CHAR || vk != VK_F3) return false;
    if (msg == WM_KEYDOWN && !(lp & (1 << 30))) Open();
    return true;
}

std::wstring ReserveText() {
    std::wstring out;
    RunOnGameThread([&] {
        for (const Group& g : ReadGroups())
            out += L"  " + g.name + L" x" + std::to_wstring(g.available) + L" crc " + std::to_wstring(Rd<int>(g.type + 0xEC)) + L"\n";
        float pos[3];
        std::vector<V3> anchors;
        std::string mode;
        LuaGameState(mode);
        if (LandingPoint(pos, mode == "Space" ? &anchors : nullptr)) {
            wchar_t b[160];
            swprintf_s(b, L"landing point %.0f %.0f %.0f, %d anchors\n", pos[0], pos[1], pos[2], (int)anchors.size());
            out += b;
            std::vector<Group> gs = ReadGroups();
            uintptr_t first0 = GameSelectionFirst();
            uintptr_t testType = !gs.empty() ? gs[0].type : first0 ? Rd<uintptr_t>(first0 + 0x298) : 0;
            if (mode == "Space" && testType) {
                std::vector<V3> used;
                int found = 0;
                V3 p{}, first{};
                while (found < 6 && FindSpacePlace(testType, anchors, used, p)) {
                    if (!found) first = p;
                    ++found;
                }
                swprintf_s(b, L"space places for %s: %d, first %.0f %.0f\n", TypeDisplay(testType).c_str(), found,
                           first.x, first.y);
                out += b;
            }
        } else {
            out += L"no landing point\n";
        }
    });
    return out;
}

bool ReserveKey(unsigned vk) { return ReserveHandleKey(WM_KEYDOWN, vk, 1); }

int ReserveCount() {
    int n = 0;
    RunOnGameThread([&] { n = (int)ReadEntries().size(); }, 5000);
    return n;
}

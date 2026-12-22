// Galactic map and production, through the game's own command bar (TheCommandBar).
// Galactic mode, keys (when no menu dialog took them):
//   PageDown / PageUp            next / previous planet of the category; it is selected as by a click
//   Ctrl+PageDown / Ctrl+PageUp  category: own, enemy, neutral, all planets
//   Home                         the selected planet again; End: its details
//   F2                           build menu of the selected planet (galactic) or factory (battle)
// Build menu: Up/Down or PageUp/PageDown move, Enter orders one, Home repeats, F2 or Esc closes.
//
// Release-build facts (StarWarsG 2024-10, Ghidra + live checks 2026-11-28):
//   TheCommandBar +B27F60: +0x211C Mode (1 = galactic), +0x2A33 LockPlanetSelection,
//     +0xDE0/+0xDE8 planet display list (0x188 each, planet GameObjectClass* first), +0x2150 Planet,
//     +0x1110 BuildableList, +0x2042 TacticalProduction, +0x2048 TacticalProductionObject.
//   Select_Planet +3DE570 (cb, planet, bool); Build_Item +3CAAE0 (cb, type index);
//   Build_Tactical_Item +2E5340 (cb, type index); Can_Produce_Object +2804D0 (player, type,
//   location, 1, 0, 0, 0); PlayerList +A16FD0 with Get_Local_Player +294A40;
//   GameObjectTypeManager +B2F020 (+0x30 types, +0x38 count: a type's index is its position);
//   Position_Camera +448C20 (&TheTutorial +B30350, Vector3*).
//   GameObjectClass: +0x50 ID (= Lua Get_Object_ID), +0x78 position, +0x298 type.
//   GameObjectTypeClass: +0xF8 Name, +0x120 TextNameID.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>
#include "core.h"
#include "../lang.h"
#include "gameaddr.h"
#include "galaxy.h"
#include "orders.h"
#include "scanner.h"
#include "memtools.h"
#include "text.h"
#include "../log.h"
#include "../memory.h"

namespace {

// game addresses: the per-build table G (gameaddr.h)

uintptr_t A(uintptr_t rva) { return g_api->gameBase + rva; }
uintptr_t CB() { return A(G->commandBar); }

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

std::string TypeName(uintptr_t type) {
    std::string name;
    ReadStdString(type + 0xF8, name);
    return name;
}

// ---- planets ------------------------------------------------------------------------------------

struct Planet {
    uintptr_t ptr = 0;
    int id = 0;
    std::wstring name;
    std::string owner, rel;  // rel: own, enemy, other
};

const P kPlanetCats[] = {P::OwnPlanets, P::EnemyPlanets, P::NeutralPlanets, P::AllPlanets, P::MyForces};
constexpr int kForcesCat = 4;
int g_cat = 0;
int g_planetId = 0;  // the planet the mod selected last

bool Galactic() {
    std::string mode;
    LuaGameState(mode);
    return mode == "Galactic" && Rd<int>(CB() + 0x211C) == 1;
}

std::vector<Planet> ReadPlanets() {
    std::vector<Planet> out;
    uintptr_t arr = Rd<uintptr_t>(CB() + 0xDE0);
    int n = Rd<int>(CB() + 0xDE8);
    if (!arr || n <= 0 || n > 1000) return out;
    for (int i = 0; i < n; ++i) {
        Planet p;
        p.ptr = Rd<uintptr_t>(arr + (uintptr_t)i * 0x188);
        if (!p.ptr) continue;
        p.id = Rd<int>(p.ptr + 0x50);
        p.name = TypeDisplay(Rd<uintptr_t>(p.ptr + 0x298));
        out.push_back(p);
    }
    // Owners from the game's Lua: "id owner rel" per planet.
    std::string mode, text;
    void* L = LuaGameState(mode);
    if (L && LuaRunIn(L,
                      "local me = Find_Player('local') local r = {} "
                      "for _, p in ipairs(FindPlanet.Get_All_Planets()) do local o = p.Get_Owner() "
                      "local rel = 'other' if o == me then rel = 'own' elseif o.Is_Enemy(me) then rel = 'enemy' end "
                      "table.insert(r, p.Get_Object_ID() .. ' ' .. o.Get_Faction_Name() .. ' ' .. rel) end "
                      "return table.concat(r, ';')",
                      text)) {
        std::unordered_map<int, std::pair<std::string, std::string>> own;
        size_t p = 0;
        while (p < text.size()) {
            size_t e = text.find(';', p);
            std::string row = text.substr(p, e == std::string::npos ? std::string::npos : e - p);
            p = e == std::string::npos ? text.size() : e + 1;
            char o[64] = {}, r[16] = {};
            int id = 0;
            if (sscanf_s(row.c_str(), "%d %63s %15s", &id, o, (unsigned)sizeof o, r, (unsigned)sizeof r) == 3)
                own[id] = {o, r};
        }
        for (Planet& pl : out) {
            auto it = own.find(pl.id);
            if (it != own.end()) {
                pl.owner = it->second.first;
                pl.rel = it->second.second;
            }
        }
    }
    std::sort(out.begin(), out.end(), [](const Planet& a, const Planet& b) { return a.name < b.name; });
    return out;
}

bool InCat(const Planet& p) {
    switch (g_cat) {
    case 0: return p.rel == "own";
    case 1: return p.rel == "enemy";
    case 2: return p.rel == "other";
    default: return true;
    }
}

std::wstring OwnerWord(const Planet& p) {
    if (p.rel == "own") return T(P::Own);
    if (p.rel == "enemy") {
        const std::string& o = p.owner;
        return T(P::Enemy) + std::wstring(o == "REBEL" ? T(P::Rebels) : o == "EMPIRE" ? T(P::Empire)
                                        : o == "UNDERWORLD" ? T(P::ZannConsortium) : o == "HUTTS" ? T(P::Hutts)
                                        : o == "PIRATES" ? T(P::Pirates) : Widen(o.c_str()));
    }
    return T(P::Neutral);
}

void SelectPlanet(const Planet& p) {
    if (Rd<uint8_t>(CB() + 0x2A33)) return;  // the game locked the selection (a story moment)
    typedef bool (*SelectFn)(uintptr_t, uintptr_t, bool);
    ((SelectFn)A(G->selectPlanet))(CB(), p.ptr, false);
    typedef void (*CamFn)(uintptr_t, float*);
    float pos[3] = {Rd<float>(p.ptr + 0x78), Rd<float>(p.ptr + 0x7C), Rd<float>(p.ptr + 0x80)};
    ((CamFn)A(G->positionCamera))(A(G->tutorial), pos);
    g_planetId = p.id;
}

}  // namespace
bool SendMoveObjectToObject(int objectId, int targetId);  // below, outside the namespace
namespace {

// ---- own forces (fleets in orbit, armies on the ground) ------------------------------------------

struct Force {
    int id = 0;
    std::wstring name, planet, contents;  // contents: a fleet's ships and heroes
    int units = 0;
    bool fleet = false;
};
int g_forceId = 0;  // the force browsed last: Ctrl+End on a planet sends it there
int LuaSendForces(const std::vector<int>& ids, int planetId, bool invade);  // below

// Own fleets and ground companies at planets (their parent is the planet), with their contents.
std::vector<Force> ReadForces() {
    std::vector<Force> out;
    std::string mode, text;
    void* L = LuaGameState(mode);
    if (!L || !LuaRunIn(L, R"LUA(
local me = Find_Player('local')
local list = Find_All_Objects_Of_Type(me)
-- Galactic map (live 2026-11-29): a fleet (GALACTIC_FLEET) and a ground company have the planet as
-- parent; ships and hero teams have the fleet, a company's units the company.
local kids, rows = {}, {}
for i = 1, table.getn(list) do
  local p = list[i].Get_Parent_Object()
  if p then
    local id = p.Get_Object_ID()
    if not kids[id] then kids[id] = {} end
    table.insert(kids[id], list[i])
  end
end
for i = 1, table.getn(list) do
  local o = list[i]
  local t = o.Get_Type()
  local par = o.Get_Parent_Object()
  local ok, loc = false, nil
  if o.Get_Planet_Location then ok, loc = pcall(o.Get_Planet_Location) end
  local fleet = string.find(t.Get_Name(), 'FLEET') ~= nil
  local atPlanet = ok and loc and par and par.Get_Object_ID() == loc.Get_Object_ID()
  -- a fleet in hyperspace has neither parent nor planet (live 2026-11-29)
  local travelling = fleet and not par and not (ok and loc)
  if (atPlanet or travelling) and not o.Is_Category('Structure') then
    local id = o.Get_Object_ID()
    local k = kids[id] or {}
    local what = ''
    if fleet then
      local names, order = {}, {}
      for j = 1, table.getn(k) do
        local n = native('typetext', k[j].Get_Type())
        if n == '' then n = k[j].Get_Type().Get_Name() end
        if not names[n] then names[n] = 0 table.insert(order, n) end
        names[n] = names[n] + 1
      end
      local parts = {}
      for _, n in ipairs(order) do
        if names[n] > 1 then table.insert(parts, n .. ' ' .. names[n]) else table.insert(parts, n) end
      end
      what = table.concat(parts, ', ')
    end
    local name = native('typetext', t)
    if fleet then name = 'fleet' end
    table.insert(rows, id .. '	' .. name .. '	' .. t.Get_Name() .. '	' ..
      (atPlanet and native('typetext', loc.Get_Type()) or '') .. '	' .. table.getn(k) .. '	' .. what .. '	' .. (fleet and 'f' or 'g'))
  end
end
return table.concat(rows, string.char(10))
)LUA", text))
        return out;
    size_t p = 0;
    while (p < text.size()) {
        size_t e = text.find('\n', p);
        std::string row = text.substr(p, e == std::string::npos ? std::string::npos : e - p);
        p = e == std::string::npos ? text.size() : e + 1;
        std::vector<std::string> f;
        size_t q = 0;
        for (;;) {
            size_t t = row.find('\t', q);
            f.push_back(row.substr(q, t == std::string::npos ? std::string::npos : t - q));
            if (t == std::string::npos) break;
            q = t + 1;
        }
        if (f.size() < 5) continue;
        Force fo;
        fo.id = atoi(f[0].c_str());
        fo.name = Widen((f[1].empty() ? f[2] : f[1]).c_str());
        fo.planet = Widen(f[3].c_str());
        fo.units = atoi(f[4].c_str());
        if (f.size() >= 7) {
            fo.contents = Widen(f[5].c_str());
            fo.fleet = f[6] == "f";
        }
        out.push_back(fo);
    }
    std::sort(out.begin(), out.end(), [](const Force& a, const Force& b) { return a.planet < b.planet; });
    return out;
}

std::wstring ForceLine(const Force& f) {
    if (f.fleet)
        return (f.planet.empty() ? std::wstring(T(P::FleetInTransit)) : T(P::FleetAtPlanet) + f.planet) +
               (f.contents.empty() ? L"" : L": " + f.contents);
    std::wstring s = f.name;
    if (f.units > 1) s += T(P::GroupOf) + std::to_wstring(f.units);
    return s + T(P::OnPlanet) + f.planet;
}

void StepForce(int dir) {
    std::vector<Force> list = ReadForces();
    if (list.empty()) {
        Say(T(P::MyForcesNone));
        return;
    }
    int idx = -1;
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].id == g_forceId) idx = (int)i;
    int n = (int)list.size();
    idx = idx < 0 ? (dir > 0 ? 0 : n - 1) : (idx + dir + n) % n;
    g_forceId = list[idx].id;
    Say(ForceLine(list[idx]));
}

// Ctrl+End on a planet: the force browsed last goes there (the game finds the hyperspace route).
void SendForceToSelectedPlanet() {
    uintptr_t sel = Rd<uintptr_t>(CB() + 0x2150);
    if (!g_forceId) {
        Say(T(P::FirstChooseAForceCtrlPageDown));
        return;
    }
    if (!sel) {
        Say(T(P::FirstChooseTheTargetPlanet));
        return;
    }
    std::vector<Force> list = ReadForces();
    const Force* f = nullptr;
    for (const Force& x : list)
        if (x.id == g_forceId) f = &x;
    if (!f) {
        Say(T(P::ThisForceNoLongerExists));
        return;
    }
    std::wstring target = TypeDisplay(Rd<uintptr_t>(sel + 0x298));
    if (LuaSendForces({f->id}, Rd<int>(sel + 0x50), false) > 0)
        Say(f->name + T(P::FliesToPlanet) + target);
    else
        Say(T(P::TheOrderFailed));
}

void StepPlanet(int dir) {
    if (g_cat == kForcesCat) {
        StepForce(dir);
        return;
    }
    std::vector<Planet> all = ReadPlanets(), list;
    for (const Planet& p : all)
        if (InCat(p)) list.push_back(p);
    if (list.empty()) {
        Say(std::wstring(T(kPlanetCats[g_cat])) + T(P::None));
        return;
    }
    int idx = -1;
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].id == g_planetId) idx = (int)i;
    int n = (int)list.size();
    idx = idx < 0 ? (dir > 0 ? 0 : n - 1) : (idx + dir + n) % n;
    SelectPlanet(list[idx]);
    Say(list[idx].name + L", " + OwnerWord(list[idx]) + (IsGoalPlanet(list[idx].name) ? T(P::MissionGoal) : L""));
}

void StepPlanetCat(int dir) {
    g_cat = (g_cat + dir + 5) % 5;
    if (g_cat == kForcesCat) {
        Say(std::wstring(T(kPlanetCats[g_cat])) + L", " + std::to_wstring(ReadForces().size()));
        return;
    }
    std::vector<Planet> all = ReadPlanets();
    int n = 0;
    for (const Planet& p : all)
        if (InCat(p)) ++n;
    Say(std::wstring(T(kPlanetCats[g_cat])) + L", " + std::to_wstring(n));
}

void PlanetDetails(bool full) {
    uintptr_t sel = Rd<uintptr_t>(CB() + 0x2150);
    if (!sel) {
        Say(T(P::NoPlanetIsChosen));
        return;
    }
    std::vector<Planet> all = ReadPlanets();
    for (const Planet& p : all)
        if (p.ptr == sel) {
            std::wstring s = p.name + L", " + OwnerWord(p);
            if (full) {
                std::string mode, credits;
                void* L = LuaGameState(mode);
                if (L && LuaRunIn(L, "Find_Player('local').Get_Credits()", credits))
                    s += T(P::Credits) + std::to_wstring((int)atof(credits.c_str()));  // a fraction in Remake
            }
            Say(s);
            return;
        }
    Say(T(P::PlanetNotFound));
}

// ---- build menu ---------------------------------------------------------------------------------

struct BuildItem {
    uintptr_t type = 0;
    int index = -1;
    std::wstring name;
    std::wstring cost;
    bool available = true;  // the game's own check says it can be built here now (credits apart)
    std::wstring why;       // when not: the reason, from the same counts the game's check uses
};

bool g_buildOpen = false;
DWORD g_buildLastKey = 0;  // the menu closes itself after 10 s without a key, so arrows move the camera again
volatile bool g_retrying = false;  // F2 waits for the game to take a new selection
void OpenBuild();
bool g_buildTactical = false;
bool g_buildPad = false;  // building on a build pad (turrets, bunkers, mineral processors)
bool g_padNotOwn = false;  // that pad was neutral or the enemy's when the menu opened
uintptr_t g_buildLocation = 0;
std::vector<BuildItem> g_items;
int g_itemIndex = 0;

uintptr_t LocalPlayer() {
    typedef uintptr_t (*Fn)(uintptr_t);
    return ((Fn)A(G->localPlayer))(A(G->playerList));
}

bool CanProduce(uintptr_t player, uintptr_t type, uintptr_t location) {
    typedef bool (*Fn)(uintptr_t, uintptr_t, uintptr_t, bool, bool, uintptr_t, uintptr_t);
    return ((Fn)A(G->canProduce))(player, type, location, true, false, 0, 0);
}

// Every type the local player can produce at location now, in the type table's order.
std::vector<BuildItem> Buildable(uintptr_t location) {
    std::vector<BuildItem> out;
    uintptr_t player = LocalPlayer();
    uintptr_t arr = Rd<uintptr_t>(A(G->typeManager) + 0x30);
    int n = Rd<int>(A(G->typeManager) + 0x38);
    if (!player || !arr || n <= 0 || n > 100000) return out;
    for (int i = 0; i < n; ++i) {
        uintptr_t t = Rd<uintptr_t>(arr + (uintptr_t)i * 8);
        if (!t) continue;
        std::string key;
        ReadStdString(t + 0x120, key);
        if (key.empty()) continue;  // types the player never sees by name
        if (!CanProduce(player, t, location)) continue;
        BuildItem it;
        it.type = t;
        it.index = i;
        it.name = TypeDisplay(t);
        out.push_back(it);
    }
    // Costs through Lua: Find_Object_Type(name).Get_Build_Cost().
    std::string code = "local r = {} for _, n in ipairs({";
    for (const BuildItem& it : out) code += "'" + TypeName(it.type) + "',";
    code += "}) do local t = Find_Object_Type(n) table.insert(r, t and t.Get_Build_Cost() or '') end return table.concat(r, ';')";
    std::string mode, text;
    void* L = LuaGameState(mode);
    if (L && LuaRunIn(L, code, text)) {
        size_t p = 0, k = 0;
        while (p <= text.size() && k < out.size()) {
            size_t e = text.find(';', p);
            out[k++].cost = Widen(text.substr(p, e == std::string::npos ? std::string::npos : e - p).c_str());
            if (e == std::string::npos) break;
            p = e + 1;
        }
    }
    return out;
}

// Build pads, land and space (XML 2026-11-29): the type name ends in _PAD or has _PAD_ in it
// (Rebel_Build_Pad, Skirmish_Build_Pad_Defense, Bunker_Pad, Mineral_Extractor_Pad,
// Defense_Satellite_Laser_Pad). Skirmish_Rebel_Star_Base_1 is the station, a factory.
bool IsBuildPad(const std::string& t) {
    return (t.size() >= 4 && t.compare(t.size() - 4, 4, "_PAD") == 0) || t.find("_PAD_") != std::string::npos;
}

// Index of a type in the type manager's table (what Build_Item / Build_Tactical_Item take).
int TypeIndex(uintptr_t type) {
    uintptr_t arr = Rd<uintptr_t>(A(G->typeManager) + 0x30);
    int n = Rd<int>(A(G->typeManager) + 0x38);
    for (int i = 0; i < n && i < 100000; ++i)
        if (Rd<uintptr_t>(arr + (uintptr_t)i * 8) == type) return i;
    return -1;
}

// The game's own "can this be produced here" of a battle factory: TacticalBuildQueueClass check
// release +497140 (queue = PlayerClass +0x3A0, type, factory, 0): the type in the factory's list,
// build limits, cost and time, and the type's tactical prerequisites (type +0xA18 / +0xA20, such as
// a command center level). Credits are not part of it. Pads have no queue check: always true here.
bool CanTactical(uintptr_t type, uintptr_t structure) {
    std::string n = TypeName(Rd<uintptr_t>(structure + 0x298));
    if (IsBuildPad(n)) return true;
    uintptr_t queue = Rd<uintptr_t>(LocalPlayer() + 0x3A0);
    if (!queue) return false;
    typedef char (*Fn)(uintptr_t, uintptr_t, uintptr_t, char);
    return ((Fn)A(G->canQueue))(queue, type, structure, 0) != 0;
}

// Why the game's check (+497140) refuses a type, from the counts it compares (release, Ghidra
// 2026-11-29; all three only read): +281C70 (player, type, team) how many were ever built (player
// +0x198 pairs), +281DF0 how many exist now including the reserve (+0x2C8), +281AC0 how many are
// being built (queue +0x3A0). Limits on the type: +0x888 / +0x88C ever built (player / team),
// +0x880 / +0x884 at once; 0 = never, negative = no limit. Prerequisites: +0xA18 array (stride
// 0x10, type at +8), count +0xA20, each needs one existing (team count).
std::wstring WhyNotTactical(uintptr_t type) {
    uintptr_t player = LocalPlayer();
    if (!player) return T(P::Unavailable);
    typedef int (*CountFn)(uintptr_t, uintptr_t, char);
    CountFn everBuilt = (CountFn)A(G->countEverBuilt), exists = (CountFn)A(G->countExisting), building = (CountFn)A(G->countInProduction);
    bool upgrade = TypeName(type).find("UPGRADE") != std::string::npos;
    int inProd = building(player, type, 0);
    if (inProd > 0) return T(P::AlreadyBeingBuilt);
    int inReserve = 0;
    uintptr_t arr = Rd<uintptr_t>(player + 0x2C8);
    int n = Rd<int>(player + 0x2D0);
    for (int i = 0; i < n && i < 500; ++i) inReserve += Rd<uintptr_t>(arr + (uintptr_t)i * 8) == type;
    int cur0 = Rd<int>(type + 0x880), cur1 = Rd<int>(type + 0x884);
    int life0 = Rd<int>(type + 0x888), life1 = Rd<int>(type + 0x88C);
    if (cur0 == 0 || cur1 == 0 || life0 == 0 || life1 == 0) return T(P::UnavailableInThisBattle);
    if ((cur0 > 0 && exists(player, type, 0) >= cur0) || (cur1 > 0 && exists(player, type, 1) >= cur1)) {
        if (inReserve > 0) return T(P::AlreadyBoughtWaitsInTheReserve);
        return upgrade ? T(P::AlreadyDone) : T(P::AlreadyHaveItNoMoreAt);
    }
    if ((life0 > 0 && everBuilt(player, type, 0) >= life0) || (life1 > 0 && everBuilt(player, type, 1) >= life1))
        return upgrade ? T(P::AlreadyDone) : T(P::AlreadyBoughtNoMoreInThis);
    std::wstring need;
    uintptr_t pre = Rd<uintptr_t>(type + 0xA18);
    int pn = Rd<int>(type + 0xA20);
    for (int i = 0; i < pn && i < 16; ++i) {
        uintptr_t t = Rd<uintptr_t>(pre + (uintptr_t)i * 0x10 + 8);
        if (t && exists(player, t, 1) < 1) need += (need.empty() ? L"" : L", ") + TypeDisplay(t);
    }
    if (!need.empty()) return T(P::FirstNeeds) + need;
    return T(P::UnavailableRequirementsNotMet);
}

// What a factory builds in a battle: its type's TacticalBuildableObjectTypes lists, pairs of
// (FactionClass*, MultiNameReferenceClass) at type +0x9B8 (campaign) and +0x9D0 (skirmish and
// multiplayer) in the release build (PDB: +0x9F8 / +0xA10). MultiNameReferenceClass is a
// DynamicVectorClass<NameReferenceClass {char* Name, GameObjectTypeClass* Object}>: vtable, array,
// count. The game's TacticalBuildQueueClass::Begin_Production decides whether an order starts.
std::vector<BuildItem> BuildableTactical(uintptr_t structure) {
    std::vector<BuildItem> out;
    uintptr_t type = Rd<uintptr_t>(structure + 0x298);
    std::string mode, campaign;
    void* L = LuaGameState(mode);
    bool isCampaign = L && LuaRunIn(L, "tostring(Is_Campaign_Game())", campaign) && campaign == "true";
    uintptr_t vec = type + (isCampaign ? 0x9B8 : 0x9D0);
    uintptr_t b = Rd<uintptr_t>(vec), e = Rd<uintptr_t>(vec + 8);
    if (!b || e < b || e - b > 0x28 * 16) return out;
    // Lists are per faction (the pair's FactionClass*); keep the local player's (PlayerClass +0x68).
    uintptr_t faction = Rd<uintptr_t>(LocalPlayer() + 0x68);
    bool anyMine = false;
    for (uintptr_t pair = b; pair < e; pair += 0x28) anyMine |= Rd<uintptr_t>(pair) == faction;
    for (uintptr_t pair = b; pair < e; pair += 0x28) {
        if (anyMine && Rd<uintptr_t>(pair) != faction) continue;
        uintptr_t arr = Rd<uintptr_t>(pair + 0x10);
        int n = Rd<int>(pair + 0x18);
        for (int i = 0; i < n && i < 64; ++i) {
            uintptr_t t = Rd<uintptr_t>(arr + (uintptr_t)i * 16 + 8);
            if (!t) continue;
            bool dup = false;
            for (const BuildItem& x : out) dup |= x.type == t;
            if (dup) continue;
            BuildItem it;
            it.type = t;
            it.index = TypeIndex(t);
            it.name = TypeDisplay(t);
            it.available = CanTactical(t, structure);
            if (!it.available) it.why = WhyNotTactical(t);
            if (it.index >= 0) out.push_back(it);
        }
    }
    std::string code = "local r = {} for _, n in ipairs({";
    for (const BuildItem& it : out) code += "'" + TypeName(it.type) + "',";
    code += "}) do local t = Find_Object_Type(n) table.insert(r, t and t.Get_Tactical_Build_Cost() or '') end "
            "return table.concat(r, ';')";
    std::string text;
    if (L && LuaRunIn(L, code, text)) {
        size_t p = 0, k = 0;
        while (p <= text.size() && k < out.size()) {
            size_t q = text.find(';', p);
            out[k++].cost = Widen(text.substr(p, q == std::string::npos ? std::string::npos : q - p).c_str());
            if (q == std::string::npos) break;
            p = q + 1;
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const BuildItem& a, const BuildItem& b) { return a.available > b.available; });
    LogLine(L"build: " + std::to_wstring(out.size()) + L" tactical choices (" + (isCampaign ? L"campaign" : L"skirmish") +
            L" list)");
    return out;
}

std::wstring ItemLine(const BuildItem& it) {
    std::wstring s = it.name;
    if (!it.cost.empty() && it.cost != L"0") s += L", " + it.cost + T(P::Credits2);
    if (!it.available) s += L", " + (it.why.empty() ? std::wstring(T(P::UnavailableRequirementsNotMet)) : it.why);
    return s;
}

// The player's credits (PlayerClass +0x70, float; the field TacticalBuildQueue's Begin_Production
// compares the cost with, release +496A20).
float Credits() { return Rd<float>(LocalPlayer() + 0x70); }

// How many of a type the player is producing now, on every planet or in this battle (the game's
// own count, reads only). Game thread.
int InProductionNow(uintptr_t type) {
    typedef int (*CountFn)(uintptr_t, uintptr_t, char);
    uintptr_t player = LocalPlayer();
    if (!player || !type || !Rd<uintptr_t>(A(G->activeMode))) return 0;  // the count reads the active mode
    return ((CountFn)A(G->countInProduction))(player, type, 0);
}

// After an order, the game itself tells whether it started, when the event has run (a frame or two
// later): it takes the credits at once, or with Pay_As_You_Go (GameConstants; Remake 5.0) little by
// little while it builds, and then only the count in production shows it. The mod waits and says
// what happened instead of assuming. producing: InProductionNow before the order.
void VerifyOrder(const std::wstring& name, uintptr_t type, int producing, float before, float cost) {
    struct Check {
        std::wstring name;
        uintptr_t type;
        int producing;
        float before, cost;
        double t0;
    };
    Check* c = new Check{name, type, producing, before, cost, GameTime()};
    HANDLE t = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        Check* c = (Check*)p;
        if (!WaitGameTime(c->t0, 0.5, 8000)) {
            Say(c->name + T(P::TheGameIsPausedTheOrder));
            delete c;
            return 0;
        }
        RunOnGameThread([c] {
            float now = Credits();
            float need = c->cost > 0 ? c->cost * 0.5f : 1.0f;
            int producing = InProductionNow(c->type);
            if (c->before - now >= need || producing > c->producing)
                Say(c->name + T(P::InProduction));
            else
                Say(c->name + T(P::TheGameDidNotStartProduction));
            LogLine(L"build: verify " + c->name + L" credits " + std::to_wstring((int)c->before) + L" -> " +
                    std::to_wstring((int)now) + L", in production " + std::to_wstring(c->producing) + L" -> " +
                    std::to_wstring(producing));
        });
        delete c;
        return 0;
    }, c, 0, nullptr);
    if (t) CloseHandle(t);
    else delete c;
}

bool g_padFromSelection = false;  // the pad came from the game's selection, not the scanner

// The pad's owner read now: the scanner's check for its own object, else owner id (object +0x58).
bool PadOwnNow(uintptr_t pad) {
    if (!g_padFromSelection) return ScannerCurrentIsOwnNow();
    typedef int (*IdFn)(uintptr_t);
    return Rd<int>(pad + 0x58) == ((IdFn)A(G->localPlayerId))(A(G->playerList));
}

void OpenBuild() {
    uintptr_t loc = 0;
    bool tactical = false;
    if (Galactic()) {
        loc = Rd<uintptr_t>(CB() + 0x2150);
        if (!loc) {
            Say(T(P::FirstChooseAPlanetPageDown));
            return;
        }
    } else {
        // In a battle: the factory the scanner stands on is selected first (the game's own
        // selection command); the command bar takes it as its production object a moment later.
        // A build pad in the scanner: what can stand on it (the game's own checks run on Enter).
        // What was chosen last wins: the game's selection (a group number key, Period, a click)
        // or the scanner's object.
        uintptr_t sel = GameSelectionFirst();
        bool useSel = sel && GameSelectionTick() > ScannerLastUseTick();
        std::string anyType = useSel ? TypeName(Rd<uintptr_t>(sel + 0x298)) : ScannerCurrentType();
        if (IsBuildPad(anyType)) {
            uintptr_t pad = useSel ? sel : ScannerCurrentPointer();
            if (!pad) {
                Say(T(P::TheBuildPadIsGone));
                return;
            }
            g_padFromSelection = useSel;
            g_items = BuildableTactical(pad);
            g_buildLocation = pad;
            g_buildTactical = true;
            g_buildPad = true;
            std::wstring where = TypeDisplay(Rd<uintptr_t>(pad + 0x298));
            if (g_items.empty()) {
                Say(where + T(P::NothingCanBeBuiltHere));
                return;
            }
            g_buildOpen = true;
            g_buildLastKey = GetTickCount();  // else the idle close shut the menu on F2's key-up
            g_itemIndex = 0;
            // A neutral or enemy pad is captured first (space pads: own units within its
            // Capture_Point_Radius, 550, for 10 s); the game refuses orders on it until then.
            g_padNotOwn = !PadOwnNow(pad);
            Say(T(P::BuildingOnThePad) + where + (g_padNotOwn ? T(P::ThePadIsNotYoursTake) : L"") +
                L", " + std::to_wstring(g_items.size()) + T(P::Options) + ItemLine(g_items[0]));
            return;
        }
        std::string want = useSel ? std::string() : ScannerCurrentOwnType();
        uintptr_t cur = Rd<uint8_t>(CB() + 0x2042) ? Rd<uintptr_t>(CB() + 0x2048) : 0;
        std::string curType = cur ? TypeName(Rd<uintptr_t>(cur + 0x298)) : std::string();
        // The command bar takes the selected factory as its production object a moment after the
        // game's own select; select it that way (scanner object, or the selection again) and retry.
        bool reselect = !g_retrying && (useSel ? cur != sel : !want.empty() && want != curType);
        if (reselect) {
            if (useSel ? ScannerGameSelect(sel) : ScannerSelectCurrentQuiet()) {
                g_retrying = true;
                HANDLE t = CreateThread(nullptr, 0, [](LPVOID) -> DWORD {
                    Sleep(400);
                    RunOnGameThread([] {
                        OpenBuild();
                        g_retrying = false;
                    });
                    return 0;
                }, nullptr, 0, nullptr);
                if (t) CloseHandle(t);
                return;
            }
        }
        if (!cur) {
            Say(useSel ? TypeDisplay(Rd<uintptr_t>(sel + 0x298)) + T(P::TheSelectionBuildsNothingSelectA)
                       : T(P::ThisBuildingBuildsNothingChooseA));
            return;
        }
        loc = cur;
        tactical = true;
    }
    g_items = tactical ? BuildableTactical(loc) : Buildable(loc);
    g_buildLocation = loc;
    g_buildTactical = tactical;
    g_buildPad = false;
    std::wstring where = TypeDisplay(Rd<uintptr_t>(loc + 0x298));
    if (g_items.empty()) {
        Say(where + T(P::NothingToBuildNow));
        return;
    }
    g_buildOpen = true;
    g_buildLastKey = GetTickCount();
    g_itemIndex = 0;
    Say(T(P::BuildMenu) + where + L", " + std::to_wstring(g_items.size()) + T(P::Options) + ItemLine(g_items[0]));
}

void CloseBuild(bool speak) {
    g_buildOpen = false;
    g_items.clear();
    if (speak) Say(T(P::BuildMenuClosed));
}

void MoveItem(int d) {
    int n = (int)g_items.size();
    if (!n) return;
    g_itemIndex = (g_itemIndex + d + n) % n;
    Say(ItemLine(g_items[g_itemIndex]));
}

// Building on a pad as the command bar does (CommandBarClass::Build_Tactical_Object, release
// +2E53E0): the pad's behavior 0x29 (TacticalBuildObjectsBehaviorClass) Request_Build_New_Object
// +42EDF0 (behavior, pad, type, local player id). It checks ownership, fog of war, an existing or
// unfinished object, the cooldown and the credits, and only then sends the TacticalBuildEvent.
void OrderOnPad(const BuildItem& it) {
    uintptr_t pad = g_buildLocation;
    if (g_padNotOwn && !PadOwnNow(pad)) {  // read again: it may have been captured since
        Say(T(P::ThePadIsNotYoursBring));
        return;
    }
    uintptr_t vt = Rd<uintptr_t>(pad);
    typedef uintptr_t (*GetBehaviorFn)(uintptr_t, int);
    uintptr_t behavior = ((GetBehaviorFn)Rd<uintptr_t>(vt + 0x10))(pad, 0x29);
    if (!behavior) {
        Say(T(P::NothingCanBeBuiltOnThis));
        return;
    }
    typedef int (*IdFn)(uintptr_t);
    int playerId = ((IdFn)A(G->localPlayerId))(A(G->playerList));
    uintptr_t before = Rd<uintptr_t>(Rd<uintptr_t>(pad + 0x150) + 0x10);
    float credits = Credits(), cost = (float)_wtof(it.cost.c_str());
    if (cost > 0 && credits < cost) {
        Say(it.name + T(P::NotEnoughCreditsNeeds) + it.cost + T(P::YouHave) + std::to_wstring((int)credits));
        return;
    }
    int producing = InProductionNow(it.type);
    typedef void (*RequestFn)(uintptr_t, uintptr_t, uintptr_t, int);
    ((RequestFn)A(G->requestBuild))(behavior, pad, it.type, playerId);
    LogLine(L"build: pad order " + it.name + L" on pad " + std::to_wstring(Rd<int>(pad + 0x50)));
    (void)before;
    // One structure per pad: the menu closes with the order (the player, 2026-11-29).
    CloseBuild(false);
    Say(T(P::OrderingOnThePad) + it.name + T(P::BuildMenuClosed2));
    VerifyOrder(it.name, it.type, producing, credits, cost);
}

void OrderItem() {
    const BuildItem it = g_items[g_itemIndex];
    if (g_buildPad) {
        OrderOnPad(it);
        return;
    }
    uintptr_t player = LocalPlayer();
    uintptr_t loc = g_buildTactical ? Rd<uintptr_t>(CB() + 0x2048) : Rd<uintptr_t>(CB() + 0x2150);
    if (loc != g_buildLocation) {
        Say(T(P::TheBuildingPlaceHasChangedOpen));
        CloseBuild(false);
        return;
    }
    if (!g_buildTactical && !CanProduce(player, it.type, loc)) {
        Say(it.name + T(P::NotPossibleNowNotEnoughCredits));
        return;
    }
    if (g_buildTactical && !CanTactical(it.type, loc)) {
        Say(it.name + L": " + WhyNotTactical(it.type));
        return;
    }
    float before = Credits();
    float cost = (float)_wtof(it.cost.c_str());
    if (cost > 0 && before < cost) {
        Say(it.name + T(P::NotEnoughCreditsNeeds) + it.cost + T(P::YouHave) + std::to_wstring((int)before));
        return;
    }
    int producing = InProductionNow(it.type);
    typedef void (*Fn)(uintptr_t, int);
    ((Fn)A(g_buildTactical ? G->buildTactical : G->buildItem))(CB(), it.index);
    LogLine(L"build: ordered " + it.name + L" (type index " + std::to_wstring(it.index) + L")");
    Say(T(P::Ordering) + it.name);
    VerifyOrder(it.name, it.type, producing, before, cost);
}

// Sends own forces to a planet with the game's own story commands (Lua, as the campaign scripts do
// it: Assemble_Fleet(units).Move_To(planet), STORY_CAMPAIGN_UNDERWORLD.LUA): a fleet is moved as
// it is; ground armies and heroes on one planet are first assembled into a new fleet (transports
// included), which the game sends along its own hyperspace route. Proven 2026-11-29: Emperor
// Palpatine from Corellia went into a new GALACTIC_FLEET in hyperspace. Returns how many left, -1
// when the Lua state is missing.
int LuaSendForces(const std::vector<int>& ids, int planetId, bool invade) {
    std::string mode, r;
    void* L = LuaGameState(mode);
    if (!L) return -1;
    std::string want;
    for (int id : ids) want += std::to_string(id) + ",";
    std::string code =
        "local me = Find_Player('local') local want = {" + want + "} local pid = " + std::to_string(planetId) +
        " local invade = " + (invade ? "true" : "false") + R"LUA(
local byId = {}
for _, o in ipairs(Find_All_Objects_Of_Type(me)) do byId[o.Get_Object_ID()] = o end
local target = nil
for _, q in ipairs(FindPlanet.Get_All_Planets()) do if q.Get_Object_ID() == pid then target = q end end
if not invade and not target then return 'noplanet' end
local groups, sent = {}, 0
-- Move_To moves one hyperspace jump at a time: its block object (MovementBlockStatus) sends the
-- next jump only when IsFinished() is asked, as BlockOnCommand (PGBASE.LUA) does in a loop. The
-- mod keeps the blocks and asks every second (GalaxyPumpMoves).
if not EawAccessMoves then EawAccessMoves = {} end
local function keep(b, f) if b and target then table.insert(EawAccessMoves, {b = b, f = f, to = native('typetext', target.Get_Type()), p = target, t0 = GetCurrentTime()}) end end
for _, id in ipairs(want) do
  local o = byId[id]
  if o then
    if string.find(o.Get_Type().Get_Name(), 'FLEET') then
      local ok, b = false, nil
      if invade then ok = pcall(o.Invade) else ok, b = pcall(o.Move_To, target) end
      if ok then sent = sent + 1 keep(b, o) end
    elseif not invade then
      local ok, l = pcall(o.Get_Planet_Location)
      local k = (ok and l) and l.Get_Object_ID() or 0
      if not groups[k] then groups[k] = {} end
      table.insert(groups[k], o)
    end
  end
end
for _, g in pairs(groups) do
  local ok, f = pcall(Assemble_Fleet, g)
  if ok and f then
    local ok2, b = pcall(f.Move_To, target)
    if ok2 then sent = sent + table.getn(g) keep(b, f) end
  end
end
return sent
)LUA";
    if (!LuaRunIn(L, code, r)) return -1;
    LogLine(L"armies: lua send -> " + Widen(r.c_str()));
    if (r == "noplanet") return 0;
    return atoi(r.c_str());
}

// ---- a battle waiting for the player's choice (galactic map) -------------------------------------
// The game pauses the galactic map and shows its pending-battle panel (command bar components
// choice_button_left / choice_button_right, not a GUI dialog, so the menu navigator does not see
// it). Release, from the component table (+A213C8 / +A21410, click logic at +0x18) and Ghidra
// 2026-11-29: Is_Galactic_Game_Paused_For_Pending_Tactical_Battle +28AF00 (&GameModeManager
// +B153E0); "fight" = Component_Logic_Click_Tactical_Battle +347580 (no use of its argument),
// "auto-resolve" = Component_Logic_Click_Autoresolve +347850 (reads only the component id at
// +0xA8, which must be 0x236). Enter fights, Shift+Enter auto-resolves, Home repeats.
std::wstring g_abilityPlanet;  // the planet of the last planet ability the mod used
std::wstring g_corrPlanet;     // the planet of the corruption chosen last, and when
DWORD g_corrTick = 0;
bool g_battlePending = false;
std::wstring g_battleWhere;

bool BattlePendingNow() {
    typedef char (*Fn)(uintptr_t);
    return ((Fn)A(G->isPausedForBattle))(A(G->gameModeManager)) == 1;
}

// Where: planets with an own fleet and an enemy (owner or fleet), or an own planet with an enemy fleet.
std::wstring BattlePlanets() {
    std::string mode, r;
    void* L = LuaGameState(mode);
    if (!L || !LuaRunIn(L, R"LUA(
local me = Find_Player('local')
local mine, foe = {}, {}
local function scan(p, t)
  if not p then return end
  for _, o in ipairs(Find_All_Objects_Of_Type(p)) do
    if string.find(o.Get_Type().Get_Name(), 'FLEET') then
      local ok, l = pcall(o.Get_Planet_Location)
      if ok and l then t[l.Get_Object_ID()] = true end
    end
  end
end
scan(me, mine)
for _, n in ipairs({'Rebel', 'Empire', 'Underworld', 'Pirates', 'Hutts'}) do
  local ok, p = pcall(Find_Player, n)
  if ok and p and p ~= me and p.Is_Enemy(me) then scan(p, foe) end
end
local out = {}
for _, pl in ipairs(FindPlanet.Get_All_Planets()) do
  local id, o = pl.Get_Object_ID(), pl.Get_Owner()
  if (mine[id] and (foe[id] or (o ~= me and o.Is_Enemy(me)))) or (o == me and foe[id]) then
    table.insert(out, native('typetext', pl.Get_Type()))
  end
end
return table.concat(out, ', ')
)LUA", r) || r.rfind("error", 0) == 0 || r == "(no value)")
        return L"";
    return Widen(r.c_str());
}

void SayBattlePrompt() {
    Say((g_battleWhere.empty() ? std::wstring(T(P::Battle)) : T(P::BattleAtPlanet) + g_battleWhere) +
        T(P::EnterFightItYourselfShiftEnter));
}

void CheckPendingBattle() {
    bool now = Galactic() && BattlePendingNow();
    if (now && !g_battlePending) {
        g_battleWhere = BattlePlanets();
        // a corruption mission just chosen (Honoghr, Mandalore): its planet, not a guess
        if (!g_corrPlanet.empty() && GetTickCount() - g_corrTick < 20000) g_battleWhere = g_corrPlanet;
        LogLine(L"battle: pending at " + g_battleWhere);
        SayBattlePrompt();
    }
    g_battlePending = now;
}

void FightBattle(bool autoResolve) {
    if (!BattlePendingNow()) {
        g_battlePending = false;
        Say(T(P::TheBattleNoLongerWaitsFor));
        return;
    }
    if (autoResolve) {
        static uint8_t fake[0x100] = {};  // the handler reads only the component id
        *(int*)(fake + 0xA8) = 0x236;
        typedef void (*Fn)(void*);
        ((Fn)A(G->clickAutoresolve))(fake);
        Say(T(P::AutoResolvingTheBattle));
    } else {
        typedef void (*Fn)(void*);
        ((Fn)A(G->clickTacticalBattle))(nullptr);
        Say(T(P::StartingTheBattle));
    }
    LogLine(std::wstring(L"battle: ") + (autoResolve ? L"auto-resolve" : L"fight"));
    g_battlePending = false;
}

// Every second (orders' watcher): asks each kept move whether it is finished, which sends its next
// jump; speaks the planets reached.
void PumpMovesNow() {
    std::string mode, r;
    void* L = LuaGameState(mode);
    if (!L || mode != "Galactic") return;
    if (!LuaRunIn(L, R"LUA(
if not EawAccessMoves or table.getn(EawAccessMoves) == 0 then return '' end
local keep, done, seen = {}, {}, {}
local waiting = {}
for _, m in ipairs(EawAccessMoves) do
  local ok, f = pcall(m.b.IsFinished)
  -- a fleet held at the planet by the story (Mandalore piracy, 2026-11-29): say so once
  if ok and not f and m.t0 and not m.told and GetCurrentTime() - m.t0 > 90 then
    m.told = true
    if not seen['w' .. m.to] then seen['w' .. m.to] = true table.insert(waiting, m.to) end
  end
  if ok and not f then table.insert(keep, m)
  elseif ok and not seen[m.to] then
    -- finished: say "arrived" only when the fleet is really at the planet (a refused move finishes
    -- at once and the fleet stays where it was: Hypori, 2026-11-29)
    local there = true
    if m.f and m.p then
      local okf, l = pcall(m.f.Get_Planet_Location)
      -- a fleet merged into another on arrival is gone: count it as arrived
      there = (not okf) or (l ~= nil and l.Get_Object_ID() == m.p.Get_Object_ID())
    end
    if there then seen[m.to] = true table.insert(done, m.to) end
  end
end
EawAccessMoves = keep
local r = table.concat(done, ', ')
if table.getn(waiting) > 0 then r = r .. '|' .. table.concat(waiting, ', ') end
return r
)LUA", r))
        return;
    if (r.empty() || r.rfind("error", 0) == 0 || r == "(no value)") return;
    std::string arrived = r, waiting;
    size_t bar = r.find('|');
    if (bar != std::string::npos) {
        arrived = r.substr(0, bar);
        waiting = r.substr(bar + 1);
    }
    if (!arrived.empty()) {
        LogLine(L"armies: arrived " + Widen(arrived.c_str()));
        Say(T(P::ArrivedAtPlanet) + Widen(arrived.c_str()));
    }
    if (!waiting.empty()) {
        LogLine(L"armies: still on the way to " + Widen(waiting.c_str()));
        Say(T(P::TheForcesAreStillOnThe) + Widen(waiting.c_str()) +
            T(P::TheWayCanBeLongWithout));
    }
}

// ---- Planet abilities (the planet's context-sensitive slots) ----------------------------------------
// The player drags a unit onto a planet's ability slot ("SPREAD CORRUPTION", sabotage, spy ...). The
// game's drop handler (release +3D2900, 2026-11-29) checks the unit (+398670: its behaviour list at
// +0x100 holds an ability of kind 6 that fits the planet; a team, +0x337 != -1, is checked through
// its members), asks the story whether it blocks the drop (+326A30 on mode+0xA0), then queues a
// SpecialAbilityEventClass (0x158 bytes; constructor +4B4210; +4B5320 sets kind 1 = "activate
// deployed ability", +0x13C planet id, +0x140 unit id) into the outgoing event queue (+3B01F0 on
// +B2ED18). Its Execute (+4B4D70, kind 1) calls +3A00B0(unit, planet), the unit's planet ability;
// for corruption (CorruptionAbilityClass Apply_Effect +52B160) a human player gets the corruption
// choice dialog. The mod queues the same event, so the game, its rules and the story see a drop.
struct AbilityUnit {
    int id = 0;
    uintptr_t unit = 0, planet = 0;
    std::wstring name, planetName;
};

bool CanUseAtPlanet(uintptr_t unit, uintptr_t planet) {
    if (!unit || !planet || !Rd<uintptr_t>(unit + 0x100)) return false;
    typedef char (*Fn)(uintptr_t, uintptr_t);
    char r = 0;
    __try { r = ((Fn)A(G->canUsePlanetAbility))(unit, planet); } __except (EXCEPTION_EXECUTE_HANDLER) { r = 0; }
    return r != 0;
}

// The units inside a force (itself, its fleet's teams and their members) that can use a planet
// ability where they stand. Game thread.
std::vector<AbilityUnit> AbilityUnits(int forceId) {
    std::vector<AbilityUnit> out;
    std::string mode, r;
    void* L = LuaGameState(mode);
    if (!L) return out;
    std::string code = "local fid = " + std::to_string(forceId) + R"LUA(
local me = Find_Player('local')
local rows = {}
for _, o in ipairs(Find_All_Objects_Of_Type(me)) do
  local p, inside = o, false
  for k = 1, 4 do
    if not p then break end
    if p.Get_Object_ID() == fid then inside = true break end
    p = p.Get_Parent_Object()
  end
  if inside then
    local ok, loc = pcall(o.Get_Planet_Location)
    if ok and loc then
      local n = native('typetext', o.Get_Type())
      if n == '' then n = o.Get_Type().Get_Name() end
      local pn = native('typetext', loc.Get_Type())
      if pn == '' then pn = loc.Get_Type().Get_Name() end
      table.insert(rows, o.Get_Object_ID() .. ';' .. native('objptr', o) .. ';' .. native('objptr', loc) .. ';' .. n .. ';' .. pn)
    end
  end
end
return table.concat(rows, '\n')
)LUA";
    if (!LuaRunIn(L, code, r) || r.rfind("error", 0) == 0) return out;
    size_t pos = 0;
    while (pos < r.size()) {
        size_t e = r.find('\n', pos);
        std::string line = r.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
        pos = e == std::string::npos ? r.size() : e + 1;
        std::vector<std::string> f;
        size_t q = 0;
        for (int k = 0; k < 4; ++k) {
            size_t c = line.find(';', q);
            if (c == std::string::npos) break;
            f.push_back(line.substr(q, c - q));
            q = c + 1;
        }
        if (f.size() < 4) continue;
        AbilityUnit u;
        u.id = atoi(f[0].c_str());
        u.unit = (uintptr_t)_strtoui64(f[1].c_str(), nullptr, 16);
        u.planet = (uintptr_t)_strtoui64(f[2].c_str(), nullptr, 16);
        u.name = Widen(f[3].c_str());
        u.planetName = Widen(line.substr(q).c_str());
        if (CanUseAtPlanet(u.unit, u.planet)) out.push_back(u);
    }
    return out;
}

// Queues the game's own "unit dropped on the planet's ability slot" event. Game thread.
// Returns 1 queued, 0 the story or the rules refused, -1 failed.
int QueueAbilityEvent(uintptr_t unit, uintptr_t planet) {
    uintptr_t mode = Rd<uintptr_t>(A(G->activeMode));
    if (!mode || !CanUseAtPlanet(unit, planet)) return 0;
    typedef char (*StoryFn)(uintptr_t, uintptr_t, uintptr_t, char);
    typedef uintptr_t (*NewFn)(size_t);
    typedef uintptr_t (*CtorFn)(uintptr_t);
    typedef void (*InitFn)(uintptr_t, uintptr_t, uintptr_t);
    typedef char (*AddFn)(uintptr_t, uintptr_t);
    __try {
        if (((StoryFn)A(G->storyDropVeto))(mode + 0xA0, unit, planet, 0)) return 0;
        uintptr_t ev = ((NewFn)A(G->gameNew))(0x158);
        if (!ev) return -1;
        ((CtorFn)A(G->specialAbilityEventCtor))(ev);
        ((InitFn)A(G->specialAbilityEventInit))(ev, unit, planet);
        ((AddFn)A(G->outgoingQueueAdd))(A(G->outgoingQueue), ev);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
    return 1;
}

int UsePlanetAbility(const AbilityUnit& u) {
    int r = QueueAbilityEvent(u.unit, u.planet);
    if (r != 1) {
        LogLine(L"planet ability: refused (" + std::to_wstring(r) + L") for " + u.name);
        return r;
    }
    LogLine(L"planet ability: queued for " + u.name + L" at " + u.planetName);
    return 1;
}

// ---- The corruption choice dialog ----------------------------------------------------------------
// After a Defiler (or another corrupting unit) is dropped on a planet, CommandBarClass opens its
// corruption dialog (Activate_Corruption_Dialog, release +3C6EB0). CommandBar fields (StarWarsI.pdb
// layout, same offsets in release, live 2026-11-29): +0x2B28 DynamicVectorClass<CorruptionChoice
// Properties> (array +0x2B30, count +0x2B38), +0x2B40 the unit's id, +0x2B44 info only, +0x2B48 the
// planet, +0x2B58 dialog active. A choice is 0x68 bytes: +0 CorruptionTypeEnum, +4 required credits
// (float), +0x48 the briefing text key (std::string, e.g. TEXT_CORRUPTION_HONOGHR_STORY_INTIMIDATION).
// Picking one: Select_Corruption_Choice (+3DE390, CommandBar, index) queues the game's corruption
// event; closing: +3CEAB0. The enum order follows the game's name table (+86D1A8): 0 intimidation,
// 3 racketeering (both proven by their text keys on Honoghr), the others in table order.
const P kCorruptionNames[] = {P::Intimidation, P::Piracy, P::Kidnapping, P::Racketeering,
                                     P::BribedMilitary, P::Bribery, P::BlackMarket, P::BondedCitizens};
bool g_corrOpen = false;
int g_corrIdx = 0;
struct CorrChoice {
    int type = 0;
    float credits = 0;
    std::wstring text;
    std::wstring missing;  // the requirements not met, in words
};

// The requirement checks the game runs before a corruption (CorruptionChoiceProperties, release,
// the order the AI calls them in +52B160): +523780 credits, +5237B0 earlier corruption missions,
// +523810 planet type, +523950 units (choice +0x10 unit types, +0x18 their count, +0x20 how many
// units; out: how many the player has there). Shola 2026-11-29: racketeering needed 3
// UNDERWORLD_DISRUPTOR_MERC, the player had none and the game only played its "no" sound.
uintptr_t LocalPlayerObject() {
    typedef int (*IdFn)(uintptr_t);
    typedef uintptr_t (*PlayerFn)(uintptr_t, int);
    int id = ((IdFn)A(G->localPlayerId))(A(G->playerList));
    return ((PlayerFn)A(G->playerById))(A(G->playerList), id);
}

bool ChoiceCheck(uintptr_t fn, uintptr_t choice, uintptr_t player, int* out) {
    typedef char (*Fn)(uintptr_t, uintptr_t, int*);
    char r = 0;
    __try { r = ((Fn)A(fn))(choice, player, out); } __except (EXCEPTION_EXECUTE_HANDLER) { r = 1; }
    return r != 0;
}

std::wstring ChoiceMissing(uintptr_t e, uintptr_t player) {
    std::wstring m;
    if (!player) return m;
    int have = 0;
    if (!ChoiceCheck(G->choiceCredits, e, player, nullptr))
        m += T(P::NotEnoughCredits);
    if (!ChoiceCheck(G->choiceMissions, e, player, &have)) {
        // Set_Required_Corruption_Missions(type, count): +0x24 type, +0x28 count (Shola: INTIMIDATION, 1)
        int t = Rd<int>(e + 0x24), cnt = Rd<int>(e + 0x28);
        if (t >= 0 && t < 8 && cnt > 0)
            m += T(P::FirstNeedsOperationsOfTheType) + std::wstring(T(kCorruptionNames[t])) + L": " +
                 std::to_wstring(cnt) + T(P::Done) + std::to_wstring(have) + L"; ";
        else
            m += T(P::FirstNeedsOtherCorruptionOperations);
    }
    if (!ChoiceCheck(G->choicePlanet, e, player, nullptr))
        m += T(P::ThePlanetDoesNotFit);
    have = 0;
    if (!ChoiceCheck(G->choiceUnits, e, player, &have)) {
        int need = Rd<int>(e + 0x20), n = Rd<int>(e + 0x18);
        uintptr_t arr = Rd<uintptr_t>(e + 0x10);
        std::wstring units;
        for (int i = 0; i < n && i < 4 && arr; ++i) {
            uintptr_t t = Rd<uintptr_t>(arr + (uintptr_t)i * 8);
            if (t) units += (units.empty() ? L"" : T(P::Or)) + TypeDisplay(t);
        }
        m += T(P::NeedsAtThePlanet) + std::to_wstring(need) + T(P::Companies) + units + T(P::Now) +
             std::to_wstring(have) + L"; ";
    }
    return m;
}
std::vector<CorrChoice> g_corr;

bool CorruptionDialogActive() { return Rd<uint8_t>(A(G->commandBar) + 0x2B58) != 0; }

std::vector<CorrChoice> ReadCorruptionChoices() {
    std::vector<CorrChoice> out;
    uintptr_t cb = A(G->commandBar);
    uintptr_t arr = Rd<uintptr_t>(cb + 0x2B30);
    int n = Rd<int>(cb + 0x2B38);
    if (!arr || n <= 0 || n > 16) return out;
    uintptr_t player = LocalPlayerObject();
    for (int i = 0; i < n; ++i) {
        uintptr_t e = arr + (uintptr_t)i * 0x68;
        CorrChoice c;
        c.type = Rd<int>(e);
        c.credits = Rd<float>(e + 4);
        std::string key;
        ReadStdString(e + 0x48, key);
        if (!key.empty()) GameText(key, c.text);
        c.missing = ChoiceMissing(e, player);
        out.push_back(c);
    }
    return out;
}

std::wstring CorrLine(const CorrChoice& c) {
    std::wstring s = c.type >= 0 && c.type < 8 ? T(kCorruptionNames[c.type]) : T(P::Type) + std::to_wstring(c.type);
    if (c.credits > 0) s += L", " + std::to_wstring((int)c.credits) + T(P::Credits2);
    s += c.missing.empty() ? T(P::Possible) : T(P::NotPossible) + c.missing;
    if (!c.text.empty()) s += L". " + c.text;
    return s;
}

void OpenCorruption() {
    g_corr = ReadCorruptionChoices();
    if (g_corr.empty()) return;
    g_corrOpen = true;
    g_corrIdx = 0;
    uintptr_t cb = A(G->commandBar);
    bool infoOnly = Rd<uint8_t>(cb + 0x2B44) != 0;
    std::wstring planet = g_abilityPlanet;
    Say(T(P::Corruption) + (planet.empty() ? std::wstring() : T(P::OnPlanet2) + planet) + T(P::Options2) +
        std::to_wstring(g_corr.size()) + L". " + CorrLine(g_corr[0]) +
        (infoOnly ? T(P::ViewOnlyEscapeClose) : T(P::ArrowsOptionsEnterChooseEscapeCancel)));
}

void CheckCorruptionDialog() {
    bool active = CorruptionDialogActive();
    if (active && !g_corrOpen) OpenCorruption();
    else if (!active && g_corrOpen) g_corrOpen = false;
}

void CorruptionKey(unsigned vk) {
    int n = (int)g_corr.size();
    switch (vk) {
    case VK_UP: case VK_PRIOR: if (n) { g_corrIdx = (g_corrIdx - 1 + n) % n; Say(CorrLine(g_corr[g_corrIdx])); } break;
    case VK_DOWN: case VK_NEXT: if (n) { g_corrIdx = (g_corrIdx + 1) % n; Say(CorrLine(g_corr[g_corrIdx])); } break;
    case VK_HOME: if (n) Say(CorrLine(g_corr[g_corrIdx])); break;
    case VK_RETURN: {
        if (!n) break;
        int idx = g_corrIdx;
        if (!g_corr[idx].missing.empty()) {
            Say(T(P::NotPossible2) + g_corr[idx].missing + T(P::EscapeClosesTheWindow));
            break;
        }
        std::wstring name = g_corr[idx].type >= 0 && g_corr[idx].type < 8 ? T(kCorruptionNames[g_corr[idx].type]) : T(P::Option);
        typedef void (*SelFn)(uintptr_t, int);
        ((SelFn)A(G->selectCorruption))(A(G->commandBar), idx);
        g_corrOpen = false;
        g_corrPlanet = g_abilityPlanet;
        g_corrTick = GetTickCount();
        LogLine(L"corruption: chose " + std::to_wstring(idx) + L" " + name);
        Say(T(P::Chosen) + name);
        break;
    }
    case VK_ESCAPE: {
        typedef void (*CloseFn)(uintptr_t);
        ((CloseFn)A(G->closeCorruption))(A(G->commandBar));
        g_corrOpen = false;
        Say(T(P::CorruptionCancelled));
        break;
    }
    }
}

// ---- The black market dialog ----------------------------------------------------------------------
// Opened by a unit with a Black_Market_Ability (Tyber Zann, Urai Fen) dropped on a planet whose
// corruption is BLACK_MARKET (Is_Appropriate_For_Target +61AAD0: planet corruption type == 6)
// (Activate_Black_Market_Dialog, release +3C6680, Ghidra 2026-11-29). CommandBar +0x28E8 std::vector
// of 0x10-byte entries (+0 BlackMarketItemClass*, +8 price float, +0xC bool), +0x2908 the unit (non-zero
// while open), +0x2900/+0x2904 ids. Buy: +3CAF30 (CommandBar, index) queues the game's event and
// closes; close: +3D24B0. BlackMarketItemClass (live): +0x08 name, +0xC0 text key, +0xE0 tooltip key.
// Reading and keys NOT yet met live (no black market slot was open in the campaign so far).
bool g_bmOpen = false;
int g_bmIdx = 0;
std::vector<std::wstring> g_bm;

bool BlackMarketActive() { return Rd<uintptr_t>(A(G->commandBar) + 0x2908) != 0; }

std::vector<std::wstring> ReadBlackMarket() {
    std::vector<std::wstring> out;
    uintptr_t cb = A(G->commandBar);
    uintptr_t b = Rd<uintptr_t>(cb + 0x28E8), e = Rd<uintptr_t>(cb + 0x28F0);
    if (!b || e <= b || e - b > 64 * 0x10) return out;
    for (uintptr_t q = b; q < e; q += 0x10) {
        uintptr_t item = Rd<uintptr_t>(q);
        std::wstring name, tip;
        std::string key;
        if (item && ReadStdString(item + 0xC0, key) && !key.empty()) GameText(key, name);
        if (name.empty() && item && ReadStdString(item + 0x08, key)) name = Widen(key.c_str());
        if (item && ReadStdString(item + 0xE0, key) && !key.empty()) GameText(key, tip);
        // +8 is the price (float): Apply_Effect +61A4A0 compares it with the player's credits
        float price = Rd<float>(q + 8);
        std::wstring line = name.empty() ? T(P::Item) : name;
        if (price > 0) line += L", " + std::to_wstring((int)price) + T(P::Credits2);
        if (!tip.empty()) line += L". " + tip;
        out.push_back(line);
    }
    return out;
}

void OpenBlackMarket() {
    g_bm = ReadBlackMarket();
    if (g_bm.empty()) return;
    g_bmOpen = true;
    g_bmIdx = 0;
    LogLine(L"black market: " + std::to_wstring(g_bm.size()) + L" items");
    Say(T(P::BlackMarketItems) + std::to_wstring(g_bm.size()) + L". " + g_bm[0] +
        T(P::ArrowsItemsEnterBuyEscapeClose));
}

void CheckBlackMarket() {
    bool active = BlackMarketActive();
    if (active && !g_bmOpen) OpenBlackMarket();
    else if (!active && g_bmOpen) g_bmOpen = false;
}

void BlackMarketKey(unsigned vk) {
    int n = (int)g_bm.size();
    switch (vk) {
    case VK_UP: case VK_PRIOR: if (n) { g_bmIdx = (g_bmIdx - 1 + n) % n; Say(g_bm[g_bmIdx]); } break;
    case VK_DOWN: case VK_NEXT: if (n) { g_bmIdx = (g_bmIdx + 1) % n; Say(g_bm[g_bmIdx]); } break;
    case VK_HOME: if (n) Say(g_bm[g_bmIdx]); break;
    case VK_RETURN: {
        if (!n) break;
        typedef void (*BuyFn)(uintptr_t, int);
        ((BuyFn)A(G->buyBlackMarket))(A(G->commandBar), g_bmIdx);
        g_bmOpen = false;
        LogLine(L"black market: bought " + std::to_wstring(g_bmIdx));
        Say(T(P::ThePurchaseIsSent));
        break;
    }
    case VK_ESCAPE: {
        typedef void (*CloseFn)(uintptr_t);
        ((CloseFn)A(G->closeBlackMarket))(A(G->commandBar));
        g_bmOpen = false;
        Say(T(P::BlackMarketClosed));
        break;
    }
    }
}

// ---- F4: the army menu on the galactic map --------------------------------------------------------
// Step 1, the own fleets and ground armies: Up/Down, PageUp/PageDown the next planet's, Space marks one (several go together), Enter
// goes on to step 2 with the marked ones (or the current one). Step 2, the target planet: Up/Down,
// Enter sends them (the game's own move event per force; it finds the hyperspace route), Esc or
// Backspace back. Home repeats, F4 or Esc closes; 15 s without a key closes it.
bool g_armyOpen = false;
DWORD g_armyLastKey = 0;
int g_armyStep = 0;
std::vector<Force> g_forces;
int g_forceIdx = 0;
std::vector<int> g_marked;
std::vector<int> g_sending;
std::vector<Planet> g_dest;
int g_destIdx = 0;

bool Marked(int id) { return std::find(g_marked.begin(), g_marked.end(), id) != g_marked.end(); }

std::wstring ArmyLine(const Force& f) { return ForceLine(f) + (Marked(f.id) ? T(P::Marked) : L""); }

std::wstring DestLine(const Planet& p) {
    if (p.id == -1) return p.name;
    return p.name + L", " + OwnerWord(p) + (IsGoalPlanet(p.name) ? T(P::MissionGoal) : L"");
}

void CloseArmies(bool speak) {
    g_armyOpen = false;
    if (speak) Say(T(P::ArmyMenuClosed));
}

void OpenArmies() {
    if (!Galactic()) {
        Say(T(P::TheArmyMenuWorksOnThe));
        return;
    }
    g_forces = ReadForces();
    g_marked.clear();
    if (g_forces.empty()) {
        Say(T(P::YouHaveNoFleetsOrArmies));
        return;
    }
    g_armyOpen = true;
    g_armyStep = 0;
    g_armyLastKey = GetTickCount();
    g_forceIdx = 0;
    for (size_t i = 0; i < g_forces.size(); ++i)
        if (g_forces[i].id == g_forceId) g_forceIdx = (int)i;
    Say(T(P::ArmiesAndFleets) + std::to_wstring(g_forces.size()) + L". " + ArmyLine(g_forces[g_forceIdx]) +
        T(P::SpaceMarkEnterChooseTheTarget));
}

void ArmyMove(int d) {
    if (g_armyStep == 0) {
        int n = (int)g_forces.size();
        if (!n) return;
        g_forceIdx = (g_forceIdx + d + n) % n;
        g_forceId = g_forces[g_forceIdx].id;
        Say(ArmyLine(g_forces[g_forceIdx]));
    } else {
        int n = (int)g_dest.size();
        if (!n) return;
        g_destIdx = (g_destIdx + d + n) % n;
        Say(DestLine(g_dest[g_destIdx]));
    }
}

void ArmyToggleMark() {
    if (g_armyStep != 0 || g_forces.empty()) return;
    int id = g_forces[g_forceIdx].id;
    if (Marked(id)) g_marked.erase(std::find(g_marked.begin(), g_marked.end(), id));
    else g_marked.push_back(id);
    Say(std::wstring(Marked(id) ? T(P::Marked2) : T(P::Unmarked)) + T(P::MarkedInAll) +
        std::to_wstring(g_marked.size()));
}

void ArmyChooseTarget() {
    if (g_forces.empty()) return;
    g_sending = g_marked.empty() ? std::vector<int>{g_forces[g_forceIdx].id} : g_marked;
    std::wstring from;
    for (const Force& f : g_forces)
        if (f.id == g_sending[0]) from = f.planet;
    bool samePlace = true;
    for (int id : g_sending)
        for (const Force& f : g_forces)
            if (f.id == id && f.planet != from) samePlace = false;
    g_dest.clear();
    std::vector<Planet> planets = ReadPlanets();
    for (const Planet& p : planets)
        if (!(samePlace && p.name == from)) g_dest.push_back(p);
    // goal planets first (named by an objective or the story summary), then enemy, neutral, own
    auto rank = [](const Planet& p) {
        int r = p.rel == "enemy" ? 0 : p.rel == "other" ? 1 : 2;
        return IsGoalPlanet(p.name) && p.rel != "own" ? -1 : r;
    };
    std::stable_sort(g_dest.begin(), g_dest.end(), [&](const Planet& a, const Planet& b) { return rank(a) < rank(b); });
    // Fleets all over one enemy planet: first choice is the invasion (the game's Invade per fleet,
    // as the campaign scripts land an army fleet).
    bool allFleets = samePlace;
    for (int id : g_sending)
        for (const Force& f : g_forces)
            if (f.id == id && (!f.fleet || f.planet.empty())) allFleets = false;
    if (allFleets)
        for (const Planet& p : planets)
            if (p.name == from && p.rel == "enemy") {
                Planet inv = p;
                inv.id = -1;
                inv.name = T(P::InvasionLandTroopsOn) + p.name;
                g_dest.insert(g_dest.begin(), inv);
            }
    if (g_dest.empty()) {
        Say(T(P::NowhereToFly));
        return;
    }
    g_armyStep = 1;
    g_destIdx = 0;
    Say(T(P::WhereToSendForces) + std::to_wstring(g_sending.size()) + L". " + DestLine(g_dest[0]) +
        T(P::EnterSendEscapeBack));
}

// After the orders: a force that left its planet is no longer listed there (in hyperspace a fleet's
// parent is not the planet; a ground army boards a new transport fleet).
struct MoveCheck {
    std::vector<std::pair<int, std::wstring>> sent;
    std::wstring target;
    double t0;
};

DWORD WINAPI MoveCheckThread(LPVOID p) {
    MoveCheck* v = (MoveCheck*)p;
    if (!WaitGameTime(v->t0, 1.5, 8000)) {
        Say(T(P::TheGameIsPausedTheForces));
        delete v;
        return 0;
    }
    RunOnGameThread([v] {
        std::vector<Force> now = ReadForces();
        int left = 0;
        std::wstring stayed;
        for (auto& s : v->sent) {
            bool still = false;
            for (const Force& f : now) still |= f.id == s.first && f.planet == s.second;
            if (still) stayed += (stayed.empty() ? L"" : L", ") + s.second;
            else ++left;
        }
        LogLine(L"armies: " + std::to_wstring(left) + L" of " + std::to_wstring(v->sent.size()) + L" left for " +
                v->target);
        if (left == (int)v->sent.size()) Say(T(P::OnTheWayToPlanet) + v->target);
        else if (left == 0) Say(T(P::TheGameDidNotSendThe) + v->target + T(P::MaybeThereIsNoRoute));
        else
            Say(T(P::OnTheWay) + std::to_wstring(left) + T(P::Of) + std::to_wstring(v->sent.size()) +
                T(P::StayedAtPlanets) + stayed);
    }, 10000);
    delete v;
    return 0;
}

void ArmySend() {
    if (g_armyStep != 1 || g_dest.empty()) return;
    const Planet target = g_dest[g_destIdx];
    MoveCheck* v = new MoveCheck{{}, target.name, GameTime()};
    for (int id : g_sending)
        for (const Force& f : g_forces)
            if (f.id == id) v->sent.push_back({id, f.planet});
    CloseArmies(false);
    if (target.id == -1) {
        int n = LuaSendForces(g_sending, 0, true);
        delete v;
        Say(n > 0 ? T(P::InvasionTheTroopsAreLanding) : T(P::TheGameDidNotStartThe));
        return;
    }
    int n = LuaSendForces(g_sending, target.id, false);
    if (n <= 0) {
        delete v;
        Say(T(P::TheOrderFailed));
        return;
    }
    Say(T(P::SendingToPlanet) + target.name + T(P::Forces) + std::to_wstring(v->sent.size()));
    HANDLE t = CreateThread(nullptr, 0, MoveCheckThread, v, 0, nullptr);
    if (t) CloseHandle(t);
    else delete v;
}

// End on a force: its units use their planet ability where they stand (a Defiler's "spread
// corruption", sabotage ...), as if dragged onto the planet's ability slot.
void ArmyAbility() {
    if (g_armyStep != 0 || g_forces.empty()) return;
    const Force f = g_forces[g_forceIdx];
    std::vector<AbilityUnit> us = AbilityUnits(f.id);
    if (us.empty()) {
        Say(T(P::ThisForceHasNoAbilityTo) + f.planet);
        return;
    }
    int r = UsePlanetAbility(us[0]);
    if (r == 1) {
        g_abilityPlanet = us[0].planetName;
        CloseArmies(false);
        Say(T(P::Ability) + us[0].name + T(P::AtPlanet) + us[0].planetName +
            T(P::IfTheGameOffersAChoice));
    } else {
        Say(r == 0 ? T(P::TheGameDoesNotAllowThis) : T(P::CouldNotUseTheAbility));
    }
}

void ArmyKey(unsigned vk, LPARAM lp) {
    switch (vk) {
    case VK_UP: ArmyMove(-1); break;
    case VK_DOWN: ArmyMove(1); break;
    case VK_PRIOR: case VK_NEXT:  // forces: the first force at the next / previous planet
        if (g_armyStep == 0 && !g_forces.empty()) {
            int n = (int)g_forces.size(), d = vk == VK_NEXT ? 1 : -1, i = g_forceIdx;
            std::wstring here = g_forces[i].planet;
            for (int k = 0; k < n && g_forces[i].planet == here; ++k) i = (i + d + n) % n;
            if (d < 0) {  // to the first force of that planet
                std::wstring there = g_forces[i].planet;
                while (g_forces[(i - 1 + n) % n].planet == there && (i - 1 + n) % n != g_forceIdx) i = (i - 1 + n) % n;
            }
            g_forceIdx = i;
            g_forceId = g_forces[i].id;
            Say(ArmyLine(g_forces[i]));
        } else {
            ArmyMove(vk == VK_NEXT ? 1 : -1);
        }
        break;
    case VK_SPACE: if (!(lp & (1 << 30))) ArmyToggleMark(); break;
    case VK_END: if (!(lp & (1 << 30))) ArmyAbility(); break;
    case VK_HOME:
        if (g_armyStep == 0 && !g_forces.empty()) Say(ArmyLine(g_forces[g_forceIdx]));
        else if (g_armyStep == 1 && !g_dest.empty()) Say(DestLine(g_dest[g_destIdx]));
        break;
    case VK_RETURN:
        if (lp & (1 << 30)) break;
        if (g_armyStep == 0) ArmyChooseTarget();
        else ArmySend();
        break;
    case VK_ESCAPE:
    case VK_BACK:
        if (g_armyStep == 1) {
            g_armyStep = 0;
            if (!g_forces.empty()) Say(T(P::Back) + ArmyLine(g_forces[g_forceIdx]));
        } else {
            CloseArmies(true);
        }
        break;
    case VK_F4: CloseArmies(true); break;
    }
}

}  // namespace

bool GalaxyHandleKey(UINT msg, WPARAM vk, LPARAM lp) {
    if (msg != WM_KEYDOWN && msg != WM_KEYUP) return false;
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0, alt = GetKeyState(VK_MENU) < 0;
    if (alt) return false;
    if (Galactic() && (g_bmOpen || BlackMarketActive())) {
        if (vk == VK_UP || vk == VK_DOWN || vk == VK_PRIOR || vk == VK_NEXT || vk == VK_RETURN || vk == VK_HOME ||
            vk == VK_ESCAPE) {
            if (msg == WM_KEYDOWN && !(lp & (1 << 30))) {
                if (!g_bmOpen) OpenBlackMarket();
                else BlackMarketKey((unsigned)vk);
            }
            return true;
        }
    }
    if (Galactic() && (g_corrOpen || CorruptionDialogActive())) {
        if (vk == VK_UP || vk == VK_DOWN || vk == VK_PRIOR || vk == VK_NEXT || vk == VK_RETURN || vk == VK_HOME ||
            vk == VK_ESCAPE) {
            if (msg == WM_KEYDOWN && !(lp & (1 << 30))) {
                if (!g_corrOpen) OpenCorruption();
                else CorruptionKey((unsigned)vk);
            }
            return true;
        }
    }
    if (g_buildOpen && GetTickCount() - g_buildLastKey > 30000) {  // idle: give the keys back
        CloseBuild(false);
        Say(T(P::BuildMenuClosed3));
    }
    if (g_buildOpen) {
        if (msg == WM_KEYDOWN) g_buildLastKey = GetTickCount();
        if (vk != VK_UP && vk != VK_DOWN && vk != VK_NEXT && vk != VK_PRIOR && vk != VK_RETURN && vk != VK_HOME &&
            vk != VK_END && vk != VK_ESCAPE && vk != VK_F2)
            return false;
        if (msg == WM_KEYUP) return true;
        switch (vk) {
        case VK_UP: case VK_PRIOR: MoveItem(-1); break;
        case VK_DOWN: case VK_NEXT: MoveItem(1); break;
        case VK_HOME: if (!g_items.empty()) Say(ItemLine(g_items[g_itemIndex])); break;
        case VK_END: if (!g_items.empty() && !(lp & (1 << 30))) Say(UnitInfo(g_items[g_itemIndex].type)); break;
        case VK_RETURN: if (!(lp & (1 << 30))) OrderItem(); break;
        case VK_ESCAPE: case VK_F2: CloseBuild(true); break;
        }
        return true;
    }
    if (!g_armyOpen && g_battlePending && (vk == VK_RETURN || (vk == VK_HOME && !ctrl && !shift))) {
        if (msg == WM_KEYDOWN && !(lp & (1 << 30))) {
            if (vk == VK_HOME) SayBattlePrompt();
            else FightBattle(shift);
        }
        return true;
    }
    if (vk == VK_F2 && !ctrl && !shift) {
        if (msg == WM_KEYDOWN && !(lp & (1 << 30))) OpenBuild();
        return true;
    }
    if (g_armyOpen && GetTickCount() - g_armyLastKey > 15000) {  // idle: give the keys back
        CloseArmies(false);
        Say(T(P::ArmyMenuClosed));
    }
    if (g_armyOpen) {
        if (vk != VK_UP && vk != VK_DOWN && vk != VK_NEXT && vk != VK_PRIOR && vk != VK_RETURN && vk != VK_HOME &&
            vk != VK_ESCAPE && vk != VK_F4 && vk != VK_SPACE && vk != VK_BACK && vk != VK_END)
            return false;
        if (msg == WM_KEYDOWN) {
            g_armyLastKey = GetTickCount();
            ArmyKey((unsigned)vk, lp);
        }
        return true;
    }
    if (vk == VK_F4 && !ctrl && !shift) {
        if (msg == WM_KEYDOWN && !(lp & (1 << 30))) OpenArmies();
        return true;
    }
    if (vk != VK_NEXT && vk != VK_PRIOR && vk != VK_HOME && vk != VK_END) return false;
    if (!Galactic()) return false;
    if (msg == WM_KEYUP) return true;
    switch (vk) {
    case VK_NEXT: ctrl ? StepPlanetCat(1) : StepPlanet(1); break;
    case VK_PRIOR: ctrl ? StepPlanetCat(-1) : StepPlanet(-1); break;
    case VK_HOME: PlanetDetails(false); break;
    case VK_END: ctrl ? SendForceToSelectedPlanet() : PlanetDetails(true); break;
    }
    return true;
}

std::wstring GalaxyText() {
    std::wstring out;
    RunOnGameThread([&] {
        out = Galactic() ? L"galactic\n" : L"not galactic\n";
        for (const Planet& p : ReadPlanets())
            out += L"  " + std::to_wstring(p.id) + L" " + p.name + L" [" + Widen(p.owner.c_str()) + L" " +
                   Widen(p.rel.c_str()) + L"]\n";
        if (Galactic())
            for (const Force& f : ReadForces()) out += L"  force " + std::to_wstring(f.id) + L" " + ForceLine(f) + L"\n";
        uintptr_t sel = Galactic() ? Rd<uintptr_t>(CB() + 0x2150) : 0;  // in a battle that field is not a planet
        if (sel) {
            out += L"selected " + TypeDisplay(Rd<uintptr_t>(sel + 0x298)) + L", buildable:\n";
            for (const BuildItem& it : Buildable(sel)) out += L"  " + std::to_wstring(it.index) + L" " + ItemLine(it) + L"\n";
        }
        if (!Galactic()) {  // a battle: the tactical list of the scanner's object, with the reasons
            uintptr_t obj = ScannerCurrentPointer();
            if (obj) {
                out += L"scanner object " + TypeDisplay(Rd<uintptr_t>(obj + 0x298)) + L", tactical:\n";
                for (const BuildItem& it : BuildableTactical(obj)) out += L"  " + ItemLine(it) + L"\n";
            }
        }
    }, 15000);
    return out;
}

bool GalaxyKey(unsigned vk, bool ctrl, bool shift) {
    // dev server: fake the modifiers by sending them as key states is not possible; call directly
    if (g_buildOpen || g_armyOpen || g_corrOpen || CorruptionDialogActive() || vk == VK_F2 || vk == VK_F4)
        return GalaxyHandleKey(WM_KEYDOWN, vk, 1);
    if (!Galactic()) return false;
    switch (vk) {
    case VK_NEXT: ctrl ? StepPlanetCat(1) : StepPlanet(1); return true;
    case VK_PRIOR: ctrl ? StepPlanetCat(-1) : StepPlanet(-1); return true;
    case VK_HOME: PlanetDetails(false); return true;
    case VK_END: ctrl ? SendForceToSelectedPlanet() : PlanetDetails(true); return true;
    }
    (void)shift;
    return false;
}

// ---- orders by event ----------------------------------------------------------------------------

// The game's "move this object to that object" order, as dragging a fleet onto a planet sends it
// (GamePlayUIClass::Move_Specific_Object, release +3BF20): MoveObjectToObjectEventClass, 0x50
// bytes from the game's operator new +769C58, constructor +3AF290, Init +3AF450 (object id at
// +0x48, target id at +0x4C), then OutgoingEventQueue +B2ED18 .Add +3B01F0. Game thread.
bool SendMoveObjectToObject(int objectId, int targetId) {
    typedef uintptr_t (*NewFn)(size_t);
    typedef uintptr_t (*CtorFn)(uintptr_t);
    typedef void (*InitFn)(uintptr_t, int, int);
    typedef bool (*AddFn)(uintptr_t, uintptr_t);
    uintptr_t mem = ((NewFn)A(G->gameNew))(0x50);
    if (!mem) return false;
    uintptr_t ev = ((CtorFn)A(G->moveObjEventCtor))(mem);
    ((InitFn)A(G->moveObjEventInit))(ev, objectId, targetId);
    ((AddFn)A(G->outgoingQueueAdd))(A(G->outgoingQueue), ev);
    LogLine(L"order: move object " + std::to_wstring(objectId) + L" to " + std::to_wstring(targetId));
    return true;
}

void GalaxyPumpMoves() {
    if (Galactic()) {
        CheckCorruptionDialog();
        CheckBlackMarket();
    }
    PumpMovesNow();
    CheckPendingBattle();
}

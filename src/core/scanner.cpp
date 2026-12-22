// Object scanner for tactical battles (land and space), through the game's own Lua:
// Find_All_Objects_Of_Type(category), Get_Position().Get_XYZ(), Get_Owner(), Get_Health(), and
// the core's native('typetext') for display names. Keys (only when no menu dialog took them):
//   PageDown / PageUp            next / previous object of the category, nearest first
//   Ctrl+PageDown / Ctrl+PageUp  next / previous category (enemies, own, others, all)
//   Home                         the current object again (fresh distance)
//   End                          details: health, shields, owner, position
//   Shift+Home                   the current own object becomes the reference point
//   Ctrl+Home                    camera to the current object; an own object is also selected
//   Ctrl+End                     the selected units attack this very enemy, or go to the object
//   Delete                       the selected units attack-move to it (fight on the way); both
//                                orders end with the units guarding their spot (ScannerWatchTick)
// Distances are in game units from the reference unit; directions take +Y as north (HYPOTHESIS).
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
#include "scanner.h"
#include "../memory.h"
#include "orders.h"
#include "../log.h"

namespace {

struct Obj {
    long long id = 0;
    std::string name, owner, rel, cat;  // cat: the combat category, "Point" (reinforcement) or "Pad"
    std::wstring display, occupant;     // occupant: what stands on a build pad
    double x = 0, y = 0, z = 0, health = 1, shield = 0;
    bool goal = false;  // the game highlights it for the player, or an open objective names it
};

// One row per object without a parent (squadrons stand for their fighters):
// id, type name, display name, owner, own/enemy/other, x, y, z, health, shield, category.
const char kScanLua[] = R"LUA(
local me = Find_Player('local')
local cats = {'SpaceHero','LandHero','NonCombatHero','Capital','Frigate','Corvette','Bomber','Fighter','Transport',
              'Super','Infantry','Vehicle','Air','Structure','Wall'}
local seen = {}
local rows = {}
local owners = {}
-- Build pads, land and space (XML 2026-11-29): Rebel_Build_Pad, Skirmish_Build_Pad_Defense,
-- E_Ground_Barracks_Build_Pad, Bunker_Pad, Skirmish_Outpost_Pad, Mineral_Extractor_Pad,
-- Defense_Satellite_Laser_Pad. Skirmish_Rebel_Star_Base_1 (the station) and
-- Skirmish_Ground_Mining_Facility_R are structures, not pads.
local function isPad(tn) return string.find(tn, '_PAD$') or string.find(tn, '_PAD_') end
-- Remake 5.0 (2026-11-30, GM_Skirmish/Army_Building/Battle_Structures.xml): the hero and unit
-- recruitment zones of its Battle, Arena and Free maps carry CategoryMask Wall "to prevent AI
-- charging" and are hidden from the radar. From the Wall category only those are listed.
local function keepWall(tn) return string.find(tn, 'RECRUITMENT') ~= nil end
for _, c in ipairs(cats) do
  local list = Find_All_Objects_Of_Type(c)
  if list then
    for i = 1, table.getn(list) do
      local o = list[i]
      local id = o.Get_Object_ID()
      local t = o.Get_Type()
      -- an object can have no type for a moment (story scenes, 2026-11-29)
      local tn = t and t.Get_Name() or 'DUMMY_NO_TYPE'
      -- A structure stands on its build pad: the pad is its parent and carries the same display
      -- name, but only the structure can be selected. Show the structure, hide occupied pads.
      local par = o.Get_Parent_Object()
      local pt = par and par.Get_Type()
      local onPad = pt and isPad(pt.Get_Name())
      if not seen[id] and (c ~= 'Wall' or keepWall(tn)) and (not par or onPad) and not isPad(tn) and not string.find(tn, '^DUMMY') and
         not string.find(tn, '^PROJ_') and not string.find(tn, 'HARDPOINT') then
        seen[id] = true
        local owner = o.Get_Owner()
        local rel = 'other'
        if me and owner == me then rel = 'own' elseif me and owner.Is_Enemy(me) then rel = 'enemy' end
        local x, y, z = o.Get_Position().Get_XYZ()
        local cat = c
        if string.find(tn, '_STAR_BASE') then cat = 'Structure' end  -- the game files it as Capital
        if c == 'Wall' then cat = 'Structure' end
        local h = o.Get_Health() or 1
        local s = 0
        if o.Get_Shield then s = o.Get_Shield() or 0 end
        table.insert(rows, id .. '\t' .. t.Get_Name() .. '\t' .. native('typetext', t) .. '\t' ..
          owner.Get_Faction_Name() .. '\t' .. rel .. '\t' .. x .. '\t' .. y .. '\t' .. z .. '\t' .. h .. '\t' .. s ..
          '\t' .. cat)
        owners[owner.Get_Faction_Name()] = owner
      end
    end
  end
end
-- Points: reinforcement points and build pads (pads of space maps carry the Structure category,
-- land pads none); space stations, when no combat category listed them, as structures.
local n = Find_Player('Neutral')
if n then owners['NEUTRAL'] = n end
if me then owners['LOCAL'] = me end
for _, p in pairs(owners) do
  local list = Find_All_Objects_Of_Type(p)
  for i = 1, table.getn(list) do
    local o = list[i]
    local id = o.Get_Object_ID()
    local t = o.Get_Type()
    local tn = t and t.Get_Name() or 'DUMMY_NO_TYPE'
    local pad = isPad(tn)
    local station = string.find(tn, '_STAR_BASE')
    if not seen[id] and (string.find(tn, 'REINFORCEMENT_POINT') or pad or station) then
      seen[id] = true
      local owner = o.Get_Owner()
      local rel = 'other'
      if me and owner == me then rel = 'own' elseif me and owner.Is_Enemy(me) then rel = 'enemy' end
      local x, y, z = o.Get_Position().Get_XYZ()
      local occ = ''
      if pad then
        local ok, c = pcall(o.Get_Build_Pad_Contents)
        if ok and c then occ = native('typetext', c.Get_Type()) if occ == '' then occ = c.Get_Type().Get_Name() end end
      end
      -- A built pad leaves the list (the player, 2026-11-29): its structure is listed itself, as the
      -- pad's child; the pad comes back empty when the structure is destroyed.
      local h, s = 1, 0
      if station then
        h = o.Get_Health() or 1
        if o.Get_Shield then s = o.Get_Shield() or 0 end
      end
      if not (pad and occ ~= '') then
        table.insert(rows, id .. '\t' .. tn .. '\t' .. native('typetext', t) .. '\t' .. owner.Get_Faction_Name() ..
          '\t' .. rel .. '\t' .. x .. '\t' .. y .. '\t' .. z .. '\t' .. h .. '\t' .. s .. '\t' ..
          (pad and 'Pad' or station and 'Structure' or 'Point') .. '\t' .. occ)
      end
    end
  end
end
return table.concat(rows, '\n')
)LUA";

const P kCategoryNames[] = {P::Enemies, P::Own2, P::Others, P::Points, P::Goals3, P::All};
enum Category { kEnemies, kOwn, kOthers, kPoints, kGoals, kAll, kCategoryCount };
int g_category = 0;  // kEnemies
bool g_category_is_points() { return g_category == kPoints; }

// Subcategories (Shift+PageDown / Shift+PageUp), per category; empty ones are skipped.
const P kUnitSubs[] = {P::All, P::Heroes, P::Infantry, P::Vehicles, P::Ships, P::Fighters, P::Buildings};
const P kPointSubs[] = {P::AllPoints, P::FreeToBuildOn, P::NeutralPads, P::ReinforcementPoints,
                               P::EnemyPads};
int g_sub = 0;
int SubCount() { return g_category_is_points() ? 5 : 7; }

std::vector<Obj> g_list;   // the current category, sorted by distance
int g_index = -1;
long long g_currentId = 0;
long long g_anchorId = 0;  // the reference unit (own)
Obj g_anchor;
bool g_haveAnchor = false;

std::vector<std::string> SplitStr(const std::string& s, char sep) {
    std::vector<std::string> out;
    size_t p = 0;
    for (;;) {
        size_t e = s.find(sep, p);
        out.push_back(s.substr(p, e == std::string::npos ? std::string::npos : e - p));
        if (e == std::string::npos) break;
        p = e + 1;
    }
    return out;
}

std::wstring Humanize(const std::string& name) {
    std::wstring w;
    bool start = true;
    for (char c : name) {
        if (c == '_') {
            w += L' ';
            start = true;
            continue;
        }
        w += start ? (wchar_t)toupper((unsigned char)c) : (wchar_t)tolower((unsigned char)c);
        start = false;
    }
    return w;
}

// Game thread. Reads every object; false if no battle Lua state is there.
// Mission goals, as a sighted player sees them: the objects the story script highlights
// (Highlight(true) puts a neutral Object_Highlight / Object_Highlight_Small marker on the object:
// debug GameObjectClass::Highlight; live 2026-11-29, Zann mission 1: markers on Door Controls and
// on the landing Millennium Falcon, the goal "Get Tyber Zann to the Millennium Falcon"), and the
// objects an open objective names. The highlighted object may be absent from the combat lists
// (MILLENNIUM_FALCON_LANDING): its row is added here.
const char kGoalLua[] = R"LUA(
local me = Find_Player('local')
local players = {me}
for _, n in ipairs({'Neutral', 'Hostile', 'Empire', 'Rebel', 'Underworld', 'Pirates', 'Hutts'}) do
  local ok, p = pcall(Find_Player, n)
  if ok and p and p ~= me then table.insert(players, p) end
end
local rows = {}
local marks = {}
for _, n in ipairs({'Object_Highlight', 'Object_Highlight_Small'}) do
  local l = Find_All_Objects_Of_Type(n)
  if l then for i = 1, table.getn(l) do table.insert(marks, l[i]) end end
end
if table.getn(marks) == 0 then
  -- nothing highlighted: the story's invisible trigger zones are where the script waits for us
  -- (Mandalore piracy, 2026-11-29: four zones, the station appears later)
  local z = Find_All_Objects_Of_Type('STORY_TRIGGER_ZONE') or {}
  local mine = Find_All_Objects_Of_Type(me) or {}
  for i = 1, table.getn(z) do
    local x, y, zz = z[i].Get_Position().Get_XYZ()
    -- a zone our units already stand in is done: the next one is the target
    local reached = false
    for j = 1, table.getn(mine) do
      local o = mine[j]
      if o.Get_Type() and not o.Get_Parent_Object() then
        local a, b = o.Get_Position().Get_XYZ()
        if (a - x) * (a - x) + (b - y) * (b - y) < 160000 then reached = true break end
      end
    end
    if not reached then table.insert(rows, z[i].Get_Object_ID() .. '\tSTORY_TRIGGER_ZONE\t\t' .. z[i].Get_Owner().Get_Faction_Name() ..
      '\tother\t' .. x .. '\t' .. y .. '\t' .. zz .. '\t1\t0\tZone') end
  end
  return table.concat(rows, '\n')
end
for _, m in ipairs(marks) do
  local mx, my = m.Get_Position().Get_XYZ()
  local best, bd = nil, nil
  for _, p in ipairs(players) do
    local l = Find_All_Objects_Of_Type(p)
    for i = 1, table.getn(l) do
      local o = l[i]
      local ty = o.Get_Type()
      local tn = ty and ty.Get_Name() or 'DUMMY_NO_TYPE'
      if not string.find(tn, '^DUMMY') and not string.find(tn, '^OBJECT_HIGHLIGHT') and not string.find(tn, 'HARDPOINT') then
        local x, y = o.Get_Position().Get_XYZ()
        local d = (x - mx) * (x - mx) + (y - my) * (y - my)
        if d < 22500 and (not bd or d < bd) then best, bd = o, d end
      end
    end
  end
  if best then
    local owner = best.Get_Owner()
    local rel = 'other'
    if owner == me then rel = 'own' elseif owner.Is_Enemy(me) then rel = 'enemy' end
    local x, y, z = best.Get_Position().Get_XYZ()
    table.insert(rows, best.Get_Object_ID() .. '\t' .. best.Get_Type().Get_Name() .. '\t' ..
      native('typetext', best.Get_Type()) .. '\t' .. owner.Get_Faction_Name() .. '\t' .. rel .. '\t' .. x .. '\t' ..
      y .. '\t' .. z .. '\t' .. (best.Get_Health() or 1) .. '\t0\tGoal')
  end
end
return table.concat(rows, '\n')
)LUA";

std::wstring Lower(std::wstring s) {
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}

void AddGoals(void* L, std::vector<Obj>& out) {
    std::string text;
    if (LuaRunIn(L, kGoalLua, text) && !text.empty() && text != "(no value)" && text.rfind("error", 0) != 0) {
        for (const std::string& row : SplitStr(text, '\n')) {
            std::vector<std::string> f = SplitStr(row, '\t');
            if (f.size() < 11) continue;
            long long id = _atoi64(f[0].c_str());
            bool found = false;
            for (Obj& o : out)
                if (o.id == id) o.goal = found = true;
            if (found) continue;
            Obj o;
            o.id = id;
            o.name = f[1];
            o.display = f[2].empty() ? Humanize(f[1]) : Widen(f[2].c_str());
            // A highlighted scripting zone (STORY_TRIGGER_ZONE, invisible) is a place to reach.
            if (f[1].find("TRIGGER_ZONE") != std::string::npos || f[1].find("MARKER") != std::string::npos)
                o.display = f[10] == "Zone" ? T(P::HiddenStoryPoint) : T(P::ObjectivePoint);
            o.owner = f[3];
            o.rel = f[4];
            o.x = atof(f[5].c_str());
            o.y = atof(f[6].c_str());
            o.z = atof(f[7].c_str());
            o.health = atof(f[8].c_str());
            o.cat = "Goal";
            o.goal = true;
            out.push_back(o);
        }
    }
    std::vector<std::wstring> goals = OpenObjectiveTexts();
    for (std::wstring& g : goals) g = Lower(g);
    // An objective that names a station or a base: the enemy's stations and bases are goals, whatever
    // their own name (Mandalore 2026-11-29: "attacking the Space Station" = "Pirate Asteroid Base").
    bool wantsBase = false;
    for (const std::wstring& g : goals)
        if (g.find(L"station") != std::wstring::npos || g.find(L" base") != std::wstring::npos ||
            g.find(L"станци") != std::wstring::npos || g.find(L"баз") != std::wstring::npos)
            wantsBase = true;
    for (Obj& o : out) {
        if (o.goal || o.display.size() < 4) continue;
        std::wstring d = Lower(o.display);
        for (const std::wstring& g : goals)
            if (g.find(d) != std::wstring::npos) o.goal = true;
        if (wantsBase && o.rel == "enemy" &&
            (d.find(L"station") != std::wstring::npos || d.find(L" base") != std::wstring::npos ||
             d.find(L"станци") != std::wstring::npos || d.find(L"баз") != std::wstring::npos))
            o.goal = true;
    }
}

bool ReadObjects(std::vector<Obj>& out, std::string& mode) {
    out.clear();
    void* L = LuaGameState(mode);
    if (!L || (mode != "Land" && mode != "Space")) return false;
    std::string text;
    if (!LuaRunIn(L, kScanLua, text)) {
        LogLine(L"scanner: Lua failed: " + Widen(text.c_str()));
        return false;
    }
    if (text.rfind("error", 0) == 0 || text.rfind("compile", 0) == 0) {
        LogLine(L"scanner: " + Widen(text.c_str()));
        return false;
    }
    if (text == "(no value)" || text.empty()) return true;
    for (const std::string& row : SplitStr(text, '\n')) {
        std::vector<std::string> f = SplitStr(row, '\t');
        if (f.size() < 11) continue;
        Obj o;
        o.id = _atoi64(f[0].c_str());
        o.name = f[1];
        o.display = f[2].empty() ? Humanize(f[1]) : Widen(f[2].c_str());
        o.owner = f[3];
        o.rel = f[4];
        o.x = atof(f[5].c_str());
        o.y = atof(f[6].c_str());
        o.z = atof(f[7].c_str());
        o.health = atof(f[8].c_str());
        o.shield = atof(f[9].c_str());
        o.cat = f[10];
        if (f.size() > 11) o.occupant = Widen(f[11].c_str());
        out.push_back(o);
    }
    AddGoals(L, out);
    return true;
}

bool InSub(const Obj& o, int sub) {
    if (sub == 0) return true;
    if (g_category_is_points()) {
        bool pad = o.cat == "Pad";
        switch (sub) {
        case 1: return pad && o.rel == "own" && o.occupant.empty();
        case 2: return pad && o.rel == "other" && o.occupant.empty();
        case 3: return o.cat == "Point";
        case 4: return pad && (!o.occupant.empty() || o.rel == "enemy");
        }
        return true;
    }
    const std::string& c = o.cat;
    switch (sub) {
    case 1: return c == "SpaceHero" || c == "LandHero" || c == "NonCombatHero";
    case 2: return c == "Infantry";
    case 3: return c == "Vehicle" || c == "Air";
    case 4: return c == "Capital" || c == "Frigate" || c == "Corvette" || c == "Transport" || c == "Super";
    case 5: return c == "Fighter" || c == "Bomber";
    case 6: return c == "Structure";
    }
    return true;
}

bool InCategory(const Obj& o, int c) {
    if (c == kGoals) return o.goal;
    if (o.cat == "Point" || o.cat == "Pad") return c == kPoints || c == kAll;  // reinforcement points, build pads
    if (c == kPoints) return false;
    switch (c) {
    case kEnemies: return o.rel == "enemy";
    case kOwn: return o.rel == "own";
    case kOthers: return o.rel == "other";
    default: return true;
    }
}

// The reference point: the chosen anchor if it still lives, else the first own hero or capital
// ship, else any own object, else the first object.
void ChooseAnchor(const std::vector<Obj>& all) {
    g_haveAnchor = false;
    for (const Obj& o : all)
        if (o.id == g_anchorId) {
            g_anchor = o;
            g_haveAnchor = true;
            return;
        }
    const char* prefer[] = {"SpaceHero", "LandHero", "Capital", "Frigate", "Vehicle", "Infantry", nullptr};
    for (int p = 0; prefer[p] && !g_haveAnchor; ++p)
        for (const Obj& o : all)
            if (o.rel == "own" && o.cat == prefer[p]) {
                g_anchor = o;
                g_haveAnchor = true;
                break;
            }
    for (const Obj& o : all)
        if (!g_haveAnchor && o.rel == "own") {
            g_anchor = o;
            g_haveAnchor = true;
        }
    if (!g_haveAnchor && !all.empty()) {
        g_anchor = all[0];
        g_haveAnchor = true;
    }
}

double Dist(const Obj& o) {
    if (!g_haveAnchor) return 0;
    return std::sqrt((o.x - g_anchor.x) * (o.x - g_anchor.x) + (o.y - g_anchor.y) * (o.y - g_anchor.y));
}

std::wstring Direction(const Obj& o) {
    double dx = o.x - g_anchor.x, dy = o.y - g_anchor.y;
    if (std::fabs(dx) < 1 && std::fabs(dy) < 1) return T(P::Here);
    const wchar_t* names[] = {T(P::East), T(P::NorthEast), T(P::North), T(P::NorthWest),
                                     T(P::West), T(P::SouthWest), T(P::South), T(P::SouthEast)};
    double a = std::atan2(dy, dx);
    int k = (int)std::lround(a / (3.14159265358979 / 4));
    return names[(k % 8 + 8) % 8];
}

std::wstring RelWord(const Obj& o) {
    if (o.rel == "enemy") return T(P::Enemy3);
    if (o.rel == "own") return T(P::Own3);
    return T(P::Neutral2);
}

// Game thread: rebuilds g_list for the category, keeping the current object if it still exists.
bool Rebuild(std::wstring& err) {
    std::vector<Obj> all;
    std::string mode;
    if (!ReadObjects(all, mode)) {
        err = mode == "Galactic" ? T(P::TheScannerWorksInABattle)
                                 : T(P::ScannerNoBattle);
        return false;
    }
    ChooseAnchor(all);
    g_list.clear();
    for (const Obj& o : all)
        if (InCategory(o, g_category) && InSub(o, g_sub) && !(g_haveAnchor && o.id == g_anchor.id && g_category != kOwn))
            g_list.push_back(o);
    std::stable_sort(g_list.begin(), g_list.end(), [](const Obj& a, const Obj& b) { return Dist(a) < Dist(b); });
    g_index = -1;
    for (size_t i = 0; i < g_list.size(); ++i)
        if (g_list[i].id == g_currentId) g_index = (int)i;
    return true;
}

std::wstring Line(const Obj& o) {
    std::wstring s = o.display;
    if (o.cat == "Pad") {
        if (!o.occupant.empty()) s += T(P::Taken) + o.occupant;
        else if (o.rel == "own") s += T(P::FreeToBuildOn2);
        else if (o.rel == "enemy") s += T(P::HeldByTheEnemy);
        else s += T(P::NeutralTakeItBringYourUnits);
    } else if (o.cat == "Point")
        s += o.rel == "own" ? T(P::Ours) : o.rel == "enemy" ? T(P::HeldByTheEnemy) : T(P::FreeTakeItWithTroops);
    else if (g_category == kAll || g_category == kOthers)
        s += L", " + RelWord(o);
    if (g_haveAnchor && o.id == g_anchor.id) return s + T(P::ReferenceUnit);
    // Ground super weapons of a space map (Ground_Ion_Cannon, Ground_Empire_Hypervelocity_Gun) stand on
    // the planet below the battle, z = -4400 (read live 2026-11-29): no ship reaches them.
    if (o.z < -2000) return s + T(P::OnThePlanetOutOfReach);
    s += L", " + std::to_wstring((long long)std::lround(Dist(o))) + L", " + Direction(o);
    return s;
}

void SayCurrent() {
    if (g_index < 0 || g_index >= (int)g_list.size()) {
        Say(T(P::NoObject));
        return;
    }
    Say(Line(g_list[g_index]));
}

void Step(int dir) {
    std::wstring err;
    if (!Rebuild(err)) {
        Say(err);
        return;
    }
    if (g_list.empty()) {
        if (g_category == kGoals)
            Say(T(P::GoalsNoneVisibleRightBracketRead));
        else
            Say(std::wstring(T(kCategoryNames[g_category])) + T(P::Empty2));
        return;
    }
    int n = (int)g_list.size();
    if (g_index < 0) g_index = dir > 0 ? 0 : n - 1;
    else g_index = (g_index + dir + n) % n;
    g_currentId = g_list[g_index].id;
    SayCurrent();
}

void StepCategory(int dir) {
    g_category = (g_category + dir + kCategoryCount) % kCategoryCount;
    g_sub = 0;
    g_currentId = 0;
    std::wstring err;
    if (!Rebuild(err)) {
        Say(err);
        return;
    }
    std::wstring s = std::wstring(T(kCategoryNames[g_category])) + L", " + std::to_wstring(g_list.size());
    if (!g_list.empty()) {
        g_index = 0;
        g_currentId = g_list[0].id;
        s += L". " + Line(g_list[0]);
    }
    Say(s);
}

// Next / previous subcategory that has something in it.
void StepSub(int dir) {
    int n = SubCount();
    std::wstring err;
    for (int tries = 0; tries < n; ++tries) {
        g_sub = (g_sub + dir + n) % n;
        g_currentId = 0;
        if (!Rebuild(err)) {
            Say(err);
            return;
        }
        if (!g_list.empty() || g_sub == 0) break;
    }
    const wchar_t* name = g_category_is_points() ? T(kPointSubs[g_sub]) : T(kUnitSubs[g_sub]);
    std::wstring s = std::wstring(name) + L", " + std::to_wstring(g_list.size());
    if (!g_list.empty()) {
        g_index = 0;
        g_currentId = g_list[0].id;
        s += L". " + Line(g_list[0]);
    }
    Say(s);
}

void Repeat() {
    std::wstring err;
    if (!Rebuild(err)) {
        Say(err);
        return;
    }
    if (g_index < 0 && g_currentId) {
        Say(T(P::TheObjectIsGone));
        return;
    }
    SayCurrent();
}

DWORD g_scanTick = 0;  // the last scanner key that chose something

// The scanner row of the game's selection (a group number key, a click), when the selection is
// newer than the last scanner key that chose something: the selected object, or its squadron.
bool SelectionRow(std::vector<Obj>& all, Obj& out, int& count) {
    uintptr_t sel = GameSelectionFirst();
    count = SelectionCount();
    if (!sel || GameSelectionTick() <= g_scanTick) return false;
    std::string mode, r;
    void* L = LuaGameState(mode);
    if (!L) return false;
    char code[900];
    sprintf_s(code,
              "local want = '%llX' local me = Find_Player('local') "
              "local function hit(o) return o and native('objptr', o) == want end "
              "for _, c in ipairs({'SpaceHero','LandHero','NonCombatHero','Capital','Frigate','Corvette','Bomber',"
              "'Fighter','Transport','Super','Infantry','Vehicle','Air','Structure'}) do "
              "local l = Find_All_Objects_Of_Type(c) if l then for i = 1, table.getn(l) do local o = l[i] "
              "local p = o.Get_Parent_Object() "
              "if hit(o) or hit(p) then if p and not hit(o) then return p.Get_Object_ID() end "
              "return o.Get_Object_ID() end end end end "
              "local l = Find_All_Objects_Of_Type(me) for i = 1, table.getn(l) do "
              "if hit(l[i]) then return l[i].Get_Object_ID() end end return 'none'",
              (unsigned long long)sel);
    if (!LuaRunIn(L, code, r) || r == "none" || r.rfind("error", 0) == 0) {
        LogLine(L"scanner: selection not found (" + Widen(r.c_str()) + L")");
        return false;
    }
    long long id = _atoi64(r.c_str());
    for (const Obj& o : all)
        if (o.id == id) {
            out = o;
            return true;
        }
    return false;
}

void Details() {
    std::wstring err;
    if (!Rebuild(err)) {
        Say(err);
        return;
    }
    std::vector<Obj> all;
    std::string mode;
    Obj selected;
    int selCount = 0;
    bool fromSel = ReadObjects(all, mode) && SelectionRow(all, selected, selCount);
    if (!fromSel && g_index < 0) {
        Say(T(P::NoObject));
        return;
    }
    const Obj& o = fromSel ? selected : g_list[g_index];
    wchar_t b[300];
    swprintf_s(b, T(P::SHealthD), o.display.c_str(), (int)std::lround(o.health * 100));
    std::wstring s = b;
    if (o.shield > 0) s += T(P::Shields) + std::to_wstring((int)std::lround(o.shield * 100)) + L"%";
    s += L". " + RelWord(o) + L", " + Humanize(o.owner) + T(P::Type2) + Humanize(o.name) + L".";
    swprintf_s(b, T(P::CoordinatesDD), (int)std::lround(o.x), (int)std::lround(o.y));
    s += b;
    if (g_haveAnchor) s += T(P::ReferenceUnit2) + g_anchor.display + L".";
    if (fromSel) s = (selCount > 1 ? T(P::Selected6) + std::to_wstring(selCount) + T(P::First2) : T(P::Selected7)) + s;
    // The mission helper: what this goal asks for, and the keys that do it.
    if (o.goal && !fromSel) {
        if (o.rel == "enemy")
            s += T(P::MissionGoalDestroySelectTroopsAnd);
        else if (o.rel == "own")
            s += T(P::MissionGoalProtectThisUnitKeep);
        else
            s += T(P::MissionGoalReachSelectTheRight);
    }
    Say(s);
}

void SetAnchor() {
    std::wstring err;
    if (!Rebuild(err)) {
        Say(err);
        return;
    }
    if (g_index < 0) {
        Say(T(P::NoObject));
        return;
    }
    const Obj& o = g_list[g_index];
    if (o.rel != "own") {
        Say(T(P::OnlyAnOwnUnitCanBe));
        return;
    }
    g_anchorId = o.id;
    Say(T(P::ReferenceUnit3) + o.display);
}

// Runs Lua on the current object (found again by its id) and the anchor.
// The chunk sees obj (the current object) and ref (the reference unit) and returns a word.
std::string ActOnCurrent(const char* body) {
    std::string mode;
    void* L = LuaGameState(mode);
    if (!L || g_index < 0) return "none";
    // Combat categories first; pads and points of land maps carry none, so then every object of
    // the local, neutral and other players (Find_All_Objects_Of_Type(player)).
    char head[1200];
    sprintf_s(head,
              "local me = Find_Player('local') local obj, ref = nil, nil "
              "local function look(l) if l then for i = 1, table.getn(l) do "
              "local id = l[i].Get_Object_ID() if id == %lld then obj = l[i] end if id == %lld then ref = l[i] end "
              "end end end "
              "for _, c in ipairs({'SpaceHero','LandHero','NonCombatHero','Capital','Frigate','Corvette','Bomber',"
              "'Fighter','Transport','Super','Infantry','Vehicle','Air','Structure'}) do look(Find_All_Objects_Of_Type(c)) end "
              "if not obj then for _, f in ipairs({'local','Neutral','Rebel','Empire','Underworld'}) do "
              "local ok, p = pcall(Find_Player, f) if ok and p then look(Find_All_Objects_Of_Type(p)) end end end ",
              g_list[g_index].id, g_haveAnchor ? g_anchor.id : -1ll);
    std::string out;
    LuaRunIn(L, std::string(head) + body, out);
    LogLine(L"scanner: act -> " + Widen(out.c_str()));
    return out;
}

// The game's own selection command (PlayerWrapper Select_Object), as a click on the unit would do.
// The game's own click on a unit: GamePlayUIClass::Select_Object (release +3A1B0) on TheGamePlayUI
// (+A60DF0): checks that the local player may select it, puts it in the UI's selection list
// (+0x40), sends the game's SelectEvent and plays the unit's response. add = keep the others.
bool GameSelect(uintptr_t obj, bool add) {
    typedef char (*SelectFn)(uintptr_t, uintptr_t, char, char);
    return ((SelectFn)(g_api->gameBase + G->selectObject))(g_api->gameBase + G->gamePlayUI, obj, add ? 1 : 0, 1) == 1;
}

// The current object's GameObjectClass*, found again by its id through Lua; 0 if gone.
uintptr_t CurrentObjectPointer(bool* own = nullptr) {
    std::string r = ActOnCurrent("if not obj then return 'gone' end return native('objptr', obj) .. ' ' .. "
                                 "tostring(obj.Get_Owner() == me)");
    if (r.empty() || r == "gone" || r == "none") return 0;
    if (own) *own = r.find("true") != std::string::npos;
    return (uintptr_t)strtoull(r.c_str(), nullptr, 16);
}

void SelectCurrent(bool add) {
    std::wstring err;
    if (!Rebuild(err)) {
        Say(err);
        return;
    }
    if (g_index < 0) {
        Say(T(P::NoObject));
        return;
    }
    const std::wstring name = g_list[g_index].display;
    bool own = false;
    uintptr_t obj = CurrentObjectPointer(&own);
    if (!obj) {
        Say(T(P::TheObjectIsGone));
        return;
    }
    if (!own) {
        Say(name + T(P::ThisObjectIsNotYours));
        return;
    }
    if (GameSelect(obj, add))
        Say((add ? T(P::Added) : T(P::Selected7)) + name);
    else
        Say(name + T(P::TheGameDoesNotAllowSelecting));
}

void CameraToCurrent() {
    LeaveMovieCamera();
    if (g_index < 0) {
        Say(T(P::NoObject));
        return;
    }
    std::string r = ActOnCurrent("if not obj then return 'gone' end Point_Camera_At(obj) return 'camera'");
    bool own = false;
    uintptr_t obj = r == "camera" ? CurrentObjectPointer(&own) : 0;
    if (obj && own && GameSelect(obj, false)) r = "selected";
    if (r == "selected") Say(T(P::SelectedCameraOnTheObject));
    else if (r == "camera") Say(T(P::CameraOnTheObject));
    else if (r == "gone") Say(T(P::TheObjectIsGone));
    else Say(T(P::ItDidNotWork));
}

// ---- Delete: attack-move, and guarding once the order is done (the player, 2026-11-29) ----
// The game's own Lua unit commands, as the campaign and AI scripts use them (foc_data scripts):
//   u.Attack_Move(obj or position)   go there and fight every enemy met on the way ("unit.Attack_Move(
//                                    rebel_base)", "Attack_Move(most_deadly_enemy[1].Get_Position())")
//   u.Guard_Target(position)         guard that spot: engage enemies that come near ("point_guard.
//                                    Guard_Target(point_guard.Get_Position())")
// After a Delete or Ctrl+End order the mod watches it once a second: when the enemy target is gone,
// or half the units stand within 300 of the point, every unit still alive guards its own position.

// The selected units' object ids as a Lua list body ("12,34,").
std::string SelectedIdsLua() {
    std::string ids;
    int n = SelectionCount();
    uintptr_t arr = 0;
    SafeRead(g_api->gameBase + G->gamePlayUI + 0x48, &arr, 8);
    for (int i = 0; arr && i < n && i < 60; ++i) {
        uintptr_t so = 0;
        int sid = 0;
        SafeRead(arr + (uintptr_t)i * 8, &so, 8);
        if (so && SafeRead(so + 0x50, &sid, 4)) ids += std::to_string(sid) + ",";
    }
    return ids;
}

struct Watch {
    bool on = false;
    std::string ids;      // Lua list body
    long long target = 0;  // the enemy object, 0 for a point
    double x = 0, y = 0;   // the point (also the enemy's start position)
    DWORD start = 0;
    std::wstring name;
} g_watch;

void StartWatch(const std::string& ids, long long enemyId, double x, double y, const std::wstring& name) {
    g_watch.on = !ids.empty();
    g_watch.ids = ids;
    g_watch.target = enemyId;
    g_watch.x = x;
    g_watch.y = y;
    g_watch.start = GetTickCount();
    g_watch.name = name;
}

// Delete: the selected units attack-move to the scanner's object (an enemy object itself, anything
// else its position).
void AttackMoveToCurrent() {
    std::wstring err;
    if (!Rebuild(err)) {
        Say(err);
        return;
    }
    if (g_index < 0) {
        Say(T(P::NoObject));
        return;
    }
    const Obj o = g_list[g_index];
    if (SelectionCount() <= 0) {
        Say(T(P::NothingIsSelectedSelectUnitsPeriod));
        return;
    }
    std::string ids = SelectedIdsLua();
    std::string body = "if not obj then return 'gone' end local want = {" + ids +
                       "} local set = {} for _, id in ipairs(want) do set[id] = true end "
                       "local tgt = obj if not obj.Get_Owner().Is_Enemy(me) then tgt = obj.Get_Position() end local n = 0 "
                       "for _, u in ipairs(Find_All_Objects_Of_Type(me)) do if set[u.Get_Object_ID()] then "
                       "if pcall(u.Attack_Move, tgt) then n = n + 1 end end end return 'n' .. n";
    std::string r = ActOnCurrent(body.c_str());
    if (r == "gone") {
        Say(T(P::TheObjectIsGone));
        return;
    }
    int n = r.rfind("n", 0) == 0 ? atoi(r.c_str() + 1) : 0;
    if (n <= 0) {
        Say(T(P::TheOrderFailed));
        return;
    }
    StartWatch(ids, o.rel == "enemy" ? o.id : 0, o.x, o.y, o.display);
    Say(std::to_wstring(n) + T(P::MovingAndFightingTo) + o.display);
}

}  // namespace

void ScannerCancelWatch() { g_watch.on = false; }

// Once a second (game thread): finishes a watched order with Guard_Target.
void ScannerWatchTick() {
    if (!g_watch.on) return;
    if (GetTickCount() - g_watch.start > 300000) {  // 5 minutes: the player has moved on
        g_watch.on = false;
        return;
    }
    std::string mode;
    void* L = LuaGameState(mode);
    if (!L || (mode != "Land" && mode != "Space")) {
        g_watch.on = false;
        return;
    }
    char head[4096];  // the chunk is ~1100 chars plus up to 60 ids of 6-7 chars
    sprintf_s(head,
              "local me = Find_Player('local') local tid = %lld local X, Y = %f, %f local set = {} "
              "for _, id in ipairs({%s}) do set[id] = true end "
              "local units, near = {}, 0 "
              "for _, u in ipairs(Find_All_Objects_Of_Type(me)) do if set[u.Get_Object_ID()] then "
              "table.insert(units, u) local x, y = u.Get_Position().Get_XYZ() "
              "if (x - X) * (x - X) + (y - Y) * (y - Y) < 90000 then near = near + 1 end end end "
              "if table.getn(units) == 0 then return 'lost' end "
              "local done = false "
              "if tid > 0 then local found = false "
              "for _, c in ipairs({'SpaceHero','LandHero','NonCombatHero','Capital','Frigate','Corvette','Bomber',"
              "'Fighter','Transport','Super','Infantry','Vehicle','Air','Structure'}) do "
              "local l = Find_All_Objects_Of_Type(c) if l then for i = 1, table.getn(l) do "
              "if l[i].Get_Object_ID() == tid and (l[i].Get_Health() or 1) > 0 then found = true end end end end "
              "done = not found "
              "else done = near * 2 >= table.getn(units) end "
              "if not done then return 'wait' end "
              "for _, u in ipairs(units) do pcall(u.Guard_Target, u.Get_Position()) end "
              "return 'guard' .. table.getn(units)",
              g_watch.target, g_watch.x, g_watch.y, g_watch.ids.c_str());
    std::string r;
    LuaRunIn(L, head, r);
    if (r == "wait") return;
    g_watch.on = false;
    LogLine(L"scanner: watch -> " + Widen(r.c_str()));
    if (r.rfind("guard", 0) == 0) {
        std::wstring n = Widen(r.substr(5).c_str());
        Say(g_watch.target ? T(P::TargetDestroyed) + g_watch.name + T(P::TheGroupGuardsThePosition) + n
                           : T(P::TheGroupHasArrived) + g_watch.name + T(P::GuardingThePosition) + n);
    } else if (r == "lost") {
        Say(T(P::TheGroupSentTo) + g_watch.name + T(P::WasLost));
    }
}

namespace {

// Ctrl+End: the selected units go to the current object, attacking on the way when it is an enemy
// (the game's own move event, as a right click there); with nothing selected, the reference unit.
void OrderToCurrent() {
    std::wstring err;
    if (!Rebuild(err)) {
        Say(err);
        return;
    }
    if (g_index < 0) {
        Say(T(P::NoObject));
        return;
    }
    const Obj o = g_list[g_index];
    int sel = SelectionCount();
    if (sel > 0 && o.rel == "enemy") {
        // An enemy: every selected unit attacks this very object with the game's own Lua command
        // Attack_Target. An attack-move to its position (the old way) left a hostile Door
        // Controls standing at 78 units (Zann mission 1, 2026-11-29); Attack_Target destroyed it.
        std::string ids = SelectedIdsLua();
        std::string body = "if not obj then return 'gone' end local want = {" + ids +
                           "} local set = {} for _, id in ipairs(want) do set[id] = true end local n = 0 "
                           "for _, u in ipairs(Find_All_Objects_Of_Type(me)) do if set[u.Get_Object_ID()] then "
                           "if pcall(u.Attack_Target, obj) then n = n + 1 end end end return 'n' .. n";
        std::string r = ActOnCurrent(body.c_str());
        if (r == "gone") Say(T(P::TheObjectIsGone));
        else if (r.rfind("n", 0) == 0 && atoi(r.c_str() + 1) > 0) {
            StartWatch(ids, o.id, o.x, o.y, o.display);
            Say(Widen(r.substr(1).c_str()) + T(P::Attacking) + o.display);  // count from Lua
        }
        else {
            float p[3] = {(float)o.x, (float)o.y, (float)o.z};
            if (SendMoveToPosition(p, true)) Say(std::to_wstring(sel) + T(P::MovingToAttack) + o.display);
        }
        return;
    }
    if (sel > 0) {
        float p[3] = {(float)o.x, (float)o.y, (float)o.z};
        if (SendMoveToPosition(p, false)) {
            StartWatch(SelectedIdsLua(), 0, o.x, o.y, o.display);
            Say(std::to_wstring(sel) + T(P::MovingTo) + o.display);
        }
        return;
    }
    if (!g_haveAnchor || g_anchor.rel != "own") {
        Say(T(P::NothingIsSelectedSelectUnitsPeriod));
        return;
    }
    std::string r = ActOnCurrent(
        "if not obj then return 'gone' end if not ref then return 'noref' end "
        "if obj.Get_Owner().Is_Enemy(me) then ref.Attack_Target(obj) return 'attack' end "
        "ref.Move_To(obj) return 'move'");
    if (r == "attack") Say(g_anchor.display + T(P::Attacks));
    else if (r == "move") Say(g_anchor.display + T(P::GoesToTheTarget));
    else if (r == "gone") Say(T(P::TheObjectIsGone));
    else if (r == "noref") Say(T(P::TheReferenceUnitIsGone));
    else Say(T(P::TheOrderFailed));
}

}  // namespace

bool ScannerHandleKey(UINT msg, WPARAM vk, LPARAM lp) {
    if (msg != WM_KEYDOWN && msg != WM_KEYUP) return false;
    if (vk != VK_NEXT && vk != VK_PRIOR && vk != VK_HOME && vk != VK_END && vk != VK_OEM_PERIOD && vk != VK_RETURN &&
        vk != VK_DELETE)
        return false;
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0, alt = GetKeyState(VK_MENU) < 0;
    if (alt) return false;
    if ((vk == VK_OEM_PERIOD || vk == VK_RETURN) && ctrl) return false;
    if (vk == VK_DELETE && (ctrl || shift)) return false;
    if (vk == VK_OEM_PERIOD || vk == VK_RETURN || vk == VK_DELETE) {  // only in a battle: the galaxy and menus keep them
        std::string mode;
        LuaGameState(mode);
        if (mode != "Land" && mode != "Space") return false;
    }
    if (msg == WM_KEYUP) return true;
    if (lp & (1 << 30)) return true;  // no auto-repeat for these
    return ScannerKey((unsigned)vk, ctrl, shift);
}

DWORD ScannerLastUseTick() { return g_scanTick; }

long long ScannerCurrentEnemyId() {
    if (g_index < 0 || g_index >= (int)g_list.size()) return 0;
    return g_list[g_index].rel == "enemy" ? g_list[g_index].id : 0;
}

bool ScannerGameSelect(uintptr_t obj) { return GameSelect(obj, false); }

bool ScannerKey(unsigned vk, bool ctrl, bool shift) {
    // Keys that only read (End details, Home repeat) do not count as choosing in the scanner.
    bool reads = (vk == VK_END && !ctrl) || (vk == VK_HOME && !ctrl && !shift);
    if (!reads) g_scanTick = GetTickCount();
    switch (vk) {
    case VK_NEXT: ctrl ? StepCategory(1) : shift ? StepSub(1) : Step(1); return true;
    case VK_PRIOR: ctrl ? StepCategory(-1) : shift ? StepSub(-1) : Step(-1); return true;
    case VK_HOME:
        if (ctrl) CameraToCurrent();
        else if (shift) SetAnchor();
        else Repeat();
        return true;
    case VK_END:
        if (ctrl) OrderToCurrent();
        else Details();
        return true;
    case VK_DELETE:
        AttackMoveToCurrent();
        return true;
    case VK_OEM_PERIOD:
    case VK_RETURN:
        SelectCurrent(shift);
        return true;
    }
    return false;
}

// For the build menu: the scanner's current object if it is an own one, else 0 (its game id).
long long ScannerCurrentOwnId() {
    if (g_index < 0 || g_index >= (int)g_list.size() || g_list[g_index].rel != "own") return 0;
    return g_list[g_index].id;
}

std::string ScannerCurrentOwnType() {
    if (g_index < 0 || g_index >= (int)g_list.size() || g_list[g_index].rel != "own") return {};
    return g_list[g_index].name;
}

bool ScannerSelectCurrentQuiet() {
    if (g_index < 0) return false;
    bool own = false;
    uintptr_t obj = CurrentObjectPointer(&own);
    return obj && own && GameSelect(obj, false);
}

std::wstring ScannerText() {
    std::wstring out;
    RunOnGameThread([&] {
        std::vector<Obj> all;
        std::string mode;
        if (!ReadObjects(all, mode)) {
            out = L"no battle (mode " + Widen(mode.c_str()) + L")\n";
            return;
        }
        ChooseAnchor(all);
        out = L"mode " + Widen(mode.c_str()) + L", " + std::to_wstring(all.size()) + L" objects, anchor " +
              (g_haveAnchor ? g_anchor.display : L"none") + L"\n";
        std::stable_sort(all.begin(), all.end(), [](const Obj& a, const Obj& b) { return Dist(a) < Dist(b); });
        for (const Obj& o : all) {
            wchar_t b[300];
            swprintf_s(b, L"  %lld %s [%S %S %S] d=%.0f %s hp=%.0f%%\n", o.id, o.display.c_str(), o.cat.c_str(),
                       o.owner.c_str(), o.rel.c_str(), Dist(o), Direction(o).c_str(), o.health * 100);
            out += b;
        }
    }, 10000);
    return out;
}

std::string ScannerCurrentType() {
    if (g_index < 0 || g_index >= (int)g_list.size()) return {};
    return g_list[g_index].name;
}

uintptr_t ScannerCurrentPointer() { return g_index < 0 ? 0 : CurrentObjectPointer(); }

// The current object's owner read now from the game (the list's own/enemy may be stale).
bool ScannerCurrentIsOwnNow() {
    if (g_index < 0) return false;
    bool own = false;
    return CurrentObjectPointer(&own) && own;
}

void ScannerFocusEnemy(long long id) {
    g_category = kEnemies;
    g_sub = 0;
    g_currentId = id;
    std::wstring err;
    Rebuild(err);
}

// The mission goals as the scanner sees them, nearest to the reference unit first (helper.cpp).
std::vector<GoalInfo> ScannerGoals() {
    std::vector<GoalInfo> out;
    std::vector<Obj> all;
    std::string mode;
    if (!ReadObjects(all, mode)) return out;
    ChooseAnchor(all);
    for (const Obj& o : all) {
        if (!o.goal) continue;
        GoalInfo g;
        g.id = o.id;
        g.display = o.display;
        g.rel = o.rel;
        g.cat = o.cat;
        g.dist = Dist(o);
        g.where = (g_haveAnchor && o.id == g_anchor.id) ? std::wstring(T(P::ReferenceUnit4))
                                                         : std::to_wstring((long long)std::lround(g.dist)) + L", " + Direction(o);
        g.z = o.z;
        out.push_back(g);
    }
    std::stable_sort(out.begin(), out.end(), [](const GoalInfo& a, const GoalInfo& b) { return a.dist < b.dist; });
    return out;
}

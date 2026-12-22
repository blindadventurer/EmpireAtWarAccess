// The ability menu (Russian Э, the apostrophe key; the game binds it to nothing, Alt+[ / Alt+] only).
// It lists the special abilities of the selected units (and of the members of a selected squad),
// says whether each is ready, and casts one with the game's own Lua command Activate_Ability:
//   - on an enemy: the scanner's current object when it is an enemy close enough, else the nearest
//     visible-range enemy of a suitable kind (Telekinesis on infantry and vehicles, Tractor Beam on
//     small ships and so on);
//   - on an own unit: the most damaged one in range (Targeted Repair, Targeted Invulnerability);
//   - anything else is a switch: on, or off when it is already on.
// Keys inside: Up/Down ability, Enter cast, Home repeat, Э or Escape close; 15 s idle closes it.
//
// Release facts (live 2026-11-29, Darth Vader's and Han Solo's types): GameObjectTypeClass +0x1AB0
// std::vector<SpecialAbilityDataClass*> (Unit_Abilities_Data; +0x1A98 is the passive Abilities
// list); element: +0x18 the UnitAbilityType number, +0x20 Effective_Radius, +0x24
// Recharge_Seconds, +0x68 GUI_Activated_Ability_Name (debug PDB offsets minus 0x40). Vader read
// 13 FORCE_TELEKINESIS (30 s) and 14 FORCE_WHIRLWIND (radius 500, 25 s). The number -> name table
// comes from the game's registration function (release +5DEA20, debug cross-checked):
// research\ability_types.tsv. Display names: TEXT_TOOLTIP_ABILITY_<NAME>_NAME in the game's text.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "core.h"
#include "../lang.h"
#include "gameaddr.h"
#include "memtools.h"
#include "orders.h"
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

const char* kAbilityNames[] = {
    "", "DEFEND", "DEPLOY", "INTERDICT", "HARASS", "BARRAGE", "HUNT", "SPREAD_OUT", "AFTERBURNER", "TURBO", "LURE",
    "ROCKET_ATTACK", "AVOID_DANGER", "FORCE_TELEKINESIS", "FORCE_WHIRLWIND", "FORCE_LIGHTNING", "FLAME_THROWER",
    "JET_PACK", "CAPTURE_VEHICLE", "TARGETED_INVULNERABILITY", "TARGETED_HACK", "TARGETED_REPAIR", "STICKY_BOMB",
    "AREA_EFFECT_STUN", "AREA_EFFECT_HEAL", "AREA_EFFECT_CONVERT", "DISTRACT", "CABLE_ATTACK", "FOW_REVEAL_PING",
    "POWER_TO_WEAPONS", "TRACTOR_BEAM", "ENERGY_WEAPON", "MISSILE_SHIELD", "INVULNERABILITY", "LUCKY_SHOT",
    "HARMONIC_BOMB", "UNTARGETED_STICKY_BOMB", "CONCENTRATE_FIRE", "DEPLOY_TROOPERS", "SELF_DESTRUCT", "SPRINT",
    "ION_CANNON_SHOT", "WEAKEN_ENEMY", "SPOILER_LOCK", "REPLENISH_WINGMEN", "MAXIMUM_FIREPOWER",
    "EJECT_VEHICLE_THIEF", "FIRE_LOBBING_SUPERWEAPON", "STEALTH", "STUN", "RADIOACTIVE_CONTAMINATE", "BERSERKER",
    "FORCE_SIGHT", "SABER_THROW", "FORCE_CLOAK", "SUPER_LASER", "LASER_DEFENSE", "FORCE_CONFUSE", "LEECH_SHIELDS",
    "TACTICAL_BRIBE", "SWAP_WEAPONS", "CLUSTER_BOMB", "FULL_SALVO", "SENSOR_JAMMING", "PLACE_REMOTE_BOMB",
    "DETONATE_REMOTE_BOMB", "INFECTION", "PROXIMITY_MINES", "STIM_PACK", "DRAIN_LIFE", "BLAST", "BUZZ_DROIDS",
    "SHIELD_FLARE", "SUMMON", "CORRUPT_SYSTEMS", "DEPLOY_SQUAD"};
constexpr int kAbilityCount = sizeof(kAbilityNames) / sizeof(kAbilityNames[0]);

// How an ability is aimed, and at what (Lua categories; "" = any enemy).
struct Aim {
    const char* name;
    char mode;  // 'e' enemy, 'f' own unit
    const char* cats;
};
const Aim kAims[] = {
    {"FORCE_TELEKINESIS", 'e', "Infantry,Vehicle,LandHero"},
    {"FORCE_LIGHTNING", 'e', "Infantry,Vehicle,LandHero"},
    {"TARGETED_HACK", 'e', "Structure,Vehicle"},
    {"CAPTURE_VEHICLE", 'e', "Vehicle"},
    {"STICKY_BOMB", 'e', "Vehicle,Structure"},
    {"TRACTOR_BEAM", 'e', "Fighter,Bomber,Corvette,Frigate,Transport,SpaceHero"},
    {"ION_CANNON_SHOT", 'e', "Capital,Frigate,Corvette,Structure,Super"},
    {"CABLE_ATTACK", 'e', "Vehicle"},
    {"BERSERKER", 'e', ""},
    {"DRAIN_LIFE", 'e', "Infantry,LandHero"},
    {"FORCE_CONFUSE", 'e', "Infantry,Vehicle"},
    {"SABER_THROW", 'e', "Infantry,Vehicle,LandHero"},
    {"LEECH_SHIELDS", 'e', "Capital,Frigate,Corvette,Structure,Super,SpaceHero"},
    {"TACTICAL_BRIBE", 'e', "Infantry,Vehicle"},
    {"BUZZ_DROIDS", 'e', "Capital,Frigate,Corvette,Fighter,Bomber,SpaceHero"},
    {"CONCENTRATE_FIRE", 'e', ""},
    {"LUCKY_SHOT", 'e', ""},
    {"SUPER_LASER", 'e', ""},
    {"STUN", 'e', "Infantry,Vehicle,LandHero"},
    {"WEAKEN_ENEMY", 'e', ""},
    {"INFECTION", 'e', "Infantry"},
    {"CORRUPT_SYSTEMS", 'e', ""},
    {"BARRAGE", 'e', ""},
    {"CLUSTER_BOMB", 'e', ""},
    {"FIRE_LOBBING_SUPERWEAPON", 'e', ""},
    {"RADIOACTIVE_CONTAMINATE", 'e', ""},
    {"PLACE_REMOTE_BOMB", 'e', "Structure,Vehicle"},
    {"HARMONIC_BOMB", 'e', ""},
    {"ENERGY_WEAPON", 'e', ""},
    {"JET_PACK", 'e', ""},
    {"LURE", 'e', ""},
    {"TARGETED_INVULNERABILITY", 'f', ""},
    {"TARGETED_REPAIR", 'f', "Vehicle,Structure,Capital,Frigate,Corvette,SpaceHero"},
};

const Aim* AimOf(const std::string& name) {
    for (const Aim& a : kAims)
        if (name == a.name) return &a;
    return nullptr;
}

struct Entry {
    long long casterId = 0;
    std::wstring caster;  // its display name
    std::string ability;  // the game's name, e.g. FORCE_TELEKINESIS
    std::wstring text;    // what the player hears
    float radius = 0, recharge = 0;
    bool member = false;
    unsigned long long mask = 0;  // the game's Applicable_Unit_Categories of the ability, 0 = not known
    int kind = 0;                 // SpecialAbilityType enum (the index in kAbilityNames)
};

bool g_open = false;
DWORD g_lastKey = 0;
std::vector<Entry> g_entries;
int g_index = 0;

std::wstring AbilityText(const std::string& name) {
    std::wstring t;
    if (GameText("TEXT_TOOLTIP_ABILITY_" + name + "_NAME", t) && !t.empty()) return t;
    std::wstring w = Widen(name.c_str());
    for (auto& c : w) c = c == L'_' ? L' ' : (wchar_t)towlower(c);
    return w;
}

// The selected objects and their members, as (id, type pointer, display name) from Lua.
std::vector<Entry> ReadEntries() {
    std::vector<Entry> out;
    int n = SelectionCount();
    uintptr_t arr = Rd<uintptr_t>(A(G->gamePlayUI) + 0x48);
    if (n <= 0 || !arr) return out;
    std::string ids;
    for (int i = 0; i < n && i < 40; ++i) {
        uintptr_t o = Rd<uintptr_t>(arr + (uintptr_t)i * 8);
        if (o) ids += std::to_string(Rd<int>(o + 0x50)) + ",";
    }
    std::string mode, r;
    void* L = LuaGameState(mode);
    if (!L) return out;
    std::string code = "local want = {" + ids + R"LUA(}
local me = Find_Player('local')
local set = {}
for _, id in ipairs(want) do set[id] = true end
local rows = {}
for _, o in ipairs(Find_All_Objects_Of_Type(me)) do
  local id = o.Get_Object_ID()
  local p = o.Get_Parent_Object()
  if set[id] or (p and set[p.Get_Object_ID()]) then
    local t = o.Get_Type()
    local n = native('typetext', t)
    if n == '' then n = t.Get_Name() end
    local member = ''
    if not set[id] then member = 'm' end
    table.insert(rows, member .. id .. ';' .. native('typeptr', t) .. ';' .. n)
  end
end
return table.concat(rows, string.char(10))
)LUA";
    if (!LuaRunIn(L, code, r) || r.rfind("error", 0) == 0) {
        LogLine(L"abilities: lua " + Widen(r.c_str()));
        return out;
    }
    size_t p = 0;
    while (p < r.size()) {
        size_t e = r.find('\n', p);
        std::string row = r.substr(p, e == std::string::npos ? std::string::npos : e - p);
        p = e == std::string::npos ? r.size() : e + 1;
        size_t a = row.find(';'), b = row.find(';', a + 1);
        if (a == std::string::npos || b == std::string::npos) continue;
        bool member = row[0] == 'm';  // a member of a selected squad: its abilities come from the squad
        long long id = _atoi64(row.substr(member ? 1 : 0, a).c_str());
        uintptr_t type = (uintptr_t)strtoull(row.substr(a + 1, b - a - 1).c_str(), nullptr, 16);
        std::wstring name = Widen(row.substr(b + 1).c_str());
        if (!type) continue;
        uintptr_t vb = Rd<uintptr_t>(type + 0x1AB0), ve = Rd<uintptr_t>(type + 0x1AB8);
        if (!vb || ve <= vb || ve - vb > 16 * 8) continue;
        for (uintptr_t q = vb; q < ve; q += 8) {
            uintptr_t el = Rd<uintptr_t>(q);
            int k = el ? Rd<int>(el + 0x18) : 0;
            if (k <= 0 || k >= kAbilityCount) continue;
            Entry en;
            en.casterId = id;
            en.caster = name;
            en.ability = kAbilityNames[k];
            en.kind = k;
            en.text = AbilityText(en.ability);
            en.radius = Rd<float>(el + 0x20);
            en.recharge = Rd<float>(el + 0x24);
            // The special ability object named by GUI_Activated_Ability_Name (+0x68) carries the
            // target categories (SpecialAbilityClass: XMLName +0x18, TypeCategories +0x60 release;
            // live: Vader_Force_Telekinesis 0x100 = Vehicle, Vader_Force_Whirlwind 0x80 = Infantry).
            std::string gui;
            ReadStdString(el + 0x68, gui);
            uintptr_t sb = Rd<uintptr_t>(type + 0x1A98), se = Rd<uintptr_t>(type + 0x1AA0);
            for (uintptr_t sq = sb; !gui.empty() && sb && se > sb && se - sb <= 64 * 8 && sq < se; sq += 8) {
                uintptr_t sa = Rd<uintptr_t>(sq);
                std::string xn;
                if (sa && ReadStdString(sa + 0x18, xn) && _stricmp(xn.c_str(), gui.c_str()) == 0) {
                    en.mask = Rd<unsigned long long>(sa + 0x60);
                    break;
                }
            }
            en.member = member;
            bool dup = false;  // one line per ability per unit type is enough: the first caster casts
            for (const Entry& x : out) dup |= x.ability == en.ability && x.caster == en.caster;
            if (!dup) out.push_back(en);
        }
    }
 // A squad member repeats its squad's ability (Infantry Platoon and Rebel Soldier, both Take
    // Cover, 2026-11-29): keep the squad's line when there is one.
    std::vector<Entry> kept;
    for (const Entry& e : out) {
        bool squadHas = false;
        if (e.member)
            for (const Entry& x : out) squadHas |= !x.member && x.ability == e.ability;
        if (!squadHas) kept.push_back(e);
    }
    return kept;
}

// An ability the player must buy first (the Consortium's black market upgrades). The game keeps one
// ability object per kind at GameObjectClass + (kind + 0x3D) * 16; its "is usable" check (release
// +39BBD0, Nal Hutta 2026-11-29) says no when that object's +0x220 flag is set and the player lacks
// the upgrade type with id +0x88 (+14048F4D0 on the type table +A2AA78, +282070 player owns it).
// Interceptor IV Full Salvo: has it (+3986B0 = 1) but not usable: Lua Is_Ability_Ready stayed false.
// Returns the upgrade's name when the ability is locked behind a purchase, "" otherwise. Game thread.
// has / usable / the upgrade type; plain function for __try. Game thread.
void LockedCheck(uintptr_t obj, int kind, char* has, char* usable, uintptr_t* up) {
    typedef char (*HasFn)(uintptr_t, int);
    typedef uintptr_t (*TypeFn)(uintptr_t, int);
    *has = 0;
    *usable = 1;
    *up = 0;
    __try {
        *has = ((HasFn)A(G->hasAbility))(obj, kind);
        if (*has) *usable = ((HasFn)A(G->abilityUsable))(obj, kind);
        uintptr_t slot = Rd<uintptr_t>(obj + (uintptr_t)(kind + 0x3D) * 16);
        if (*has && !*usable && slot && Rd<uint8_t>(slot + 0x220))
            *up = ((TypeFn)A(G->blackMarketItem))(A(G->blackMarketTable), Rd<int>(slot + 0x88));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *has = 0;
    }
}

std::wstring LockedBehind(uintptr_t obj, int kind) {
    if (!obj || kind <= 0) return L"";
    char has = 0, usable = 1;
    uintptr_t up = 0;
    LockedCheck(obj, kind, &has, &usable, &up);
    if (!has || usable) return L"";
    // the item is a BlackMarketItemClass (live 2026-11-29: +0x08 name "Full_Salvo_Sync", +0xC0 text
    // key TEXT_BM_WEAPON_SYNC, +0xE0 tooltip key)
    std::wstring name;
    if (up) {
        std::string key;
        if (ReadStdString(up + 0xC0, key) && !key.empty()) GameText(key, name);
        if (name.empty() && ReadStdString(up + 0x08, key)) name = Widen(key.c_str());
    }
    return name.empty() ? std::wstring(T(P::Upgrade)) : name;
}

// The game object of an id, found by Lua (native objptr). Game thread.
uintptr_t ObjectOf(long long id) {
    std::string mode, r;
    void* L = LuaGameState(mode);
    if (!L) return 0;
    char code[400];
    sprintf_s(code, "for _, o in ipairs(Find_All_Objects_Of_Type(Find_Player('local'))) do "
                    "if o.Get_Object_ID() == %lld then return native('objptr', o) end end return ''", id);
    if (!LuaRunIn(L, code, r) || r.empty()) return 0;
    return (uintptr_t)strtoull(r.c_str(), nullptr, 16);
}

// "готово" / "перезарядка" / "включено" for one entry, from Lua.
std::wstring StateOf(const Entry& e) {
    std::string mode, r;
    void* L = LuaGameState(mode);
    if (!L) return L"";
    std::wstring locked = LockedBehind(ObjectOf(e.casterId), e.kind);
    if (!locked.empty()) return T(P::NotBoughtNeeds) + locked;
    char code[1200];
    sprintf_s(code,
              "local me = Find_Player('local') for _, o in ipairs(Find_All_Objects_Of_Type(me)) do "
              "if o.Get_Object_ID() == %lld then local s = '' "
              "local ok, a = pcall(o.Is_Ability_Active, '%s') if ok and a then s = 'on' end "
              "local ok2, rd = pcall(o.Is_Ability_Ready, '%s') if ok2 and rd then return s .. 'ready' end "
              "return s .. 'wait' end end return 'gone'",
              e.casterId, e.ability.c_str(), e.ability.c_str());
    LuaRunIn(L, code, r);
    if (r == "gone") return T(P::TheUnitIsGone);
    std::wstring s;
    if (r.find("on") == 0) s = T(P::On);
    if (r.find("ready") != std::string::npos) return s + T(P::Ready);
    return s + T(P::Recharging);
}

std::wstring Line(const Entry& e) {
    std::wstring s = e.text + L", " + e.caster + L", " + StateOf(e);
    const Aim* a = AimOf(e.ability);
    if (a) s += a->mode == 'f' ? T(P::OnAnOwnUnit) : T(P::OnAnEnemy);
    return s;
}

void Close(bool speak) {
    g_open = false;
    if (speak) Say(T(P::AbilitiesClosed));
}

void Open() {
    std::string mode;
    LuaGameState(mode);
    if (mode != "Land" && mode != "Space") {
        Say(T(P::AbilitiesWorkInABattle));
        return;
    }
    if (SelectionCount() <= 0) {
        Say(T(P::NothingIsSelectedSelectAHero));
        return;
    }
    g_entries = ReadEntries();
    if (g_entries.empty()) {
        Say(T(P::TheSelectionHasNoAbilities));
        return;
    }
    g_open = true;
    g_lastKey = GetTickCount();
    g_index = 0;
    Say(T(P::Abilities) + std::to_wstring(g_entries.size()) + L". " + Line(g_entries[0]) +
        T(P::EnterUse));
}

// The cast, in Lua: the target is chosen there with the same rules as the menu says.
void Cast() {
    if (g_entries.empty()) return;
    const Entry& e = g_entries[g_index];
    const Aim* aim = AimOf(e.ability);
    std::string mode, r;
    void* L = LuaGameState(mode);
    if (!L) return;
    std::wstring locked = LockedBehind(ObjectOf(e.casterId), e.kind);
    if (!locked.empty()) {
        Say(e.text + T(P::FirstBuy) + locked + T(P::OnTheBlackMarket));
        return;
    }
    float range = e.radius > 0 ? e.radius : 0;
    float def = mode == "Space" ? 3500.0f : 700.0f;  // "in view": around the caster
    if (range < def) range = def;
    char head[1200];
    sprintf_s(head,
              "local me = Find_Player('local') local cid = %lld local name = '%s' local aim = '%c' "
              "local cats = '%s' local range = %.0f ",
              e.casterId, e.ability.c_str(), aim ? aim->mode : 's', (aim && !e.mask) ? aim->cats : "", range);
    std::string code = std::string(head) + R"LUA(
local c = nil
for _, o in ipairs(Find_All_Objects_Of_Type(me)) do if o.Get_Object_ID() == cid then c = o end end
if not c then return 'gone' end
local ok, ready = pcall(c.Is_Ability_Ready, name)
-- In space battles Is_Ability_Ready stayed false all the time for ships that have the ability
-- (Interceptor IV Full Salvo, Skipray Sensor Jamming; 2026-11-29), so there the game decides.
if ok and not ready and Get_Game_Mode() ~= 'Space' then return 'wait' end
if aim == 's' then
  local on = false
  local ok2, a = pcall(c.Is_Ability_Active, name)
  if ok2 and a then on = true end
  c.Activate_Ability(name, not on)
  if on then return 'off' end
  return 'on'
end
local cx, cy = c.Get_Position().Get_XYZ()
local function fits(o)
  if cats == '' then return true end
  for cat in string.gfind(cats, '[^,]+') do if o.Is_Category(cat) then return true end end
  return false
end
local rows, seen = {}, {}
for _, cat in ipairs({'SpaceHero','LandHero','Capital','Frigate','Corvette','Bomber','Fighter','Transport','Super',
                      'Infantry','Vehicle','Air','Structure'}) do
  local l = Find_All_Objects_Of_Type(cat)
  if l then for i = 1, table.getn(l) do
    local o = l[i]
    local id = o.Get_Object_ID()
    if not seen[id] then
      seen[id] = true
      local owner = o.Get_Owner()
      local good = false
      if aim == 'e' then good = owner.Is_Enemy(me) else good = owner == me and id ~= cid end
      local tn = o.Get_Type().Get_Name()
      local x, y, z = o.Get_Position().Get_XYZ()
      local d = (x - cx) * (x - cx) + (y - cy) * (y - cy)
      if good and z > -2000 and d <= range * range and fits(o) and not string.find(tn, '_PAD') and
         not string.find(tn, 'HARDPOINT') then
        local n = native('typetext', o.Get_Type())
        if n == '' then n = tn end
        table.insert(rows, id .. ';' .. native('typeptr', o.Get_Type()) .. ';' .. d .. ';' .. (o.Get_Health() or 1) .. ';' .. n)
      end
    end
  end end
end
return 'list' .. string.char(10) .. table.concat(rows, string.char(10))
)LUA";  // the game's state has no math library: square roots are taken here
    if (!LuaRunIn(L, code, r)) r = "error";
    if (r.rfind("list", 0) == 0) {  // choose the target here: the type's category mask against the ability's
        long long cur = ScannerCurrentEnemyId(), bestId = 0;
        double bestScore = 0, bestD2 = 0;
        std::wstring bestName;
        size_t p = r.find('\n');
        while (p != std::string::npos && p + 1 < r.size()) {
            size_t q = r.find('\n', p + 1);
            std::string row = r.substr(p + 1, q == std::string::npos ? std::string::npos : q - p - 1);
            p = q;
            size_t a = row.find(';'), b = row.find(';', a + 1), c = row.find(';', b + 1), d = row.find(';', c + 1);
            if (d == std::string::npos) continue;
            long long id = _atoi64(row.substr(0, a).c_str());
            uintptr_t tp = (uintptr_t)strtoull(row.substr(a + 1, b - a - 1).c_str(), nullptr, 16);
            double d2 = atof(row.substr(b + 1, c - b - 1).c_str()), hp = atof(row.substr(c + 1, d - c - 1).c_str());
            if (e.mask && !(Rd<unsigned long long>(tp + 0x1648) & e.mask)) continue;  // GameObjectTypeClass CategoryMask
            double score = aim && aim->mode == 'f' ? hp * 1e9 + d2 : d2;
            if (aim && aim->mode == 'e' && id == cur) score = -1;
            if (!bestId || score < bestScore) {
                bestId = id, bestScore = score, bestD2 = d2;
                bestName = Widen(row.substr(d + 1).c_str());
            }
        }
        if (!bestId) {
            r = "none";
        } else {
            // Built as a string: a fixed buffer was too small for it and sprintf_s ended the game
            // (crash 2026-11-29 07:28, 0xc0000409 in the core).
            std::string cast =
                "local me = Find_Player('local') local c, t = nil, nil "
                "for _, o in ipairs(Find_All_Objects_Of_Type(me)) do if o.Get_Object_ID() == " +
                std::to_string(e.casterId) +
                " then c = o end end "
                "local function find(l) if l then for i = 1, table.getn(l) do if l[i].Get_Object_ID() == " +
                std::to_string(bestId) +
                " then return l[i] end end end end "
                "for _, cat in ipairs({'SpaceHero','LandHero','Capital','Frigate','Corvette','Bomber','Fighter',"
                "'Transport','Super','Infantry','Vehicle','Air','Structure'}) do t = t or find(Find_All_Objects_Of_Type(cat)) end "
                "if not c or not t then return 'gone' end c.Activate_Ability('" + e.ability + "', t) return 'ok'";
            std::string r2;
            LuaRunIn(L, cast, r2);
            r = r2 == "ok" ? "target;" + Utf8(bestName) + ";" + std::to_string(bestD2) : r2;
        }
    }

    LogLine(L"abilities: cast " + Widen(e.ability.c_str()) + L" -> " + Widen(r.c_str()));
    if (r == "gone") Say(e.caster + T(P::TheUnitIsGone2));
    else if (r == "wait") Say(e.text + T(P::StillRecharging));
    else if (r == "on") Say(e.text + T(P::On2));
    else if (r == "off") Say(e.text + T(P::Off));
    else if (r == "none")
        Say(e.text + (aim && aim->mode == 'f' ? T(P::NoOwnUnitNearbyToUse) : T(P::NoSuitableEnemyNearby)));
    else if (r.rfind("target;", 0) == 0) {
        size_t a = r.find(';', 7);
        std::wstring who = Widen(r.substr(7, a - 7).c_str());
        std::wstring d;
        if (a != std::string::npos) d = std::to_wstring((long long)std::sqrt(atof(r.substr(a + 1).c_str())));
        Say(e.text + T(P::On3) + who + (d.empty() ? L"" : L", " + d));
    } else {
        Say(e.text + T(P::TheGameDidNotTakeThe));
    }
}

}  // namespace

bool AbilitiesHandleKey(UINT msg, WPARAM vk, LPARAM lp) {
    if (msg != WM_KEYDOWN && msg != WM_KEYUP) return false;
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0, alt = GetKeyState(VK_MENU) < 0;
    if (alt || ctrl) return false;
    if (g_open && GetTickCount() - g_lastKey > 15000) {
        g_open = false;
        Say(T(P::AbilitiesClosed));
    }
    if (!g_open) {
        if (vk != VK_OEM_7 || shift) return false;
        if (msg == WM_KEYDOWN && !(lp & (1 << 30))) Open();
        return true;
    }
    if (vk != VK_UP && vk != VK_DOWN && vk != VK_RETURN && vk != VK_HOME && vk != VK_ESCAPE && vk != VK_OEM_7 &&
        vk != VK_NEXT && vk != VK_PRIOR)
        return false;
    if (msg == WM_KEYUP) return true;
    g_lastKey = GetTickCount();
    int n = (int)g_entries.size();
    switch (vk) {
    case VK_UP: case VK_PRIOR: if (n) { g_index = (g_index - 1 + n) % n; Say(Line(g_entries[g_index])); } break;
    case VK_DOWN: case VK_NEXT: if (n) { g_index = (g_index + 1) % n; Say(Line(g_entries[g_index])); } break;
    case VK_HOME: if (n) Say(Line(g_entries[g_index])); break;
    case VK_RETURN: if (!(lp & (1 << 30))) Cast(); break;
    case VK_ESCAPE: case VK_OEM_7: Close(true); break;
    }
    return true;
}

std::wstring AbilitiesText() {
    std::wstring out;
    RunOnGameThread([&] {
        for (const Entry& e : ReadEntries()) out += L"  " + Line(e) + L" (" + Widen(e.ability.c_str()) + L")\n";
        if (out.empty()) out = L"no abilities in the selection\n";
    }, 10000);
    return out;
}

bool AbilitiesKey(unsigned vk) {
    bool r = false;
    RunOnGameThread([&] { r = AbilitiesHandleKey(WM_KEYDOWN, vk, 1); }, 10000);
    return r;
}

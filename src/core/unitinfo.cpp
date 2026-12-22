// What a unit is: the game's own encyclopedia data of a GameObjectTypeClass, spoken on End in the
// build menu (F2) and the reserve (F3).
//
// Offsets (release build) from the game's XML tag table for object types (each entry: tag name
// pointer, parser kind, field offset; dumped 2026-11-29 to research/gameobjecttype_tags_foc.txt,
// table near RVA 0xA2C000), matching the debug PDB minus 0x40:
//   Text_ID +0x120 (string)            Max_Speed +0x37C (float)
//   Tactical_Health +0xDCC (float)     Shield_Points +0xDD4 (float)
//   Company_Units +0x950, Squadron_Units +0x970 (MultiNameReferenceClass)
//   Encyclopedia_Text +0x1880 (DynamicVectorClass<std::string> of text keys)
//   Encyclopedia_Unit_Class +0x18B0 (string, a text key)
//   Encyclopedia_Good_Against +0x1938, Encyclopedia_Vulnerable_To +0x1950 (vectors of type names)
//   Population_Value +0x2124 (int)
// DynamicVectorClass: vtable, array +8, count +0x10. std::string stride 0x20.
// MultiNameReferenceClass: a DynamicVectorClass of {char* name, GameObjectTypeClass* type}.
// XML (config.meg, 2026-11-29): Rebel_X-Wing_Squadron has Encyclopedia_Text TEXT_TOOLTIP_X_WING,
// class TEXT_ENCYCLOPEDIA_CLASS_FIGHTER, good against TIE_Fighter TIE_Bomber TIE_Prototype; its
// five X-Wing members carry Tactical_Health 60, Shield_Points 20, Max_Speed 4.0.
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

std::string Trim(std::string s) {
    size_t b = s.find_first_not_of(" \t\r\n"), e = s.find_last_not_of(" \t\r\n");
    return b == std::string::npos ? std::string() : s.substr(b, e - b + 1);
}

std::wstring KeyText(const std::string& raw) {
    std::string key = Trim(raw);
    std::wstring t;
    if (key.empty() || !GameText(key, t)) return L"";
    while (!t.empty() && (t.back() == L' ' || t.back() == L'\n' || t.back() == L'\r')) t.pop_back();
    return t;
}

std::wstring Display(uintptr_t type) {
    std::string key, name;
    ReadStdString(type + 0x120, key);
    std::wstring t = KeyText(key);
    if (!t.empty()) return t;
    ReadStdString(type + 0xF8, name);
    return Widen(name.c_str());
}

std::vector<std::string> Strings(uintptr_t vec) {
    std::vector<std::string> out;
    uintptr_t arr = Rd<uintptr_t>(vec + 8);
    int n = Rd<int>(vec + 0x10);
    for (int i = 0; arr && i < n && i < 32; ++i) {
        std::string s;
        if (ReadStdString(arr + (uintptr_t)i * 0x20, s)) {
            s = Trim(s);
            if (!s.empty()) out.push_back(s);
        }
    }
    return out;
}

// A type by its XML name, from the type manager's table (names compared without case).
uintptr_t TypeByName(const std::string& name) {
    uintptr_t arr = Rd<uintptr_t>(A(G->typeManager) + 0x30);
    int n = Rd<int>(A(G->typeManager) + 0x38);
    for (int i = 0; arr && i < n && i < 100000; ++i) {
        uintptr_t t = Rd<uintptr_t>(arr + (uintptr_t)i * 8);
        std::string s;
        if (t && ReadStdString(t + 0xF8, s) && _stricmp(s.c_str(), name.c_str()) == 0) return t;
    }
    return 0;
}

std::wstring Names(uintptr_t vec) {
    std::wstring out;
    std::vector<std::wstring> seen;
    for (const std::string& n : Strings(vec)) {
        uintptr_t t = TypeByName(n);
        std::wstring d = t ? Display(t) : Widen(n.c_str());
        bool dup = false;
        for (const std::wstring& s : seen) dup |= s == d;
        if (dup || d.empty()) continue;
        seen.push_back(d);
        out += (out.empty() ? L"" : L", ") + d;
    }
    return out;
}

std::wstring Num(float v) {
    wchar_t b[32];
    if (std::fabs(v - std::round(v)) < 0.05f) swprintf(b, 32, L"%d", (int)std::lround(v));
    else swprintf(b, 32, L"%.1f", v);
    return b;
}

// Members of a squadron or company: {type, how many}, in list order.
std::vector<std::pair<uintptr_t, int>> Members(uintptr_t type) {
    std::vector<std::pair<uintptr_t, int>> out;
    for (uintptr_t off : {(uintptr_t)0x970, (uintptr_t)0x950}) {
        uintptr_t arr = Rd<uintptr_t>(type + off + 8);
        int n = Rd<int>(type + off + 0x10);
        for (int i = 0; arr && i < n && i < 64; ++i) {
            uintptr_t m = Rd<uintptr_t>(arr + (uintptr_t)i * 16 + 8);
            if (!m) continue;
            bool found = false;
            for (auto& p : out)
                if (p.first == m) { ++p.second; found = true; }
            if (!found) out.push_back({m, 1});
        }
        if (!out.empty()) break;
    }
    return out;
}

std::wstring Stats(uintptr_t t) {
    std::wstring s;
    float hp = Rd<float>(t + 0xDCC), sh = Rd<float>(t + 0xDD4), sp = Rd<float>(t + 0x37C);
    if (hp > 0 && hp < 1e7f) s += T(P::Health) + Num(hp);
    if (sh > 0 && sh < 1e7f) s += (s.empty() ? L"" : L", ") + std::wstring(T(P::Shields2)) + Num(sh);
    if (sp > 0 && sp < 1000) s += (s.empty() ? L"" : L", ") + std::wstring(T(P::Speed)) + Num(sp);
    return s;
}

}  // namespace

// Mods dress their encyclopedia texts with rules ("====TRAITS====", Fall of the Republic,
// 2026-11-30): runs of = - _ * ~ # (three or more) become a sentence break, so the screen reader
// says "TRAITS." instead of a string of symbols.
std::wstring Tidy(const std::wstring& s) {
    std::wstring o;
    for (size_t i = 0; i < s.size();) {
        wchar_t c = s[i];
        size_t j = i;
        while (j < s.size() && s[j] == c) ++j;
        if ((c == L'=' || c == L'-' || c == L'_' || c == L'*' || c == L'~' || c == L'#') && j - i >= 3) {
            while (!o.empty() && o.back() == L' ') o.pop_back();
            if (!o.empty() && o.back() != L'.' && o.back() != L':') o += L'.';
            o += L' ';
            while (j < s.size() && s[j] == L' ') ++j;
        } else {
            o.append(s, i, j - i);
        }
        i = j;
    }
    while (!o.empty() && (o.back() == L' ' || o.back() == L'.')) o.pop_back();
    while (!o.empty() && (o.front() == L' ' || o.front() == L'.')) o.erase(0, 1);
    return o;
}


std::wstring UnitInfo(uintptr_t type) {
    if (!type) return L"";
    std::wstring out = Display(type);
    std::string cls;
    if (ReadStdString(type + 0x18B0, cls)) {
        std::wstring c = KeyText(cls);
        if (!c.empty()) out += L". " + c;
    }
    std::wstring text;
    for (const std::string& k : Strings(type + 0x1880)) {
        std::wstring t = KeyText(k);
        if (!t.empty()) text += (text.empty() ? L"" : L" ") + t;
    }
    if (!text.empty()) out += L". " + Tidy(text);
    std::wstring good = Names(type + 0x1938), weak = Names(type + 0x1950);
    if (!good.empty()) out += T(P::StrongAgainst) + good;
    if (!weak.empty()) out += T(P::WeakAgainst) + weak;
    std::wstring own = Stats(type);
    auto members = Members(type);
    if (!own.empty()) out += L". " + own;
    if (!members.empty()) {
        int total = 0;
        for (auto& p : members) total += p.second;
        std::wstring m;
        for (auto& p : members) {
            std::wstring st = Stats(p.first);
            m += (m.empty() ? L"" : L"; ") + Display(p.first) + (p.second > 1 ? L", " + std::to_wstring(p.second) + T(P::Units) : L"") +
                 (st.empty() ? L"" : L": " + st);
        }
        out += T(P::InTheCompany) + std::to_wstring(total) + L": " + m;
    }
    int pop = Rd<int>(type + 0x2124);
    if (pop > 0 && pop < 100) out += T(P::PlacesTakenInTheArmy) + std::to_wstring(pop);
    LogLine(L"unitinfo: " + out);
    return out;
}

// Dev server: "unit NAME1 NAME2 ...", the same text for types named as in the XML.
std::wstring UnitInfoByName(const std::string& names) {
    std::wstring out;
    size_t p = 0;
    while (p < names.size()) {
        size_t e = names.find(' ', p);
        std::string n = names.substr(p, e == std::string::npos ? std::string::npos : e - p);
        p = e == std::string::npos ? names.size() : e + 1;
        if (n.empty()) continue;
        uintptr_t t = TypeByName(n);
        out += Widen(n.c_str()) + L" = " + (t ? UnitInfo(t) : std::wstring(L"(no such type)")) + L"\n";
    }
    return out;
}

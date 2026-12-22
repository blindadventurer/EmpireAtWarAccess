// The game's text table (TheGameText, GameTextClass, the loaded MasterTextFile of the game or
// mod), read directly: +0x00 Initialized, +0x04 TotalStrings, +0x10 TextStringData (wstring[]),
// +0x18 TextIDData (string[]). The index is rebuilt when the table changes (a mod or language).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mutex>
#include <string>
#include <unordered_map>
#include "core.h"
#include "gameaddr.h"
#include "memtools.h"
#include "text.h"
#include "../lang.h"
#include "../log.h"
#include "../memory.h"

namespace {

constexpr uintptr_t kTheGameText = 0xA7BC58;  // FoCAPI rvas.h, checked live (Initialized, count)
std::mutex g_lock;
std::unordered_map<std::string, uint32_t> g_index;
uintptr_t g_strings = 0, g_ids = 0;
uint32_t g_count = 0;

std::string Upper(std::string s) {
    for (auto& c : s) c = (char)toupper((unsigned char)c);
    return s;
}

// Russian text in the game (the 1C localization, a translated mod) makes the mod speak Russian on a
// Windows in any language: most of 200 strings taken evenly from the table are Cyrillic.
void LanguageFromText(uintptr_t strings, uint32_t count) {
    if (!LangAuto()) return;
    int texts = 0, cyrillic = 0;
    uint32_t step = count > 200 ? count / 200 : 1;
    for (uint32_t i = 0; i < count; i += step) {
        std::wstring s;
        if (!ReadStdWString(strings + (uintptr_t)i * 32, s) || s.empty()) continue;
        bool letters = false, cyr = false;
        for (wchar_t c : s) {
            if (c >= 0x400 && c < 0x500) cyr = true;
            else if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')) letters = true;
        }
        if (cyr || letters) ++texts;
        if (cyr) ++cyrillic;
    }
    if (texts > 0) LangSetRussian(cyrillic * 2 > texts || PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN);
}

bool Refresh() {
    uintptr_t t = g_api->gameBase + G->gameText;
    uint8_t init = 0;
    uint32_t count = 0;
    uintptr_t strings = 0, ids = 0;
    if (!SafeRead(t, &init, 1) || !init || !SafeRead(t + 4, &count, 4) || !ReadPtr(t + 0x10, strings) ||
        !ReadPtr(t + 0x18, ids) || count == 0 || count > 2000000)
        return false;
    if (strings == g_strings && ids == g_ids && count == g_count) return true;
    g_index.clear();
    g_index.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        std::string id;
        if (ReadStdString(ids + (uintptr_t)i * 32, id) && !id.empty()) g_index.emplace(Upper(id), i);
    }
    g_strings = strings;
    g_ids = ids;
    g_count = count;
    LanguageFromText(strings, count);
    LogLine(L"text: indexed " + std::to_wstring(g_index.size()) + L" of " + std::to_wstring(count) + L" game strings");
    return true;
}

}  // namespace

bool GameText(const std::string& key, std::wstring& out) {
    std::lock_guard<std::mutex> l(g_lock);
    if (!Refresh()) return false;
    auto it = g_index.find(Upper(key));
    if (it == g_index.end()) return false;
    return ReadStdWString(g_strings + (uintptr_t)it->second * 32, out);
}

std::wstring Translate(const std::wstring& s) {
    if (s.size() < 6 || s.compare(0, 5, L"TEXT_") != 0) return s;
    std::string key;
    for (wchar_t c : s) key += (char)c;
    std::wstring out;
    return GameText(key, out) && !out.empty() ? out : s;
}

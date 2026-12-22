#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "lang.h"
#include "log.h"

namespace {
struct Phrase {
    const wchar_t* ru;
    const wchar_t* en;
};
const Phrase kPhrases[] = {
#define PHRASE(id, ru, en) {ru, en},
#include "phrases.inc"
#undef PHRASE
};
volatile bool g_russian = false;
bool g_auto = true;
}  // namespace

const wchar_t* T(P id) {
    int i = (int)id;
    if (i < 0 || i >= (int)P::kCount) return L"";
    return g_russian ? kPhrases[i].ru : kPhrases[i].en;
}

bool LangRussian() { return g_russian; }
bool LangAuto() { return g_auto; }

void LangSetRussian(bool on) {
    if (!g_auto || g_russian == on) return;
    g_russian = on;
    LogLine(std::wstring(L"language: ") + (on ? L"ru" : L"en") + L" (from the game's text)");
}

void LangInit(const std::wstring& modDir) {
    char b[16] = {};
    HANDLE f = CreateFileW((modDir + L"\\language.txt").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD got = 0;
        ReadFile(f, b, sizeof b - 1, &got, nullptr);
        CloseHandle(f);
    }
    std::string s = b;
    bool ru = s.rfind("ru", 0) == 0, en = s.rfind("en", 0) == 0;
    g_auto = !ru && !en;
    g_russian = g_auto ? PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN : ru;
    LogLine(std::wstring(L"language: ") + (g_russian ? L"ru" : L"en") + (g_auto ? L" (auto)" : L" (chosen)"));
}

const wchar_t* PluralForm(long long n, P one, P few, P many) {
    if (!g_russian) return T(n == 1 ? one : many);
    if (n % 10 == 1 && n % 100 != 11) return T(one);
    if (n % 10 >= 2 && n % 10 <= 4 && (n % 100 < 12 || n % 100 > 14)) return T(few);
    return T(many);
}

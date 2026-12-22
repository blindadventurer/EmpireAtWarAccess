#pragma once
#include <string>

// The mod's own phrases in Russian and English (phrases.inc). The game itself has no Russian among
// its languages, so the mod has a setting: scripts\EawAccess\language.txt holds "ru", "en" or "auto"
// (no file = auto; the launcher writes it). Auto: Russian on a Russian Windows or when the game's
// text is Russian (the 1C localization replaces the English files, so the game still says ENGLISH),
// else English.
enum class P : int {
#define PHRASE(id, ru, en) id,
#include "phrases.inc"
#undef PHRASE
    kCount
};

const wchar_t* T(P id);

void LangInit(const std::wstring& modDir);  // reads the setting; before the first phrase
bool LangRussian();
bool LangAuto();                 // the setting is auto
void LangSetRussian(bool on);    // auto only: what the game's text turned out to be
// The word form for n: Russian one / few / many (1 строка, 2 строки, 5 строк), English one / many.
const wchar_t* PluralForm(long long n, P one, P few, P many);

#pragma once
#include <string>

// Looks up a text key (TEXT_...) in the game's loaded text table.
bool GameText(const std::string& key, std::wstring& out);
// Runs of = - _ * ~ # (3+) become a sentence break (mods decorate texts with them). unitinfo.cpp
std::wstring Tidy(const std::wstring& s);
// An untranslated text key ("TEXT_MAIN_MENU") or a layout placeholder ("Name 3",
// "current planet name") that a mod left in a dialog. menu.cpp
bool IsPlaceholderText(const std::wstring& s);
// s itself, or its game text when s is a TEXT_ key.
std::wstring Translate(const std::wstring& s);

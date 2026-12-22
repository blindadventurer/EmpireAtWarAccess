// F1: the mod's keys for where the player is now (menu, galactic map, land or space battle).
// The game binds nothing to F1 (default keys: F5 quick load, F6 quick save, F12 screenshot).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>
#include "core.h"
#include "../lang.h"
#include "menu.h"

namespace {

const P kMenu = P::MenuUpAndDownArrowsAll;

const P kGalactic = P::GalacticMapPageDownAndPageUpPlanets;

const P kBattle = P::BattlePageDownAndPageUpObjectsCtrl;

}  // namespace

bool HelpHandleKey(UINT msg, WPARAM vk, LPARAM lp) {
    if (vk != VK_F1 || (msg != WM_KEYDOWN && msg != WM_KEYUP)) return false;
    if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0 || GetKeyState(VK_SHIFT) < 0) return false;
    if (msg == WM_KEYUP || (lp & (1 << 30))) return true;
    std::string mode;
    LuaGameState(mode);
    if (MenuIsOpen()) Say(T(kMenu));
    else if (mode == "Galactic") Say(T(kGalactic));
    else if (mode == "Land" || mode == "Space") Say(T(kBattle));
    else Say(T(kMenu));
    return true;
}

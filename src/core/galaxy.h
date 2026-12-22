#pragma once
#include <string>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

// Galactic planet navigation and the build menu (F2). Game thread.
bool GalaxyHandleKey(UINT msg, WPARAM vk, LPARAM lp);
bool GalaxyKey(unsigned vk, bool ctrl, bool shift);  // dev server: a key press without real modifiers
std::wstring GalaxyText();                           // dev server: planets and what the selected one builds
bool SendMoveObjectToObject(int objectId, int targetId);  // game thread: the drag-onto-planet order
bool ReserveHandleKey(UINT msg, WPARAM vk, LPARAM lp);  // F3: land reinforcements (reserve.cpp, game thread)
bool ReserveKey(unsigned vk);  // dev server
std::wstring ReserveText();  // dev server: the reserve and the landing point
void GalaxyPumpMoves();  // game thread, every second: drives the fleets sent by the mod jump by jump
int ReserveCount();  // companies waiting to land (skirmish reserve, or the orbit in a campaign battle)
std::wstring UnitInfo(uintptr_t type);  // unitinfo.cpp: the type's encyclopedia text, class, good against, vulnerable to, stats
std::wstring UnitInfoByName(const std::string& names);  // dev server "unit NAME..."

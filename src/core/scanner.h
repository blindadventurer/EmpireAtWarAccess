#pragma once
#include <cstdint>
#include <string>
#include <vector>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

// Key messages for the scanner (PageUp/PageDown/Home/End with Ctrl/Shift). Game thread.
bool ScannerHandleKey(UINT msg, WPARAM vk, LPARAM lp);
// The scanner action of a key press (dev server too). Game thread.
bool ScannerKey(unsigned vk, bool ctrl, bool shift);
std::wstring ScannerText();  // dev server: every object as the scanner sees it
long long ScannerCurrentOwnId();  // the scanner's current object when it is own, else 0
std::string ScannerCurrentOwnType();  // its internal type name, "" if none
bool ScannerSelectCurrentQuiet();      // selects it (game thread), no speech
std::string ScannerCurrentType();   // the current object's internal type name, any owner
uintptr_t ScannerCurrentPointer();  // its GameObjectClass* (game thread), 0 if gone
bool ScannerCurrentIsOwnNow();      // its owner is the local player, read now (game thread)
DWORD ScannerLastUseTick();
long long ScannerCurrentEnemyId();  // the scanner's current object when it is an enemy, else 0
bool ScannerGameSelect(uintptr_t obj);  // the game's own select of one object (game thread)          // GetTickCount of the last scanner key
void ScannerFocusEnemy(long long id);
void ScannerWatchTick();   // once a second: guard after a Delete / Ctrl+End order (game thread)
void ScannerCancelWatch(); // another order replaces it  // the scanner stands on this enemy (the last attacker)

// A mission goal (helper.cpp): an object the story highlights or an open objective names.
struct GoalInfo {
    long long id = 0;
    std::wstring display, where;  // where: "1200, север"
    std::string rel, cat;         // rel: own, enemy, other
    double dist = 0, z = 0;
};
std::vector<GoalInfo> ScannerGoals();  // game thread

#pragma once
#include <functional>
#include <string>
#include <vector>
#include "../loader_api.h"

// The loader's interface, valid between CoreStart and CoreStop.
extern const LoaderApi* g_api;

void Say(const std::wstring& text, bool interrupt = true);
// Development mode (devmode.cpp): quiet speech, the game running in the background, game sound muted.
bool DevModeOn();
void DevModeLoad();
void DevModeSet(bool on);
void DevModeTick();                    // watcher thread, about once a second
bool DevModeKey(UINT msg, WPARAM vk);  // the player's physical key ends it
void DevModeKeysFromDev(DWORD ms);     // the dev server sends keys for ms: they do not end the mode
// Mission objectives (objectives.cpp, Russian Ъ). Game thread.
bool ObjectivesHandleKey(UINT msg, WPARAM vk, LPARAM lp);
std::vector<std::wstring> OpenObjectiveTexts();
void SetStoryRecap(const std::wstring& text);  // the galactic story summary as last shown
std::wstring StoryRecap();
bool IsGoalPlanet(const std::wstring& planet);  // named by an open objective or the story summary
std::wstring ObjectivesText();  // dev server
std::wstring ScoreText();  // "Очки победы: мы 120 из 800; ..." or "" (objectives.cpp)
void ScoreTeamTick();      // game thread: learns the local player's team once a score is seen
void ScoreReset();         // a new battle
void SubtitlesTick();  // watcher thread: speaks new on-screen story / tutorial texts
void CrawlTick();      // watcher thread: speaks a story movie's opening crawl once
void SubtitleLine(const wchar_t* text);
std::wstring LastHint();  // the game's last "HINT: ..." line, "" if none  // an advisor / story text the game is showing (game thread)
bool SubtitlesHandleKey(UINT msg, WPARAM vk, LPARAM lp);  // Ctrl+Ъ toggles it
// The mission helper (helper.cpp, Shift+Ъ in a battle). Game thread.
bool HelperHandleKey(UINT msg, WPARAM vk, LPARAM lp);
bool HelperKey(unsigned vk, bool shift);  // dev server
// F1: the mod's keys for the current screen (help.cpp). Game thread.
bool HelpHandleKey(UINT msg, WPARAM vk, LPARAM lp);
// The ability menu (abilities.cpp, Russian Э). Game thread.
bool AbilitiesHandleKey(UINT msg, WPARAM vk, LPARAM lp);
std::wstring AbilitiesText();  // dev server: the selection's abilities
bool AbilitiesKey(unsigned vk);  // dev server

// Runs fn on the game thread (the window's thread) and waits up to timeoutMs for it.
// Returns false if it did not run in time (it is then dropped, never run late).
bool RunOnGameThread(const std::function<void()>& fn, DWORD timeoutMs = 5000);
// While the core stops (game thread): runs the jobs other threads are waiting on, so none of them
// is left blocked inside this DLL when it is freed (crash 2026-11-29 07:09, ntdll, on a reload).
void CoreDrainJobs();

// Lua (lua.cpp). Runs a chunk in a live game Lua state on the game thread; the answer lists the
// returned values as text, or the Lua error. stateSerial 0 = the newest live state.
std::wstring LuaRun(int stateSerial, const std::string& code);
std::wstring LuaStatesText();
// Game thread: runs code in state L (the harness: returns the values as tab-separated text).
bool LuaRunIn(void* L, const std::string& code, std::string& out);
// Game thread: a live state carrying the game's commands, and the game mode it reports.
void* LuaGameState(std::string& mode);
double GameTime();  // game thread: the game's clock in seconds, -1 if unknown
// Any thread: true once the game's clock passed since + seconds (false if it stays paused).
bool WaitGameTime(double since, double seconds, DWORD timeoutMs);

// Dev server (devserver.cpp): 127.0.0.1 only, dev builds only.
void DevServerStart();
void DevServerStop();
void BattleOutcomeTick();  // objectives.cpp: says how a battle ended on the way back to the galactic map
bool TrainingHandleKey(UINT msg, WPARAM vk, LPARAM lp);  // training.cpp: Ctrl+Shift+F9
void TrainingTick();  // training.cpp: once a second, game thread
std::wstring TrainingKey(const std::wstring& k);  // dev server

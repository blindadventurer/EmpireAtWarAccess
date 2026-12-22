// Mission objectives, read from the game's own story mode (battles and the galactic map).
//   Ъ (], VK_OEM_6; the game binds only Alt+]): the open objectives with their state;
//   Shift+Ъ: every objective, finished and failed ones too.
//
// Release facts (live 2026-11-29, Zann campaign mission 1): the active GameModeClass (+B15418)
// holds its StoryModeClass at +0xA0 (debug Get_Story_Mode) and the ObjectiveList at +0x158
// (StoryModeClass +0xB8): DynamicVectorClass<ObjectiveStruct>: array +0x160, count +0x168,
// CurrentObjective +0x170. ObjectiveStruct, 0x50 bytes: +0x00 text key (std::string,
// "TEXT_UW_ACT01_M01_GOAL_01"), +0x20 display text (std::wstring, "Tyber Zann must survive."),
// +0x40 status (0 open; 1 done: StoryModeClass::Objective_Completed writes 1; 2 failed:
// Objective_Failed writes 2), +0x44 suggestion, +0x48 number.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>
#include <vector>
#include <map>
#include <regex>
#include "core.h"
#include "../lang.h"
#include "gameaddr.h"
#include "memtools.h"
#include "text.h"
#include "menu.h"
#include "../log.h"
#include "../memory.h"

namespace {

uintptr_t A(uintptr_t rva) { return g_api->gameBase + rva; }

template <class T> T Rd(uintptr_t a) {
    T v{};
    SafeRead(a, &v, sizeof v);
    return v;
}

}  // namespace

struct Objective {
    std::wstring text;
    int status = 0, number = 0;
    bool suggestion = false;
};

std::vector<Objective> ReadObjectives() {
    std::vector<Objective> out;
    uintptr_t mode = Rd<uintptr_t>(A(G->activeMode));
    if (!mode) return out;
    uintptr_t arr = Rd<uintptr_t>(mode + 0x160);
    int n = Rd<int>(mode + 0x168);
    if (!arr || n <= 0 || n > 64) return out;
    for (int i = 0; i < n; ++i) {
        uintptr_t e = arr + (uintptr_t)i * 0x50;
        Objective o;
        ReadStdWString(e + 0x20, o.text);
        if (o.text.empty()) {
            std::string key;
            ReadStdString(e, key);
            if (!key.empty()) GameText(key, o.text);
        }
        o.status = Rd<int>(e + 0x40);
        o.suggestion = Rd<uint8_t>(e + 0x44) != 0;
        o.number = Rd<int>(e + 0x48);
        if (!o.text.empty()) out.push_back(o);
    }
    return out;
}

// Leaving a battle: a lost story battle (a corruption mission whose hero died) goes straight back to
// the galactic map with no window, so the mod says how it ended, from the objectives last seen in
// the battle (one failed: lost; all done: won). Game thread, about once a second.
void BattleOutcomeTick() {
    static std::string s_last;
    static int s_failed = 0, s_open = 0, s_done = 0;
    std::string mode;
    LuaGameState(mode);
    if (mode.empty()) return;
    if (mode == "Land" || mode == "Space") {
        std::vector<Objective> list = ReadObjectives();
        if (!list.empty()) {
            s_failed = s_open = s_done = 0;
            for (const Objective& o : list) {
                if (o.suggestion) continue;
                if (o.status == 2) ++s_failed;
                else if (o.status == 1) ++s_done;
                else ++s_open;
            }
        }
    } else if (mode == "Galactic" && (s_last == "Land" || s_last == "Space")) {
        // "X must survive" stays open to the end of a won battle (Honoghr, 2026-11-29), so any
        // done objective and none failed counts as won.
        std::wstring r = s_failed ? T(P::BattleLost) : s_done ? T(P::BattleWon) : T(P::BattleOver);
        LogLine(L"battle outcome: " + r);
        // the battle end window, when the game shows one, already says won or lost
        if (!MenuIsOpen()) Say(r + L".");
        s_failed = s_open = s_done = 0;
    }
    s_last = mode;
}

// The open objectives' texts (the scanner's "цели" matches object names against them).
std::vector<std::wstring> OpenObjectiveTexts() {
    std::vector<std::wstring> out;
    for (const Objective& o : ReadObjectives())
        if (o.status == 0) out.push_back(o.text);
    return out;
}

namespace {
std::wstring g_recap;
}  // namespace
std::wstring g_lastTask;  // the game's last "TASK: ..." line (the galactic story keeps its goals in the holocron)
namespace {
}  // namespace

void SetStoryRecap(const std::wstring& text) { g_recap = text; }
std::wstring StoryRecap() { return g_recap; }

bool IsGoalPlanet(const std::wstring& planet) {
    if (planet.size() < 3) return false;
    auto lower = [](std::wstring s) {
        for (auto& c : s) c = (wchar_t)towlower(c);
        return s;
    };
    std::wstring p = lower(planet);
    for (const std::wstring& t : OpenObjectiveTexts())
        if (lower(t).find(p) != std::wstring::npos) return true;
    return lower(g_recap).find(p) != std::wstring::npos || lower(g_lastTask).find(p) != std::wstring::npos;
}

namespace {

std::wstring StatusWord(int s) {
    return s == 0 ? T(P::InProgress) : s == 1 ? T(P::Done2) : s == 2 ? T(P::Failed) : T(P::State) + std::to_wstring(s);
}

void SpeakObjectives(bool all) {
    std::vector<Objective> list = ReadObjectives();
    if (list.empty()) {
        // Galactic Conquest keeps its goal in the story summary (victory planets, time limit).
        // The story campaign's galactic goals live in the mission holocron (Tab), not in this list:
        // say the last TASK line the game showed and the holocron as last read.
        std::wstring s;
        if (!g_lastTask.empty()) s += T(P::LastTask) + g_lastTask + L" ";
        if (!g_recap.empty()) s += T(P::MissionHolocron) + g_recap + L" ";
        std::string mode;
        LuaGameState(mode);
        if (mode == "Galactic") s += T(P::TabOpensTheMissionHolocron);
        Say(s.empty() ? std::wstring(T(P::NoObjectives)) : s);
        return;
    }
    std::wstring s;
    int shown = 0, done = 0, failed = 0;
    for (const Objective& o : list) {
        if (o.status == 1) ++done;
        if (o.status == 2) ++failed;
        if (!all && o.status != 0) continue;
        s += (shown ? L" " : L"") + std::to_wstring(++shown) + L". " + o.text;
        if (all || o.status != 0) s += L" " + StatusWord(o.status) + L".";
        if (o.suggestion) s += T(P::Suggestion);
    }
    if (!all) {
        if (!shown) s = T(P::NoOpenObjectives2);
        else s = T(P::Objectives) + s;
        if (done || failed)
            s += T(P::Done3) + std::to_wstring(done) + (failed ? T(P::Failed2) + std::to_wstring(failed) : L"") +
                 L".";
    } else {
        s = T(P::AllObjectives) + s;
    }
    Say(s);
}

}  // namespace

bool ObjectivesHandleKey(UINT msg, WPARAM vk, LPARAM lp) {
    if (vk != VK_OEM_6 || (msg != WM_KEYDOWN && msg != WM_KEYUP)) return false;
    if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0) return false;
    if (msg == WM_KEYDOWN && !(lp & (1 << 30))) SpeakObjectives(false);
    return true;
}

std::wstring ObjectivesText() {
    std::wstring out;
    RunOnGameThread([&] {
        for (const Objective& o : ReadObjectives())
            out += L"  " + std::to_wstring(o.number) + L" [" + std::to_wstring(o.status) + L"] " + o.text + L"\n";
        if (out.empty()) out = L"no objectives\n";
    }, 5000);
    return out;
}

// ---- subtitles: story chatter, tutorial and screen texts -----------------------------------------
// Every line the game prints for the player (story SCREEN_TEXT rewards, character chatter with
// subtitles on, tutorial texts) goes through CommandBarClass::Add_Tutorial_Text (debug +841F60),
// which appends a TutorialTextStruct* to CommandBar +0x1168 (DynamicVectorClass: array +0x1170,
// count +0x1178; the release command bar keeps the debug offsets: vtable at +0x1168 read live
// 2026-11-29 = the DynamicVectorClass<TutorialTextStruct*> vtable +85CA00). TutorialTextStruct:
// +0x30 FinalText (std::wstring), +0x10 RawText key. The watcher reads new entries and speaks
// them without cutting other speech. Ctrl+Ъ turns the reading off and on.
std::wstring g_lastHint;  // the game's last "HINT: ..." line (the mission helper repeats it)
std::wstring LastHint() { return g_lastHint; }

namespace {
volatile bool g_subsOn = true;
std::vector<std::pair<uintptr_t, std::wstring>> g_subsSeen;

// Mod scripts re-add the same screen line many times a second (Fall of the Republic's wave mode,
// 2026-11-30: "Current Wave: 1" and "Remaining Enemy Units: 5" spoken 120 times each). A text is
// spoken only when it was not on screen in the last 20 s; lines that differ only in numbers
// ("Remaining Enemy Units: 4") are spoken at most every 8 s, the newest value when the pause ends.
std::map<std::wstring, DWORD> g_subsLastSeen;  // text -> tick it was last on screen
struct Shape { DWORD at = 0; std::wstring last, pending; };
std::map<std::wstring, Shape> g_shapes;          // text with digits as '#'

std::wstring ShapeOf(const std::wstring& t) {
    std::wstring o;
    for (wchar_t c : t) {
        if (c >= L'0' && c <= L'9') { if (o.empty() || o.back() != L'#') o += L'#'; }
        else o += c;
    }
    return o;
}

// true when the line should be spoken now
bool SubFresh(const std::wstring& text, DWORD now) {
    auto it = g_subsLastSeen.find(text);
    bool fresh = it == g_subsLastSeen.end() || now - it->second > 20000;
    g_subsLastSeen[text] = now;
    if (g_subsLastSeen.size() > 400) {
        for (auto i = g_subsLastSeen.begin(); i != g_subsLastSeen.end();)
            i = now - i->second > 60000 ? g_subsLastSeen.erase(i) : std::next(i);
    }
    if (!fresh) return false;
    std::wstring sh = ShapeOf(text);
    if (sh == text) return true;
    Shape& s = g_shapes[sh];
    if (s.at && now - s.at < 8000) { s.pending = text; return false; }
    s.at = now;
    s.last = text;
    s.pending.clear();
    return true;
}

void SubFlush(DWORD now) {
    for (auto& [sh, s] : g_shapes) {
        if (s.pending.empty() || now - s.at < 8000) continue;
        std::wstring t = s.pending;
        s.pending.clear();
        if (t == s.last) continue;
        s.at = now;
        s.last = t;
        if (g_subsOn) Say(t, false);
    }
}
}  // namespace

void SubtitlesTick() {
    uintptr_t cb = A(G->commandBar);
    uintptr_t arr = Rd<uintptr_t>(cb + 0x1170);
    int n = Rd<int>(cb + 0x1178);
    if (!arr || n < 0 || n > 64) n = 0;
    std::vector<std::pair<uintptr_t, std::wstring>> now;
    bool taskOpen = false;
    DWORD tick = GetTickCount();
    SubFlush(tick);
    for (int i = 0; i < n; ++i) {
        uintptr_t t = Rd<uintptr_t>(arr + (uintptr_t)i * 8);
        if (!t) continue;
        std::wstring text;
        ReadStdWString(t + 0x30, text);
        if (text.empty()) {
            std::string key;
            ReadStdString(t + 0x10, key);
            if (!key.empty()) GameText(key, text);
        }
        if (text.empty()) continue;
        now.push_back({t, text});
        bool seen = false;
        for (auto& s : g_subsSeen) seen |= s.first == t && s.second == text;
        if (!seen) {
            bool fresh = SubFresh(text, tick);
            if (fresh) LogLine(L"subtitle: " + text);
            // the 1C Russian text (2026-11-29): "ЗАДАЧА:" for TASK:, "Совет:" / "СОВЕТ:" / "Подсказка" for hints
            if (text.rfind(L"HINT", 0) == 0 || text.rfind(L"Hint", 0) == 0 || text.rfind(L"ПОДСКАЗКА", 0) == 0 ||
                text.rfind(L"Подсказка", 0) == 0 || text.rfind(L"Совет", 0) == 0 || text.rfind(L"СОВЕТ", 0) == 0)
                g_lastHint = text;
            if (text.rfind(L"TASK", 0) == 0 || text.rfind(L"Task", 0) == 0 || text.rfind(L"ЗАДАНИЕ", 0) == 0 ||
                text.rfind(L"Задание", 0) == 0 || text.rfind(L"ЗАДАЧА", 0) == 0 || text.rfind(L"Задача", 0) == 0) {
                g_lastTask = text;
                taskOpen = true;
            } else if (taskOpen && text.find(L':') == std::wstring::npos) {
                g_lastTask += L" " + text;  // the task's wrapped continuation line
            } else {
                taskOpen = false;
            }
            if (g_subsOn && fresh) Say(text, false);
        } else {
            g_subsLastSeen[text] = tick;  // still on screen
        }
    }
    g_subsSeen = now;
}

// ---- victory points (Remake 5.0 Conquest and the like) ----------------------------------------------
// Remake's scripts post the score with Game_Message every few seconds (SkirmishManagerScript_Conquest
// .lua line 93: "============= Victory Points ============= Team 1: a/max(+posts) Team 2: b/max(+posts)",
// Team 1 = the players with Get_Team() 0; other modes write Attacker / Defender). The player chose
// (2026-11-30): no automatic score, the X status key says it, and the mod speaks only milestones
// (a side reaches a quarter, half, three quarters of the goal) and a change of the leader.
namespace {
struct Side { std::wstring label; int points = 0, max = 0, plus = 0; };
std::vector<Side> g_score;
int g_myTeam = -1;          // Get_Team() of the local player, -1 unknown
volatile bool g_scoreSeen = false;
std::wstring g_leader;      // label of the side ahead
std::map<std::wstring, int> g_milestone;  // label -> last quarter announced

std::wstring SideName(const std::wstring& label) {
    if (label.rfind(L"Team ", 0) == 0) {
        int n = _wtoi(label.c_str() + 5);
        if (g_myTeam >= 0) return n - 1 == g_myTeam ? T(P::We) : T(P::Team2) + std::to_wstring(n) + T(P::Enemy2);
        return T(P::Team2) + std::to_wstring(n);
    }
    if (label == L"Attacker") return T(P::Attackers);
    if (label == L"Defender") return T(P::Defenders);
    return label;
}

bool ParseScore(const std::wstring& t) {
    static const std::wregex re(LR"(([A-Za-z][A-Za-z ]*?|Team \d+):\s*(\d+)\s*/\s*(\d+)\s*\(\+(\d+)\))");
    std::vector<Side> now;
    for (std::wsregex_iterator it(t.begin(), t.end(), re), end; it != end; ++it) {
        Side s;
        s.label = (*it)[1].str();
        while (!s.label.empty() && s.label.front() == L' ') s.label.erase(0, 1);
        s.points = _wtoi((*it)[2].str().c_str());
        s.max = _wtoi((*it)[3].str().c_str());
        s.plus = _wtoi((*it)[4].str().c_str());
        now.push_back(s);
    }
    if (now.empty()) return false;
    for (const Side& s : now) {
        if (s.max <= 0) continue;
        int q = s.points * 4 / s.max;  // 0..4
        int& last = g_milestone[s.label];
        if (q > last && q >= 1 && q <= 3) {
            Say(T(P::VictoryPoints) + SideName(s.label) + L", " + std::to_wstring(s.points) + T(P::Of) +
                std::to_wstring(s.max), false);
        }
        if (q > last) last = q;
    }
    if (now.size() >= 2) {
        const Side* best = nullptr;
        bool tie = false;
        for (const Side& s : now) {
            if (!best || s.points > best->points) { best = &s; tie = false; }
            else if (s.points == best->points) tie = true;
        }
        if (best && !tie && best->points > 0 && best->label != g_leader) {
            if (!g_leader.empty())
                Say(T(P::AheadOnPoints) + SideName(best->label) + L": " + std::to_wstring(best->points), false);
            g_leader = best->label;
        }
    }
    g_score = now;
    g_scoreSeen = true;
    return true;
}
}  // namespace

std::wstring ScoreText() {
    if (g_score.empty()) return L"";
    std::wstring s = T(P::VictoryPoints);
    for (size_t i = 0; i < g_score.size(); ++i) {
        const Side& x = g_score[i];
        s += (i ? L"; " : L"") + SideName(x.label) + L" " + std::to_wstring(x.points) + T(P::Of) + std::to_wstring(x.max) +
             (x.plus > 0 ? T(P::Plus) + std::to_wstring(x.plus) : L"");
    }
    return s;
}

void ScoreReset();

// Game thread, once a second: which team is ours, once a score has been seen.
void ScoreTeamTick() {
    if (!g_scoreSeen) return;
    std::string mode, out;
    void* L = LuaGameState(mode);
    if (!mode.empty() && mode != "Land" && mode != "Space") { ScoreReset(); return; }  // the battle is over
    if (!L || g_myTeam >= 0 || mode.empty()) return;
    if (LuaRunIn(L, "local p = Find_Player('local') if p then return tostring(p.Get_Team()) end return ''", out) && !out.empty())
        g_myTeam = atoi(out.c_str());
}

// A new battle starts with no score.
void ScoreReset() {
    g_score.clear();
    g_scoreSeen = false;
    g_myTeam = -1;
    g_leader.clear();
    g_milestone.clear();
}

// Game_Message lines. Remake 5.0 posts its score every few seconds ("============= Victory Points
// ============= Team 1: 0/800(+0) ...", 37 times in one battle, 2026-11-30): the rules are dropped
// and the same repeat limits as screen lines apply (same text within 20 s: silent; only numbers
// changed: at most every 8 s).
void SubtitleLine(const wchar_t* text) {
    std::wstring t = Tidy(text ? text : L"");
    if (t.empty()) return;
    if (t.find(L"Victory Points") != std::wstring::npos && ParseScore(t)) return;  // see above
    if (!SubFresh(t, GetTickCount())) return;
    LogLine(L"advisor: " + t);
    if (g_subsOn) Say(t, false);
}

bool SubtitlesHandleKey(UINT msg, WPARAM vk, LPARAM lp) {
    if (vk != VK_OEM_6 || (msg != WM_KEYDOWN && msg != WM_KEYUP)) return false;
    if (GetKeyState(VK_CONTROL) >= 0 || GetKeyState(VK_MENU) < 0) return false;
    if (msg == WM_KEYDOWN && !(lp & (1 << 30))) {
        g_subsOn = !g_subsOn;
        Say(g_subsOn ? T(P::CharacterLinesAndTheGamesHints) : T(P::CharacterLinesAndTheGamesHints2));
    }
    return true;
}

// ---- the opening crawl ("A long time ago...") ------------------------------------------------------
// Story missions open with a Bink movie whose 3D text crawl carries the story so far. Release, live
// 2026-11-29 (Zann mission 1): BinkPlayerClass::BinkMovie static at +B306D0 -> BinkMovieClass
// (+0x00 name "STAR_WARS_INTRO_UNDERWORLD", +0xA8 crawl name "UNDERWORLD_TEXT_CRAWL", +0xA0
// Draw3DTextCrawlClass*); crawl +0xE8 current Draw3DTextCrawlDataClass (debug +0x128); data
// +0x68 TextIDs and +0xB0 HeaderTextIDs, DynamicVectorClass<std::string> (array +8, count +0x10):
// TEXT_UNDERWORLD_ACT1_CRAWL_PART_TITLE and _PART_1.._3 read live. The watcher speaks it once per
// movie.
namespace {
uintptr_t g_crawlSpoken = 0;

void AppendKeys(uintptr_t vec, std::wstring& out) {
    uintptr_t arr = Rd<uintptr_t>(vec + 8);
    int n = Rd<int>(vec + 0x10);
    for (int i = 0; arr && i < n && i < 16; ++i) {
        std::string key;
        std::wstring t;
        if (ReadStdString(arr + (uintptr_t)i * 0x20, key) && GameText(key, t) && !t.empty()) out += t + L" ";
    }
}
}  // namespace

void CrawlTick() {
    uintptr_t movie = Rd<uintptr_t>(A(G->binkMovie));
    if (!movie || movie == g_crawlSpoken) return;
    int cine = Rd<int>(A(G->cinematics) + 0x37C);  // CinematicMode: the crawl plays in a story scene (4) or scripted one (1)
    if (cine != 4 && cine != 1) return;
    uintptr_t crawl = Rd<uintptr_t>(movie + 0xA0);
    if (!crawl) return;
    uintptr_t spec = Rd<uintptr_t>(crawl + 0xE8);
    if (!spec) return;
    std::wstring text;
    AppendKeys(spec + 0xB0, text);
    std::wstring body;
    AppendKeys(spec + 0x68, body);
    if (body.empty()) return;
    g_crawlSpoken = movie;
    LogLine(L"crawl: " + text + body);
    Say((text.empty() ? std::wstring() : text + L". ") + body, false);
}

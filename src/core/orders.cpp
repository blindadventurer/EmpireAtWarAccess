// Battle orders, status and the camera to the last attack.
//   [ (Russian Х)        status: credits, unit cap (companies in use / maximum), reserve, selection
//   Shift+End            the selected units go to the point at the centre of the screen
//   Ctrl+Shift+End       the same, attacking every enemy met on the way (attack-move)
//   Backspace            camera to the last attack on own units ("base under attack"); the
//                        scanner then stands on the attacker
//
// Release-build facts (Ghidra + live, 2026-11-29):
//   Unit cap as the reinforcement panel shows it (release +316260): GameObjectManager = active
//   mode (+B15418) +0x18; max = +2AC5C0 (om, player id), current = +2ABA70 (om, id) minus
//   weakened +17D070 (om, id). Local player id: +294A70 (&PlayerList +A16FD0).
//   Move order = GamePlayUIClass::Move_Selected_Objects (release +3B090): MoveToPositionEvent,
//   0x60 bytes, constructor +3ACEE0, Init +3AD330 (event, Vector3*, flags, 0) with flags 4
//   (NO_AUTONOMOUS_CANCEL) for a move, 5 (+ATTACK_ON_PATH) for an attack-move; it moves the
//   player's current selection. Screen point to ground: land +3BB2D0 (mode, x, y, Vector3*);
//   space: camera ray +261A70 (mode[0x12], x, y, origin*, dir*) cut at z = 0, as
//   Land_Reinforcements (+36300) does it.
//   Attacks: LandModeClass / SpaceModeClass vtable (+8673A0 / +8792F8) slot 76 (+0x260)
//   On_Attack_Notification (mode, attacker, victim): plays "base under attack" and pings the radar
//   at the victim. The core swaps that slot for a function that calls the original and remembers
//   attacks on own objects (owner id at object +0x58).
//   Cinematic camera: the global CinematicsManager is release +B27A10 (the Lua command
//   End_Cinematic_Mode, vtable +897EE0 slot 10 = +542020: lea rcx,[+B27A10]; call +2CBB80).
//   CinematicMode is at +0x37C in release (+0x3BC in the debug build; End_Cinematic_Mode +2CBB80
//   tests it == 4 and clears it, as the debug one does): 0 none, 1 scripted in-game, 2 unit
//   preview, 3 movie (Space: key-up starts it or switches to the next shot), 4 story. Escape ends
//   modes 2-4 (CinematicsManagerClass::Handle_Key_Down). The core polls the field and speaks
//   changes; order and camera keys end the movie camera first with End_Cinematic_Mode.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <atomic>
#include <cstdio>
#include <string>
#include "core.h"
#include "../lang.h"
#include "gameaddr.h"
#include "galaxy.h"
#include "orders.h"
#include "scanner.h"
#include "memtools.h"
#include "menu.h"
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

uintptr_t ActiveMode() { return Rd<uintptr_t>(A(G->activeMode)); }

int LocalPlayerId() {
    typedef int (*Fn)(uintptr_t);
    return ((Fn)A(G->localPlayerId))(A(G->playerList));
}

uintptr_t LocalPlayer() {
    typedef uintptr_t (*Fn)(uintptr_t);
    return ((Fn)A(G->localPlayer))(A(G->playerList));
}

std::wstring TypeDisplay(uintptr_t type) {
    std::string key, name;
    ReadStdString(type + 0x120, key);
    std::wstring text;
    if (!key.empty() && GameText(key, text) && !text.empty()) return text;
    ReadStdString(type + 0xF8, name);
    return Widen(name.c_str());
}

// ---- the cinematic camera -----------------------------------------------------------------------

int CinematicMode() { return Rd<int>(A(G->cinematics) + 0x37C); }

std::atomic<bool> g_cineRun{false};
HANDLE g_cineThread = nullptr;

DWORD g_selTick = 0;
uintptr_t g_selLast = 0;

DWORD WINAPI CineWatch(void*) {
    int last = CinematicMode();
    g_selLast = GameSelectionFirst();
    int pumpTick = 0;
    // The cinematic camera is spoken a second after it starts, and only outside menus: the live
    // battle behind the main menu runs in it too, and that line cut off the first menu item.
    DWORD cineSince = 0;
    bool cineSaid = false;
    while (g_cineRun) {
        Sleep(150);
        SubtitlesTick();
        CrawlTick();
        if (++pumpTick % 7 == 0) {  // about once a second
            RunOnGameThread([] { GalaxyPumpMoves(); BattleOutcomeTick(); TrainingTick(); ScannerWatchTick(); ScoreTeamTick(); }, 3000);
            DevModeTick();
        }
        uintptr_t sel = GameSelectionFirst();
        if (sel != g_selLast) {
            g_selLast = sel;
            if (sel) g_selTick = GetTickCount();
        }
        int m = CinematicMode();
        if (m == 3 && m == last && cineSince && GetTickCount() - cineSince >= 1000) {
            cineSince = 0;
            bool menu = true;
            RunOnGameThread([&] { menu = MenuIsOpen(); }, 3000);
            if (!menu && g_cineRun) {
                cineSaid = true;
                Say(T(P::CinematicCameraOnSpaceAnotherView));
            }
        }
        if (m == last) continue;
        wchar_t b[64];
        swprintf_s(b, L"cinematic mode %d -> %d", last, m);
        LogLine(b);
        bool wasSaid = cineSaid;
        cineSaid = false;
        cineSince = m == 3 ? GetTickCount() : 0;
        if (m == 3) {}  // above, a second later
        else if (m == 2) Say(T(P::UnitPreviewEscapeTurnOff));
        else if (m == 4) Say(T(P::CutsceneEscapeSkip));
        else if (m == 1) Say(T(P::Cutscene));
        else if (m == 0 && last == 3) { if (wasSaid) Say(T(P::CinematicCameraOff)); }
        else if (m == 0 && last == 2) Say(T(P::UnitPreviewOff));
        else if (m == 0) Say(T(P::CutsceneOver));
        last = m;
    }
    return 0;
}

// ---- status --------------------------------------------------------------------------------------

void Status() {
    std::string mode;
    LuaGameState(mode);
    uintptr_t player = LocalPlayer();
    if (!player) return;
    int credits = (int)Rd<float>(player + 0x70);
    std::wstring s = T(P::Credits3) + std::to_wstring(credits);
    if (mode == "Land" || mode == "Space") {
        uintptr_t om = Rd<uintptr_t>(ActiveMode() + 0x18);
        int id = LocalPlayerId();
        typedef int (*CountFn)(uintptr_t, int);
        int max = ((CountFn)A(G->popCap))(om, id);
        int cur = ((CountFn)A(G->popCountA))(om, id) - ((CountFn)A(G->popCountB))(om, id);
        s += T(P::Troops) + std::to_wstring(cur) + T(P::Of) + std::to_wstring(max);
        if (cur >= max) s += T(P::CapReached);
        {
            int reserve = ReserveCount();
            s += T(P::InReserve) + std::to_wstring(reserve);
        }
        int sel = SelectionCount();
        s += T(P::Selected5) + std::to_wstring(sel);
    }
    int cm = CinematicMode();
    if (cm == 3) s += T(P::TheCinematicCameraIsOnEscape);
    else if (cm == 2) s += T(P::UnitPreview);
    else if (cm == 1 || cm == 4) s += T(P::ACutsceneIsPlaying);
    std::wstring score = ScoreText();
    if (!score.empty() && (mode == "Land" || mode == "Space")) s += L". " + score;
    Say(s);
}

// ---- the point at the screen centre --------------------------------------------------------------

bool ScreenCentreToWorld(float out[3]) {
    RECT rc;
    if (!GetClientRect(g_api->window, &rc)) return false;
    int x = (rc.right - rc.left) / 2, y = (rc.bottom - rc.top) / 2;
    uintptr_t mode = ActiveMode();
    if (!mode) return false;
    typedef int (*SubFn)(uintptr_t);
    int sub = ((SubFn)Rd<uintptr_t>(Rd<uintptr_t>(mode) + 0xE0))(mode);
    if (sub == 1) {  // land
        typedef char (*TerrainFn)(uintptr_t, int, int, float*);
        float v[3] = {};
        if (!((TerrainFn)A(G->terrainPoint))(mode, x, y, v)) return false;
        out[0] = v[0];
        out[1] = v[1];
        out[2] = v[2];
        return true;
    }
    typedef void (*RayFn)(uintptr_t, int, int, float*, float*);
    float o[3] = {}, d[3] = {};
    ((RayFn)A(G->screenRay))(Rd<uintptr_t>(mode + 0x12 * 8), x, y, o, d);
    if (std::fabs(d[2]) < 1e-6f) return false;
    float t = -o[2] / d[2];
    out[0] = o[0] + d[0] * t;
    out[1] = o[1] + d[1] * t;
    out[2] = 0;
    return true;
}

// ---- attacks -------------------------------------------------------------------------------------

typedef void (*NotifyFn)(uintptr_t, uintptr_t, uintptr_t);
NotifyFn g_landOrig = nullptr, g_spaceOrig = nullptr;
uintptr_t g_landSlot = 0, g_spaceSlot = 0;

struct Attack {
    int victimId = 0, attackerId = 0;
    std::wstring victim, attacker;
    float pos[3] = {};
    double time = -1;
    bool announced = false;  // the game said "base under attack" for it
};
Attack g_last, g_lastAnnounced;
volatile LONG g_attacks = 0;

void Remember(uintptr_t mode, uintptr_t attacker, uintptr_t victim, bool announcedBefore) {
    if (!victim || Rd<int>(victim + 0x58) != LocalPlayerId()) return;
    Attack a;
    a.victimId = Rd<int>(victim + 0x50);
    a.attackerId = attacker ? Rd<int>(attacker + 0x50) : 0;
    a.victim = TypeDisplay(Rd<uintptr_t>(victim + 0x298));
    if (attacker) a.attacker = TypeDisplay(Rd<uintptr_t>(attacker + 0x298));
    a.pos[0] = Rd<float>(victim + 0x78);
    a.pos[1] = Rd<float>(victim + 0x7C);
    a.pos[2] = Rd<float>(victim + 0x80);
    a.time = GetTickCount() / 1000.0;
    // The game set its announcement cooldown (+0x414) in this call: it spoke "base under attack".
    a.announced = !announcedBefore && Rd<int>(mode + 0x414) != 0;
    g_last = a;
    if (a.announced) g_lastAnnounced = a;
    InterlockedIncrement(&g_attacks);
}

void LandNotify(uintptr_t mode, uintptr_t attacker, uintptr_t victim) {
    bool before = Rd<int>(mode + 0x414) != 0;
    g_landOrig(mode, attacker, victim);
    __try {
        Remember(mode, attacker, victim, before);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void SpaceNotify(uintptr_t mode, uintptr_t attacker, uintptr_t victim) {
    bool before = Rd<int>(mode + 0x414) != 0;
    g_spaceOrig(mode, attacker, victim);
    __try {
        Remember(mode, attacker, victim, before);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

bool SwapSlot(uintptr_t slot, void* fn, NotifyFn* orig) {
    DWORD old = 0;
    if (!VirtualProtect((void*)slot, 8, PAGE_READWRITE, &old)) return false;
    if (orig) *orig = *(NotifyFn*)slot;
    InterlockedExchangePointer((void**)slot, fn);
    VirtualProtect((void*)slot, 8, old, &old);
    return true;
}

void JumpToAttack() {
    LeaveMovieCamera();
    const Attack& a = g_lastAnnounced.time >= 0 && g_last.time - g_lastAnnounced.time < 20 ? g_lastAnnounced : g_last;
    if (a.time < 0) {
        Say(T(P::YourTroopsHaveNotBeenAttacked));
        return;
    }
    int ago = (int)(GetTickCount() / 1000.0 - a.time);
    std::string mode, r;
    void* L = LuaGameState(mode);
    char code[700];
    sprintf_s(code,
              "for _, c in ipairs({'SpaceHero','LandHero','NonCombatHero','Capital','Frigate','Corvette','Bomber',"
              "'Fighter','Transport','Super','Infantry','Vehicle','Air','Structure'}) do "
              "local l = Find_All_Objects_Of_Type(c) if l then for i = 1, table.getn(l) do "
              "if l[i].Get_Object_ID() == %d then Point_Camera_At(l[i]) return 'ok' end end end end return 'gone'",
              a.victimId);
    if (L) LuaRunIn(L, code, r);
    std::wstring s = a.victim + T(P::UnderAttack) + std::to_wstring(ago) + T(P::SecondsAgo);
    if (!a.attacker.empty()) s += T(P::Attacker) + a.attacker;
    if (r != "ok") s += T(P::ThisObjectIsGone);
    else s += T(P::TheCameraIsThere);
    if (a.attackerId) ScannerFocusEnemy(a.attackerId);
    Say(s);
}

void MoveSelectionToCentre(bool attack) {
    ScannerCancelWatch();  // a new order: no guard order later for the last one
    if (LeaveMovieCamera()) {
        Say(T(P::CinematicCameraOffAimTheCamera));
        return;
    }
    int sel = SelectionCount();
    if (sel <= 0) {
        Say(T(P::NothingIsSelectedSelectUnitsPeriod));
        return;
    }
    float p[3];
    if (!ScreenCentreToWorld(p)) {
        Say(T(P::CouldNotFindThePointAt));
        return;
    }
    if (SendMoveToPosition(p, attack))
        Say(std::to_wstring(sel) + (attack ? T(P::MovingToTheScreenCentreAttacking) : T(P::MovingToTheScreenCentre)));
}

}  // namespace

int SelectionCount() { return Rd<int>(A(G->gamePlayUI) + 0x50); }

// TheGamePlayUI +0x40: DynamicVectorClass<GameObjectClass*> of the selection (array +0x48,
// count +0x50); proven live 2026-11-29 (RTTI of the element: GameObjectClass).
uintptr_t GameSelectionFirst() {
    if (SelectionCount() <= 0) return 0;
    uintptr_t arr = Rd<uintptr_t>(A(G->gamePlayUI) + 0x48);
    return arr ? Rd<uintptr_t>(arr) : 0;
}

DWORD GameSelectionTick() { return g_selTick; }

bool LeaveMovieCamera() {
    int m = CinematicMode();
    if (m != 3 && m != 2) return false;
    typedef void (*EndFn)(uintptr_t);
    ((EndFn)A(G->leaveMovieCamera))(A(G->cinematics));
    LogLine(L"orders: End_Cinematic_Mode from mode " + std::to_wstring(m));
    return true;
}

bool SendMoveToPosition(const float pos[3], bool attack) {
    typedef uintptr_t (*NewFn)(size_t);
    typedef uintptr_t (*CtorFn)(uintptr_t);
    typedef void (*InitFn)(uintptr_t, const float*, int, int);
    typedef bool (*AddFn)(uintptr_t, uintptr_t);
    uintptr_t mem = ((NewFn)A(G->gameNew))(0x60);
    if (!mem) return false;
    uintptr_t ev = ((CtorFn)A(G->moveEventCtor))(mem);
    float v[3] = {pos[0], pos[1], pos[2]};
    ((InitFn)A(G->moveEventInit))(ev, v, attack ? 5 : 4, 0);
    ((AddFn)A(G->outgoingQueueAdd))(A(G->outgoingQueue), ev);
    wchar_t b[160];
    swprintf_s(b, L"order: %s to %.0f %.0f %.0f, %d selected", attack ? L"attack-move" : L"move", pos[0], pos[1],
               pos[2], SelectionCount());
    LogLine(b);
    return true;
}

void OrdersStart() {
    g_landSlot = A(G->landModeVtable) + 0x260;
    g_spaceSlot = A(G->spaceModeVtable) + 0x260;
    // Only if the slots still hold the game's functions (no other core's hook left behind).
    bool landOk = Rd<uintptr_t>(g_landSlot) == A(G->landSlotFn), spaceOk = Rd<uintptr_t>(g_spaceSlot) == A(G->spaceSlotFn);
    if (landOk) SwapSlot(g_landSlot, (void*)&LandNotify, &g_landOrig);
    if (spaceOk) SwapSlot(g_spaceSlot, (void*)&SpaceNotify, &g_spaceOrig);
    g_cineRun = true;
    g_cineThread = CreateThread(nullptr, 0, CineWatch, nullptr, 0, nullptr);
    LogLine(std::wstring(L"orders: attack notification hooks ") + (landOk ? L"land on" : L"land OFF") +
            (spaceOk ? L", space on" : L", space OFF"));
}

void OrdersStop() {
    g_cineRun = false;
    if (g_cineThread) {
        // The watcher may be waiting on a game-thread job, and this runs on the game thread: run
        // the queue while waiting, and wait until the thread has really left this DLL.
        for (int i = 0; i < 200 && WaitForSingleObject(g_cineThread, 25) == WAIT_TIMEOUT; ++i) CoreDrainJobs();
        CloseHandle(g_cineThread);
        g_cineThread = nullptr;
    }
    if (g_landOrig) SwapSlot(g_landSlot, (void*)g_landOrig, nullptr);
    if (g_spaceOrig) SwapSlot(g_spaceSlot, (void*)g_spaceOrig, nullptr);
    g_landOrig = g_spaceOrig = nullptr;
    Sleep(150);  // a call already inside the hook ends before the core is freed
}

// E (the game's GAME_COMMAND_RETREAT key) in a battle: the mod asks the game's retreat coordinator
// itself and says the answer, since the game only answers by a voice line or a sound. The click
// handler of the retreat button (release +30E1B0 space, +30D5D0 land, 2026-11-29) calls
// +340920(mode+0x30 retreat coordinator, local player id, 1): 0 = retreat started, 3, 4, 6 =
// refused (each with its own voice line). Proven 09:57 at Shola: 0, then "You have lost the battle"
// and back to the galactic map.
void RequestRetreat() {
    uintptr_t mode = Rd<uintptr_t>(A(G->activeMode));
    uintptr_t rc = mode ? Rd<uintptr_t>(mode + 0x30) : 0;
    if (!rc) {
        Say(T(P::RetreatIsNotAvailableHere));
        return;
    }
    typedef int (*IdFn)(uintptr_t);
    typedef int (*RetreatFn)(uintptr_t, int, int);
    int id = ((IdFn)A(G->localPlayerId))(A(G->playerList));
    int r = ((RetreatFn)A(G->retreatRequest))(rc, id, 1);
    LogLine(L"retreat: request -> " + std::to_wstring(r));
    if (r == 0) Say(T(P::RetreatTheTroopsAreLeavingThe));
    // 1: refused with no voice line; seen in the Mandalore piracy mission (2026-11-29), whose story
    // most likely forbids retreat (DISABLE_RETREAT reward) - HYPOTHESIS
    else if (r == 1) Say(T(P::YouCannotRetreatFromThisBattle));
    // 2: refused in the first seconds of a battle, accepted 12 s later (Nal Hutta, 2026-11-29)
    else if (r == 2) Say(T(P::ItIsTooEarlyToRetreat));
    else Say(T(P::CannotRetreatNowCode) + std::to_wstring(r) + T(P::TryAgainLater));
}

bool OrdersHandleKey(UINT msg, WPARAM vk, LPARAM lp) {
    if (msg != WM_KEYDOWN && msg != WM_KEYUP) return false;
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0, alt = GetKeyState(VK_MENU) < 0;
    if (alt) return false;
    if (msg == WM_KEYDOWN && vk >= '0' && vk <= '9' && !ctrl) {  // the game's group select: F2 follows it
        g_selTick = GetTickCount();
        return false;
    }
    bool mine = (vk == VK_OEM_4 && !ctrl && !shift) || (vk == VK_END && shift) || (vk == VK_BACK && !ctrl && !shift) ||
                (vk == 'E' && !ctrl && !shift);
    if (!mine) return false;
    std::string mode;
    LuaGameState(mode);
    bool battle = mode == "Land" || mode == "Space";
    if (vk != VK_OEM_4 && !battle) return false;
    if (msg == WM_KEYUP) return true;
    if (lp & (1 << 30)) return true;
    if (vk == VK_OEM_4) Status();
    else if (vk == 'E') RequestRetreat();
    else if (vk == VK_END) MoveSelectionToCentre(ctrl);
    else JumpToAttack();
    return true;
}

std::wstring OrdersText() {
    std::wstring out;
    RunOnGameThread([&] {
        float p[3];
        bool ok = ScreenCentreToWorld(p);
        wchar_t b[200];
        swprintf_s(b, L"centre %s %.0f %.0f %.0f, selected %d, attacks seen %ld, last: %s by %s\n", ok ? L"ok" : L"none",
                   p[0], p[1], p[2], SelectionCount(), g_attacks, g_last.victim.c_str(), g_last.attacker.c_str());
        out = b;
    });
    return out;
}

bool OrdersKey(unsigned vk, bool ctrl, bool shift) {
    if (vk == VK_OEM_4) Status();
    else if (vk == VK_END && shift) MoveSelectionToCentre(ctrl);
    else if (vk == VK_BACK) JumpToAttack();
    else return false;
    return true;
}

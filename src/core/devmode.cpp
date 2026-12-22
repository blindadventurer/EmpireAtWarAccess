// Development mode, for Claude's work while the player is away (dev builds only):
//   - quiet: the mod's speech goes to the log only ("speak [quiet]"), NVDA says nothing;
//   - the game keeps running with its window in the background: the game pauses itself on
//     WM_ACTIVATEAPP(FALSE) (WndProc sets IsForegroundApp to 0 and pauses audio and Bink; proven
//     2026-11-29: game time stood at 631 s, ran 642 -> 643 s after a posted WM_ACTIVATEAPP(TRUE),
//     stopped again after WM_ACTIVATEAPP(FALSE)); the mode posts WM_ACTIVATEAPP(TRUE) every 2 s
//     while another window is in front;
//   - the game's own sound is muted through its Windows audio session (Core Audio, this process).
// The mode lives in a file (EawAccess\devmode.txt), so it survives hot reloads. The player's first
// real key press in the game (a physical key, GetAsyncKeyState) turns it off and says so.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <string>
#include "core.h"
#include "../lang.h"
#include "../log.h"

#pragma comment(lib, "ole32.lib")

namespace {
volatile bool g_on = false;

std::wstring FlagPath() { return std::wstring(g_api->modDir) + L"\\devmode.txt"; }

// Mutes or unmutes every audio session of this process on the default output device.
void MuteGame(bool mute) {
    HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IMMDeviceEnumerator* en = nullptr;
    IMMDevice* dev = nullptr;
    IAudioSessionManager2* mgr = nullptr;
    IAudioSessionEnumerator* list = nullptr;
    int done = 0;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                   (void**)&en)) &&
        SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev)) &&
        SUCCEEDED(dev->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, (void**)&mgr)) &&
        SUCCEEDED(mgr->GetSessionEnumerator(&list))) {
        int n = 0;
        list->GetCount(&n);
        for (int i = 0; i < n; ++i) {
            IAudioSessionControl* c = nullptr;
            IAudioSessionControl2* c2 = nullptr;
            ISimpleAudioVolume* vol = nullptr;
            if (SUCCEEDED(list->GetSession(i, &c)) &&
                SUCCEEDED(c->QueryInterface(__uuidof(IAudioSessionControl2), (void**)&c2))) {
                DWORD pid = 0;
                if (SUCCEEDED(c2->GetProcessId(&pid)) && pid == GetCurrentProcessId() &&
                    SUCCEEDED(c->QueryInterface(__uuidof(ISimpleAudioVolume), (void**)&vol))) {
                    vol->SetMute(mute ? TRUE : FALSE, nullptr);
                    ++done;
                }
            }
            if (vol) vol->Release();
            if (c2) c2->Release();
            if (c) c->Release();
        }
    }
    if (list) list->Release();
    if (mgr) mgr->Release();
    if (dev) dev->Release();
    if (en) en->Release();
    if (SUCCEEDED(co)) CoUninitialize();
    LogLine(std::wstring(L"devmode: game sound ") + (mute ? L"muted" : L"on") + L", sessions " + std::to_wstring(done));
}
}  // namespace

bool DevModeOn() { return g_on; }

void DevModeLoad() {
    g_on = GetFileAttributesW(FlagPath().c_str()) != INVALID_FILE_ATTRIBUTES;
    if (g_on) LogLine(L"devmode: on (from devmode.txt)");
}

void DevModeSet(bool on) {
    if (on) {
        HANDLE f = CreateFileW(FlagPath().c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    } else {
        DeleteFileW(FlagPath().c_str());
    }
    g_on = on;
    MuteGame(on);
    LogLine(std::wstring(L"devmode: ") + (on ? L"on" : L"off"));
}

// Watcher thread, about once a second.
void DevModeTick() {
    static int n = 0;
    if (!g_on) return;
    // A minimized game draws no frames and its clock stands even when it thinks it is active
    // (2026-11-29: iconic window, game time stood at 8.13 s): restore it without taking the focus.
    if (IsIconic(g_api->window)) {
        ShowWindow(g_api->window, SW_SHOWNOACTIVATE);
        LogLine(L"devmode: the game window was minimized, restored without focus");
    }
    if (++n % 2 == 0 && GetForegroundWindow() != g_api->window) PostMessageW(g_api->window, WM_ACTIVATEAPP, TRUE, 0);
    if (n % 20 == 1) MuteGame(true);  // sessions appear late (a new battle's sounds): mute again now and then
}

// The player's own key (a physical one) ends the mode; the key itself is swallowed.
volatile DWORD g_devKeysUntil = 0;  // the dev server is sending keys until then
void DevModeKeysFromDev(DWORD ms) { g_devKeysUntil = GetTickCount() + ms + 1000; }

bool DevModeKey(UINT msg, WPARAM vk) {
    if (!g_on || (msg != WM_KEYDOWN && msg != WM_SYSKEYDOWN)) return false;
    // A key posted by the dev server ("hold 1B" at 07:33 turned the mode off: the posted Escape
    // passed the physical-key test) never ends the mode.
    if ((int)(g_devKeysUntil - GetTickCount()) > 0) return false;
    if (!(GetAsyncKeyState((int)vk) & 0x8000)) return false;  // posted by the dev server, not a hand
    DevModeSet(false);
    Say(T(P::DevelopmentModeIsOffTheMods));
    return true;
}

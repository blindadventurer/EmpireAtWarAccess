// Development server: 127.0.0.1:27081, dev builds only (EAW_DEV). One command line per connection,
// the answer is UTF-8 text, then the connection closes. Client: tools\dev.py.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "core.h"
#include "text.h"
#include "gui.h"
#include "menu.h"
#include "scanner.h"
#include "galaxy.h"
#include "orders.h"
#include "memtools.h"
#include "rtti.h"
#include "../log.h"

#pragma comment(lib, "ws2_32.lib")

std::wstring DevSnap();
std::wstring DevDiff(int from, int to);
std::wstring DevHold(unsigned vk, int ms);
std::wstring DevDiffBytes(int from, int to);
std::wstring DevFindObj(const std::string& arg);
std::wstring DevPost(unsigned msg, unsigned long long wp);

extern std::wstring* g_sayCapture;  // main.cpp

namespace {

constexpr u_short kPort = 27081;
HANDLE g_thread = nullptr;
volatile LONG g_stop = 0;
SOCKET g_listen = INVALID_SOCKET;

std::wstring Help() {
    return L"commands:\n"
           L"  ping                 alive check, core generation and build\n"
           L"  say <text>           speak through the screen reader\n"
           L"  states               live Lua states and what they carry\n"
           L"  lua [N] <code>       run Lua in state N (default: newest on the game thread);\n"
           L"                       an expression's value is returned, e.g. lua Get_Game_Mode()\n"
           L"  log [n]              last n lines of the mod's log (default 40)\n"
           L"  reload               reload the core from its file\n";
}

std::wstring TailLog(int n) {
    HANDLE f = CreateFileW(g_api->logPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0,
                           nullptr);
    if (f == INVALID_HANDLE_VALUE) return L"no log\n";
    LARGE_INTEGER size;
    GetFileSizeEx(f, &size);
    LONGLONG want = (std::min<LONGLONG>)(size.QuadPart, 256 * 1024);
    LARGE_INTEGER pos;
    pos.QuadPart = size.QuadPart - want;
    SetFilePointerEx(f, pos, nullptr, FILE_BEGIN);
    std::string buf((size_t)want, '\0');
    DWORD got = 0;
    ReadFile(f, &buf[0], (DWORD)want, &got, nullptr);
    CloseHandle(f);
    buf.resize(got);
    size_t cut = buf.size();
    for (int lines = 0; cut > 0;) {
        size_t p = buf.rfind('\n', cut - 1);
        if (p == std::string::npos) { cut = 0; break; }
        if (++lines > n) { cut = p + 1; break; }
        cut = p;
    }
    return Widen(buf.substr(cut).c_str());
}

std::wstring Dispatch(const std::wstring& line) {
    size_t sp = line.find(L' ');
    std::wstring name = line.substr(0, sp);
    std::wstring args = sp == std::wstring::npos ? L"" : line.substr(sp + 1);
    for (auto& c : name) c = towlower(c);
    if (name == L"help") return Help();
    if (name == L"ping")
        return L"pong, core generation " + std::to_wstring(g_api->generation) + L", build " + g_api->build + L"\n";
    if (name == L"say") {
        Say(args);
        return L"queued\n";
    }
    if (name == L"states") return LuaStatesText();
    if (name == L"lua") {
        int serial = 0;
        if (!args.empty() && iswdigit(args[0])) {
            size_t e = args.find(L' ');
            serial = _wtoi(args.substr(0, e).c_str());
            args = e == std::wstring::npos ? L"" : args.substr(e + 1);
        }
        if (args.empty()) return L"usage: lua [N] <code>\n";
        return LuaRun(serial, Utf8(args));
    }
    if (name == L"glua") {  // glua <code>: runs in the game's own script state (the one the mod uses)
        std::wstring out;
        RunOnGameThread([&] {
            std::string mode, r;
            void* L = LuaGameState(mode);
            if (!L) { out = L"no game state\n"; return; }
            LuaRunIn(L, Utf8(args), r);
            out = L"[" + Widen(mode.c_str()) + L"] " + Widen(r.c_str()) + L"\n";
        }, 15000);
        return out;
    }
    if (name == L"log") return TailLog(args.empty() ? 40 : _wtoi(args.c_str()));
    if (name == L"peek") {  // peek <addr|+rva> [n]
        size_t e = args.find(L' ');
        uintptr_t a = ParseAddress(args.substr(0, e));
        int n = e == std::wstring::npos ? 64 : _wtoi(args.substr(e + 1).c_str());
        return HexDump(a, n);
    }
    if (name == L"str") {  // str <addr|+rva>: an MSVC std::string there
        std::string s;
        if (!ReadStdString(ParseAddress(args), s)) return L"(not a std::string)\n";
        return Widen(s.c_str()) + L"\n";
    }
    if (name == L"wstr") {
        std::wstring s;
        if (!ReadStdWString(ParseAddress(args), s)) return L"(not a std::wstring)\n";
        return s + L"\n";
    }
    if (name == L"dialogs") return DialogsText();
    if (name == L"rtti") return Widen(RttiName(ParseAddress(args)).c_str()) + L"\n";
    if (name == L"gcall") {  // gcall <+rva|addr> [args as hex, +rva allowed] : calls a game function on the game thread
        std::vector<uintptr_t> v;
        size_t p = 0;
        while (p < args.size()) {
            size_t e = args.find(L' ', p);
            std::wstring a = args.substr(p, e == std::wstring::npos ? std::wstring::npos : e - p);
            p = e == std::wstring::npos ? args.size() : e + 1;
            if (!a.empty()) v.push_back(ParseAddress(a));
        }
        if (v.empty()) return L"usage: gcall <fn> [a1 a2 a3 a4]\n";
        while (v.size() < 5) v.push_back(0);
        typedef uintptr_t (*Fn)(uintptr_t, uintptr_t, uintptr_t, uintptr_t);
        uintptr_t r = 0;
        bool ran = RunOnGameThread([&] { r = ((Fn)v[0])(v[1], v[2], v[3], v[4]); });
        wchar_t b[80];
        swprintf_s(b, L"%s -> %llX\n", ran ? L"called" : L"not run", (unsigned long long)r);
        return b;
    }
    if (name == L"tkey") {  // tkey open|up|down|enter|esc: the training menu
        std::wstring r;
        RunOnGameThread([&] { r = TrainingKey(args); }, 10000);
        Sleep(200);
        return r + L"; " + TailLog(2);
    }
    if (name == L"text") {  // text KEY1 KEY2 ...: the game's text for each key
        std::wstring out;
        size_t p = 0;
        while (p < args.size()) {
            size_t e = args.find(L' ', p);
            std::wstring k = args.substr(p, e == std::wstring::npos ? std::wstring::npos : e - p);
            p = e == std::wstring::npos ? args.size() : e + 1;
            if (k.empty()) continue;
            std::wstring t;
            GameText(Utf8(k), t);
            out += k + L" = " + t + L"\n";
        }
        return out;
    }
    if (name == L"unit") return UnitInfoByName(Utf8(args));
    if (name == L"press") return PressText(Utf8(args));
    if (name == L"menu") return MenuText();
    if (name == L"scan") return ScannerText();
    if (name == L"galaxy") return GalaxyText();
    if (name == L"reserve") return ReserveText();
    if (name == L"orders") return OrdersText();
    if (name == L"snap") return DevSnap();
    if (name == L"diff") {
        int a = 0, b = 0;
        swscanf_s(args.c_str(), L"%d %d", &a, &b);
        return DevDiff(a, b);
    }
    if (name == L"devmode") {  // devmode on|off: quiet speech, running in the background, game muted
        if (args == L"on") DevModeSet(true);
        else if (args == L"off") DevModeSet(false);
        return std::wstring(L"devmode ") + (DevModeOn() ? L"on" : L"off") + L"\n";
    }
    if (name == L"abil") return AbilitiesText();
    if (name == L"goals") {  // the helper's goals: id, rel, distance, name
        std::wstring out;
        RunOnGameThread([&] {
            for (const GoalInfo& g : ScannerGoals())
                out += std::to_wstring(g.id) + L" " + Widen(g.rel.c_str()) + L" " +
                       std::to_wstring((long long)g.dist) + L" " + g.display + L"\n";
        }, 10000);
        return out.empty() ? std::wstring(L"none\n") : out;
    }
    if (name == L"hkey") {  // hkey open|up|down|left|right|enter|home|esc: the mission helper
        unsigned vk = args == L"open" ? VK_OEM_6 : args == L"up" ? VK_UP : args == L"down" ? VK_DOWN
                    : args == L"left" ? VK_LEFT : args == L"right" ? VK_RIGHT : args == L"enter" ? VK_RETURN
                    : args == L"home" ? VK_HOME : args == L"esc" ? VK_ESCAPE : 0;
        if (!vk) return L"usage: hkey open|up|down|left|right|enter|home|esc";
        HelperKey(vk, true);
        Sleep(300);
        return TailLog(2);
    }
    if (name == L"obj") return ObjectivesText();
    if (name == L"akey") {  // akey open|up|down|enter|home|esc
        unsigned vk = args == L"open" ? VK_OEM_7 : args == L"up" ? VK_UP : args == L"down" ? VK_DOWN
                    : args == L"enter" ? VK_RETURN : args == L"home" ? VK_HOME : args == L"esc" ? VK_ESCAPE : 0;
        if (!vk) return L"usage: akey open|up|down|enter|home|esc\n";
        AbilitiesKey(vk);
        Sleep(300);
        return TailLog(2);
    }
    if (name == L"findobj") return DevFindObj(Utf8(args));
    if (name == L"recap") {  // recap <text>: sets the remembered story summary (tests)
        SetStoryRecap(args);
        return L"ok\n";
    }
    if (name == L"bdiff") {
        int a = 0, b = 0;
        swscanf_s(args.c_str(), L"%d %d", &a, &b);
        return DevDiffBytes(a, b);
    }
    if (name == L"post") {
        unsigned m = 0;
        unsigned long long w = 0;
        swscanf_s(args.c_str(), L"%x %llx", &m, &w);
        return DevPost(m, w);
    }
    if (name == L"hold") {
        unsigned vk = 0;
        int ms = 500;
        swscanf_s(args.c_str(), L"%x %d", &vk, &ms);
        return DevHold(vk, ms);
    }
    if (name == L"okey") {  // okey status|move|attackmove|event
        unsigned vk = args == L"status" ? VK_OEM_4 : (args == L"move" || args == L"attackmove") ? VK_END : args == L"event" ? VK_BACK : 0;
        if (!vk) return L"unknown";
        RunOnGameThread([&] { OrdersKey(vk, args == L"attackmove", vk == VK_END); }, 10000);
        Sleep(200);
        return TailLog(3);
    }
    if (name == L"rkey") {  // rkey f3|up|down|enter|esc
        unsigned vk = args == L"f3" ? VK_F3 : args == L"up" ? VK_UP : args == L"down" ? VK_DOWN
                    : args == L"enter" ? VK_RETURN : args == L"esc" ? VK_ESCAPE : args == L"left" ? VK_LEFT
                    : args == L"right" ? VK_RIGHT : args == L"space" ? VK_SPACE : 0;
        if (!vk) return L"unknown key";
        RunOnGameThread([&] { ReserveKey(vk); }, 15000);
        Sleep(200);
        return TailLog(3);
    }
    if (name == L"gkey") {  // gkey [ctrl+]pagedown|pageup|home|end|f2|up|down|enter|esc
        bool ctrl = args.find(L"ctrl+") != std::wstring::npos;
        std::wstring k = args.substr(args.rfind(L'+') == std::wstring::npos ? 0 : args.rfind(L'+') + 1);
        unsigned vk = k == L"pagedown" ? VK_NEXT : k == L"pageup" ? VK_PRIOR : k == L"home" ? VK_HOME
                    : k == L"end" ? VK_END : k == L"f2" ? VK_F2 : k == L"up" ? VK_UP : k == L"down" ? VK_DOWN
                    : k == L"enter" ? VK_RETURN : k == L"esc" ? VK_ESCAPE : k == L"f4" ? VK_F4 : k == L"space" ? VK_SPACE : 0;
        if (!vk) return L"unknown key";
        bool took = false;
        RunOnGameThread([&] { took = GalaxyKey(vk, ctrl, false); }, 15000);
        Sleep(200);
        return (took ? L"taken; " : L"not taken; ") + TailLog(2);
    }
    if (name == L"skey") {  // skey [ctrl+|shift+]pagedown|pageup|home|end: a scanner key press
        bool ctrl = args.find(L"ctrl+") != std::wstring::npos, shift = args.find(L"shift+") != std::wstring::npos;
        std::wstring k = args.substr(args.rfind(L'+') == std::wstring::npos ? 0 : args.rfind(L'+') + 1);
        unsigned vk = k == L"pagedown" ? VK_NEXT : k == L"pageup" ? VK_PRIOR : k == L"home" ? VK_HOME : k == L"end" ? VK_END : 0;
        if (!vk) return L"usage: skey [ctrl+|shift+]pagedown|pageup|home|end\n";
        RunOnGameThread([&] { ScannerKey(vk, ctrl, shift); }, 10000);
        Sleep(200);
        return TailLog(2);
    }
    if (name == L"nav") {  // nav up down enter ...: the menu keys as if the player pressed them
        std::wstring out;
        size_t p = 0;
        while (p < args.size()) {
            size_t e = args.find(L' ', p);
            std::wstring k = args.substr(p, e == std::wstring::npos ? std::wstring::npos : e - p);
            p = e == std::wstring::npos ? args.size() : e + 1;
            unsigned vk = k == L"up" ? VK_UP : k == L"down" ? VK_DOWN : k == L"left" ? VK_LEFT : k == L"right" ? VK_RIGHT
                        : k == L"enter" ? VK_RETURN : k == L"space" ? VK_SPACE : k == L"home" ? VK_HOME
                        : k == L"end" ? VK_END : k == L"esc" ? VK_ESCAPE : k == L"pageup" ? VK_PRIOR
                        : k == L"pagedown" ? VK_NEXT : k == L"tab" ? VK_TAB
                        : k == L"shift+tab" ? (0x10000u | VK_TAB) : 0;
            if (!vk) { out += L"unknown key " + k + L"\n"; continue; }
            std::wstring said;
            g_sayCapture = &said;
            bool took = MenuKey(vk);
            g_sayCapture = nullptr;
            out += k + (took ? L": taken\n" : L": not taken\n") + said;
            Sleep(300);
        }
        return out;
    }
    if (name == L"key") {  // key <vk hex or name> ...: WM_KEYDOWN + WM_KEYUP posted to the game window
        std::wstring out;
        size_t p = 0;
        while (p < args.size()) {
            size_t e = args.find(L' ', p);
            std::wstring k = args.substr(p, e == std::wstring::npos ? std::wstring::npos : e - p);
            p = e == std::wstring::npos ? args.size() : e + 1;
            if (k.empty()) continue;
            int vk = 0;
            if (k == L"tab") vk = VK_TAB;
            else if (k == L"enter") vk = VK_RETURN;
            else if (k == L"esc") vk = VK_ESCAPE;
            else if (k == L"up") vk = VK_UP;
            else if (k == L"down") vk = VK_DOWN;
            else if (k == L"left") vk = VK_LEFT;
            else if (k == L"right") vk = VK_RIGHT;
            else if (k == L"space") vk = VK_SPACE;
            else vk = (int)wcstol(k.c_str(), nullptr, 16);
            UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
            PostMessageW(g_api->window, WM_KEYDOWN, vk, 1 | (sc << 16));
            Sleep(60);
            PostMessageW(g_api->window, WM_KEYUP, vk, 1 | (sc << 16) | (1u << 30) | (1u << 31));
            Sleep(250);
            out += L"sent " + k + L"\n";
        }
        return out;
    }
    if (name == L"reload") {
        g_api->requestReload();
        return L"reload requested\n";
    }
    return L"unknown command, try help\n";
}

void Serve(SOCKET c) {
    std::string in;
    char buf[4096];
    DWORD start = GetTickCount();
    while (in.find('\n') == std::string::npos && GetTickCount() - start < 3000) {
        int n = recv(c, buf, sizeof buf, 0);
        if (n <= 0) break;
        in.append(buf, n);
    }
    while (!in.empty() && (in.back() == '\n' || in.back() == '\r')) in.pop_back();
    std::wstring answer;
    if (!in.empty()) {
        std::wstring w = Widen(in.c_str());
        LogLine(L"dev: " + w.substr(0, 300));
        answer = Dispatch(w);
    }
    std::string out = Utf8(answer);
    for (size_t off = 0; off < out.size();) {
        int n = send(c, out.data() + off, (int)(std::min<size_t>)(out.size() - off, 65536), 0);
        if (n <= 0) break;
        off += n;
    }
    shutdown(c, SD_SEND);
    closesocket(c);
}

DWORD WINAPI ServerThread(LPVOID) {
    while (!g_stop) {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(g_listen, &set);
        timeval tv = {0, 200000};
        if (select(0, &set, nullptr, nullptr, &tv) <= 0) continue;
        SOCKET c = accept(g_listen, nullptr, nullptr);
        if (c == INVALID_SOCKET) continue;
        Serve(c);
    }
    return 0;
}

}  // namespace

void DevServerStart() {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return;
    g_listen = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(kPort);
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    BOOL excl = TRUE;
    setsockopt(g_listen, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*)&excl, sizeof excl);
    if (bind(g_listen, (sockaddr*)&a, sizeof a) != 0 || listen(g_listen, 4) != 0) {
        LogLine(L"dev: cannot listen on 127.0.0.1:" + std::to_wstring(kPort) + L" (error " +
                std::to_wstring(WSAGetLastError()) + L")");
        closesocket(g_listen);
        g_listen = INVALID_SOCKET;
        return;
    }
    InterlockedExchange(&g_stop, 0);
    g_thread = CreateThread(nullptr, 0, ServerThread, nullptr, 0, nullptr);
    LogLine(L"dev: listening on 127.0.0.1:" + std::to_wstring(kPort));
}

void DevServerStop() {
    if (g_listen == INVALID_SOCKET) return;
    InterlockedExchange(&g_stop, 1);
    if (g_thread) {
        WaitForSingleObject(g_thread, 10000);
        CloseHandle(g_thread);
        g_thread = nullptr;
    }
    closesocket(g_listen);
    g_listen = INVALID_SOCKET;
    WSACleanup();
}

// Dev tools: snapshot of the game's .data section and a search of what changed between snapshots;
// holding a key down for a while (WM_KEYDOWN auto-repeat, then WM_KEYUP).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <string>
#include <vector>
#include "core.h"
#include "gameaddr.h"
#include "memtools.h"
#include "../memory.h"

namespace {
#define kDataRva (G->dataStart)  // .data of StarWarsG (pefile), per build (gameaddr.h)
#define kDataSize (G->dataSize)
std::vector<uint8_t> g_snap;
}  // namespace

std::wstring DevSnap() {
    g_snap.assign(kDataSize, 0);
    for (uintptr_t o = 0; o < kDataSize; o += 0x1000) {
        size_t n = (kDataSize - o) < 0x1000 ? (size_t)(kDataSize - o) : 0x1000;
        SafeRead(g_api->gameBase + G->dataStart + o, &g_snap[o], n);
    }
    return L"snapshot taken\n";
}

// diff <from> <to>: aligned ints that held "from" at the snapshot and hold "to" now.
std::wstring DevDiff(int from, int to) {
    if (g_snap.empty()) return L"no snapshot\n";
    std::wstring out;
    int shown = 0;
    std::vector<uint8_t> now(kDataSize, 0);
    for (uintptr_t o = 0; o < kDataSize; o += 0x1000) {
        size_t n = (kDataSize - o) < 0x1000 ? (size_t)(kDataSize - o) : 0x1000;
        SafeRead(g_api->gameBase + G->dataStart + o, &now[o], n);
    }
    for (uintptr_t o = 0; o + 4 <= kDataSize; o += 4) {
        int a = *(int*)&g_snap[o], b = *(int*)&now[o];
        if (a == from && b == to) {
            wchar_t s[64];
            swprintf_s(s, L"+%llX\n", (unsigned long long)(kDataRva + o));
            out += s;
            if (++shown >= 60) break;
        }
    }
    return out.empty() ? L"nothing\n" : out;
}

// hold <vk hex> <ms>: the key held down (as the keyboard would repeat it), then released.
std::wstring DevHold(unsigned vk, int ms) {
    DevModeKeysFromDev((DWORD)ms);
    UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    bool ext = vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN;
    LPARAM base = 1 | (sc << 16) | (ext ? (1 << 24) : 0);
    PostMessageW(g_api->window, WM_KEYDOWN, vk, base);
    for (int t = 0; t < ms; t += 33) {
        Sleep(33);
        PostMessageW(g_api->window, WM_KEYDOWN, vk, base | (1 << 30));
    }
    PostMessageW(g_api->window, WM_KEYUP, vk, base | (1u << 30) | (1u << 31));
    return L"held\n";
}

// bdiff <from> <to>: bytes that held "from" at the snapshot and hold "to" now.
std::wstring DevDiffBytes(int from, int to) {
    if (g_snap.empty()) return L"no snapshot\n";
    std::vector<uint8_t> now(kDataSize, 0);
    for (uintptr_t o = 0; o < kDataSize; o += 0x1000) {
        size_t n = (kDataSize - o) < 0x1000 ? (size_t)(kDataSize - o) : 0x1000;
        SafeRead(g_api->gameBase + G->dataStart + o, &now[o], n);
    }
    std::wstring out;
    int shown = 0;
    for (uintptr_t o = 0; o < kDataSize; ++o)
        if (g_snap[o] == (uint8_t)from && now[o] == (uint8_t)to) {
            wchar_t b[32];
            swprintf_s(b, L"+%llX\n", (unsigned long long)(kDataRva + o));
            out += b;
            if (++shown >= 80) break;
        }
    return out.empty() ? L"nothing\n" : out;
}

// post <msg hex> <wparam hex>: a window message to the game window (dev only).
std::wstring DevPost(unsigned msg, unsigned long long wp) {
    DevModeKeysFromDev(200);
    PostMessageW(g_api->window, msg, (WPARAM)wp, 0);
    return L"posted\n";
}

// findobj <text>: pointers in the game's .data to objects whose std::string at +0 (or +off given
// as "text@off") equals text.
std::wstring DevFindObj(const std::string& arg) {
    std::string text = arg;
    size_t off = 0, at = arg.rfind('@');
    if (at != std::string::npos) {
        text = arg.substr(0, at);
        off = strtoul(arg.c_str() + at + 1, nullptr, 16);
    }
    std::wstring out;
    std::vector<uint8_t> data(kDataSize, 0);
    for (uintptr_t o = 0; o < kDataSize; o += 0x1000) {
        size_t n = (kDataSize - o) < 0x1000 ? (size_t)(kDataSize - o) : 0x1000;
        SafeRead(g_api->gameBase + G->dataStart + o, &data[o], n);
    }
    int found = 0;
    for (uintptr_t o = 0; o + 8 <= kDataSize && found < 20; o += 8) {
        uintptr_t p = *(uintptr_t*)&data[o];
        if (p < 0x10000000000ull || p > 0x7FF000000000ull) continue;
        std::string s;
        if (ReadStdString(p + off, s) && s == text) {
            wchar_t b[80];
            swprintf_s(b, L"+%llX -> %llX\n", (unsigned long long)(kDataRva + o), (unsigned long long)p);
            out += b;
            ++found;
        }
    }
    return out.empty() ? L"nothing\n" : out;
}

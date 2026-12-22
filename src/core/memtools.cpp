// Guarded memory reading for the dev server and for the readers of game structures.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <string>
#include "core.h"
#include "memtools.h"
#include "../memory.h"

uintptr_t ParseAddress(const std::wstring& s) {
    if (s.empty()) return 0;
    if (s[0] == L'+') return g_api->gameBase + wcstoull(s.c_str() + 1, nullptr, 16);
    return (uintptr_t)wcstoull(s.c_str(), nullptr, 16);
}

bool ReadPtr(uintptr_t a, uintptr_t& out) { return SafeRead(a, &out, sizeof out); }

// MSVC x64 std::string: 16-byte buffer (or pointer), size at +16, capacity at +24.
bool ReadStdString(uintptr_t a, std::string& out) {
    uint64_t size = 0, cap = 0;
    if (!SafeRead(a + 16, &size, 8) || !SafeRead(a + 24, &cap, 8)) return false;
    if (size > 4096 || cap < size || cap > (1ull << 32)) return false;
    uintptr_t data = a;
    if (cap >= 16 && !ReadPtr(a, data)) return false;
    out.resize((size_t)size);
    return size == 0 || SafeRead(data, &out[0], (size_t)size);
}

bool ReadStdWString(uintptr_t a, std::wstring& out) {
    uint64_t size = 0, cap = 0;
    if (!SafeRead(a + 16, &size, 8) || !SafeRead(a + 24, &cap, 8)) return false;
    if (size > 4096 || cap < size || cap > (1ull << 32)) return false;
    uintptr_t data = a;
    if (cap >= 8 && !ReadPtr(a, data)) return false;
    out.resize((size_t)size);
    return size == 0 || SafeRead(data, &out[0], (size_t)size * 2);
}

std::wstring HexDump(uintptr_t a, int n) {
    if (n <= 0 || n > 4096) n = 64;
    std::wstring out;
    for (int row = 0; row < n; row += 16) {
        uint8_t b[16];
        int len = (n - row) < 16 ? (n - row) : 16;
        wchar_t line[200];
        swprintf_s(line, L"%016llX ", (unsigned long long)(a + row));
        out += line;
        if (!SafeRead(a + row, b, len)) {
            out += L"(unreadable)\n";
            break;
        }
        for (int i = 0; i < 16; ++i) {
            if (i < len) {
                swprintf_s(line, L"%02X ", b[i]);
                out += line;
            } else {
                out += L"   ";
            }
        }
        out += L" ";
        for (int i = 0; i < len; ++i) out += (b[i] >= 32 && b[i] < 127) ? (wchar_t)b[i] : L'.';
        out += L"\n";
    }
    return out;
}

static bool CopyGuarded(uintptr_t data, const wchar_t* src, size_t chars, uintptr_t sizeField) {
    __try {
        memcpy((void*)data, src, chars * 2);
        ((wchar_t*)data)[chars] = 0;
        *(uint64_t*)sizeField = chars;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool WriteStdWStringInPlace(uintptr_t a, const std::wstring& text) {
    uint64_t size = 0, cap = 0;
    if (!SafeRead(a + 16, &size, 8) || !SafeRead(a + 24, &cap, 8) || cap < size || cap > (1ull << 32)) return false;
    if (text.size() > cap) return false;  // would need a new buffer from the game's heap
    uintptr_t data = a;
    if (cap >= 8 && !ReadPtr(a, data)) return false;
    return CopyGuarded(data, text.c_str(), text.size(), a + 16);
}

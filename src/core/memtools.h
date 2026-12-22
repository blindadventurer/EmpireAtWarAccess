#pragma once
#include <cstdint>
#include <string>

// "+RVA" (hex, from the game's image base) or an absolute hex address.
uintptr_t ParseAddress(const std::wstring& s);
bool ReadPtr(uintptr_t a, uintptr_t& out);
bool ReadStdString(uintptr_t a, std::string& out);    // MSVC x64 std::string
bool ReadStdWString(uintptr_t a, std::wstring& out);  // MSVC x64 std::wstring
std::wstring HexDump(uintptr_t a, int n);
// Overwrites an MSVC std::wstring's text in its own buffer when it fits (never reallocates).
bool WriteStdWStringInPlace(uintptr_t a, const std::wstring& text);

// What the Lua function "native" can tell about game userdata (wrappers of game objects).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <string>
#include "core.h"
#include "luanative.h"
#include "memtools.h"
#include "rtti.h"
#include "text.h"
#include "../log.h"
#include "../memory.h"

std::string NativeDescribe(uintptr_t p) {
    char b[160];
    sprintf_s(b, "ud %llX rtti(block)=%s", (unsigned long long)p, RttiName(p).c_str());
    std::string out = b;
    uintptr_t inner = 0;
    if (ReadPtr(p, inner)) {
        sprintf_s(b, " *=%llX rtti(*)=%s", (unsigned long long)inner, RttiName(inner).c_str());
        out += b;
    }
    uint8_t bytes[0x60] = {};
    if (SafeRead(p, bytes, sizeof bytes)) {
        out += " bytes";
        for (int i = 0; i < 0x60; i += 8) {
            sprintf_s(b, " +%02X:%016llX", i, *(unsigned long long*)(bytes + i));
            out += b;
        }
    }
    return out;
}

// GameObjectTypeWrapper +0x28 SmartPtr<GameObjectTypeClass>; GameObjectTypeClass +0x120 TextNameID
// (FoCAPI rvas.h, release build). The name is the game text of that key, else the key itself.
std::string NativeTypeText(uintptr_t ud) {
    uintptr_t wrapper = 0, type = 0;
    if (!ReadPtr(ud, wrapper) || !ReadPtr(wrapper + 0x28, type)) return "";
    if (RttiName(type) != "GameObjectTypeClass") return "";
    std::string key;
    if (!ReadStdString(type + 0x120, key) || key.empty()) return "";
    std::wstring text;
    if (!GameText(key, text) || text.empty()) return "";
    return Utf8(text);
}

// The GameObjectTypeClass* of a type wrapper, as hex ("" if not one).
std::string NativeTypePointer(uintptr_t ud) {
    uintptr_t wrapper = 0, type = 0;
    if (!ReadPtr(ud, wrapper) || !ReadPtr(wrapper + 0x28, type)) return "";
    if (RttiName(type) != "GameObjectTypeClass") return "";
    char b[32];
    sprintf_s(b, "%llX", (unsigned long long)type);
    return b;
}

// GameObjectWrapper +0x60 -> GameObjectClass (release build, checked 2026-11-29: its +0x50 is the
// Lua Get_Object_ID).
std::string NativeObjectPointer(uintptr_t ud) {
    uintptr_t wrapper = 0, obj = 0;
    if (!ReadPtr(ud, wrapper) || RttiName(wrapper) != "GameObjectWrapper" || !ReadPtr(wrapper + 0x60, obj)) return "";
    if (RttiName(obj) != "GameObjectClass") return "";
    char b[32];
    sprintf_s(b, "%llX", (unsigned long long)obj);
    return b;
}

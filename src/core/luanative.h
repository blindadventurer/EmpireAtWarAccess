#pragma once
#include <cstdint>
#include <string>

// Services behind the Lua function "native" (luanative.cpp), on the game thread.
std::string NativeDescribe(uintptr_t userdata);  // exploration: address, RTTI, bytes
std::string NativeTypeText(uintptr_t userdata);  // display name of a GameObjectTypeWrapper
std::string NativeObjectPointer(uintptr_t userdata);  // GameObjectClass* of a GameObjectWrapper, hex, "" if none
std::string NativeTypePointer(uintptr_t userdata);    // GameObjectTypeClass* of a type wrapper, hex

#pragma once
#include <cstdint>
#include <string>

// Class name of a polymorphic object ("GUIGadgetPushbuttonClass"), "" if unreadable.
std::string RttiName(uintptr_t object);

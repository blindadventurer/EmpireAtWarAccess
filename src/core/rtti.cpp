// MSVC x64 RTTI: the class name of any polymorphic game object, read from its vtable.
// vtable[-1] -> RTTICompleteObjectLocator {sig, offset, cdOffset, typeDescRVA, hierRVA, selfRVA};
// TypeDescriptor {vfptr, spare, name ".?AVName@@"}. RVAs are relative to the image base.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mutex>
#include <string>
#include <unordered_map>
#include "core.h"
#include "memtools.h"
#include "rtti.h"
#include "../memory.h"

std::string RttiName(uintptr_t object) {
    uintptr_t vt = 0, col = 0;
    if (!ReadPtr(object, vt) || !ReadPtr(vt - 8, col)) return {};
    static std::mutex lock;
    static std::unordered_map<uintptr_t, std::string> cache;
    {
        std::lock_guard<std::mutex> l(lock);
        auto it = cache.find(vt);
        if (it != cache.end()) return it->second;
    }
    uint32_t sig = 0, td = 0;
    if (!SafeRead(col, &sig, 4) || sig != 1 || !SafeRead(col + 12, &td, 4)) return {};
    char name[160] = {};
    if (!SafeReadCString(g_api->gameBase + td + 16, name, sizeof name)) return {};
    std::string n = name;
    if (n.rfind(".?AV", 0) == 0 || n.rfind(".?AU", 0) == 0) n = n.substr(4);
    size_t at = n.find("@@");
    if (at != std::string::npos) n = n.substr(0, at);
    std::lock_guard<std::mutex> l(lock);
    cache[vt] = n;
    return n;
}

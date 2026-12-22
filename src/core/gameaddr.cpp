// The per-build address tables (see gameaddr.h). Forces of Corruption: proven live 2026-11-28/29,
// the sources of each value are in NOTEBOOK.md (Proven facts) and the comments where it is used.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "gameaddr.h"

namespace {

const GameAddrs kFoC = {
    L"Forces of Corruption, StarWarsG 2024-10-04", 0x67002393, 0xCC0000, true,
    // globals
    0xB153E0, 0xB15418, 0xA16FD0, 0xA60DF0, 0xB27F60, 0xB27A10,
    0xB2ED18, 0xB306D0, 0xB2F020, 0xB30350, 0xA2AA78, 0xA7BC58, 0xA78510,
    0x8673A0, 0x8792F8,
    0x9CF000, 0x175E40, 0x7FD000,
    // functions
    0x769C58, 0x294A40, 0x294A70, 0x294BC0, 0x3973B0, 0x261A70, 0x3BB2D0,
    0x2CBB80, 0x2ABA70, 0x17D070, 0x2AC5C0, 0x281C70, 0x281DF0,
    0x281AC0, 0x28AA50, 0x28AAA0, 0x28AF00, 0x28AFB0,
    0x347580, 0x347850, 0x3B01F0, 0x3ACEE0, 0x3AD330,
    0x3AF290, 0x3AF450, 0x403AB0, 0x404100, 0x3BA180,
    0x4D8AE0, 0x4D6FD0, 0x42EDF0, 0x497140, 0x3DE570, 0x3CAAE0,
    0x2E5340, 0x2804D0, 0x448C20, 0x3A1B0, 0x7B9DA0, 0x340920,
    0x1E9150, 0x1D02A0, 0x1D01E0,
    // Forces of Corruption only
    0x326A30, 0x398670, 0x3986B0, 0x39BBD0, 0x48F4D0,
    0x4B4210, 0x4B5320, 0x3DE390, 0x3CEAB0,
    0x3CAF30, 0x3D24B0, 0x523780, 0x5237B0, 0x523810, 0x523950,
};

// Empire at War (GameData\StarWarsG.exe, Steam 2024-10-04 patch). Function and global RVAs ported
// from the FoC table by tools\port_rvas.py (masked-byte match of the function, or the disp32 at the
// same spot of matched referencing functions; votes in research\port_eaw.txt), 2026-11-29.
// NOT registered in kTables yet: the classes are smaller in EaW (CommandBarClass 0x22D0 vs 0x2B80,
// GameObjectTypeClass 0x2258 vs 0x2990, GameObjectClass 0x678 vs 0x8E0 in the debug PDBs), so the
// field offsets used all over the core must be ported first (next step), or the core would read
// wrong fields. 0 = not found yet (popCountA, countExisting, canQueue, spaceCanReinforce: EaW's
// SpaceModeClass slot +0x268 = +45E260 has another length, HYPOTHESIS) or FoC only.
const GameAddrs kEaW = {
    L"Empire at War, StarWarsG 2024-10-04", 0x670021BB, 0xBD8000, false,
    // globals
    0xA3CDF0, 0xA3CE28, 0x94A6A0, 0x988C80, 0xA4F4E0, 0xA4EDE0,
    0xA55290, 0xA56388, 0xA55590, 0x956D60, 0, 0x9A3968, 0x9A0260,
    0x7BAB58, 0x7C8478,
    0x903000, 0x162720, 0x75D000,
    // functions
    0x6CBB48, 0x261600, 0x261630, 0x261780, 0x350E30, 0x22EDA0, 0x3718A0,
    0x275950, 0, 0x16D2F0, 0x28DBE0, 0x24E670, 0,
    0x24E4C0, 0x2561F0, 0x256240, 0x256690, 0x256740,
    0x30B4B0, 0x30B6E0, 0x366D50, 0x364040, 0x364490,
    0x365A70, 0x365C30, 0x3A5250, 0x3A58A0, 0x370740,
    0x45FAD0, 0, 0x3CF720, 0, 0x387CA0, 0x37C9D0,
    0x2B5270, 0x24D590, 0x3E2810, 0x37A40, 0x71BF50, 0x305360,
    0, 0, 0,
    // Forces of Corruption only (hasAbility +351FD0 ported, kept for later)
    0, 0, 0x351FD0, 0, 0,
    0, 0, 0, 0,
    0, 0, 0, 0, 0, 0,
};

const GameAddrs* const kTables[] = {&kFoC};  // kEaW joins when its field offsets are ported

}  // namespace

const GameAddrs* G = nullptr;

bool GameAddrsSelect(uintptr_t base) {
    auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    for (const GameAddrs* t : kTables)
        if (nt->FileHeader.TimeDateStamp == t->timeStamp && nt->OptionalHeader.SizeOfImage == t->sizeOfImage) {
            G = t;
            return true;
        }
    G = nullptr;
    return false;
}

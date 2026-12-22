// Reader of the game's dialog system (GUIDialogManagerClass, the menus built from GUIDIALOGS.RC).
// Layouts from StarWarsI.pdb (tools\pdbtypes), checked against StarWarsG live:
//   manager +0x00 SystemInitialized, +0x08 RCDataFileName, +0x28 HDataFileName,
//           +0x90 ActiveDialogList (std::list<GUIDialogClass*>)
//   dialog  +0x00 ID, +0x08 IDName, +0xB8 ScreenPosition {pos, size}, +0xC8 GadgetList, +0xD8 CurrentState
//   listbox entry (release): +0x00 EntryID, +0x98 EntryTextFields vector (0x50 each, wstring at +0)
//   gadget  +0x08 ID, +0x10 IDName, +0x30 Kind, +0x44 GadgetRelPosition, +0x58 CaptionTemp (wstring),
//           +0x78 IsEnabled, +0x79 IsVisible, +0x80 ParentDialog, +0x92 FlagHasKeyboardInputFocus
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstddef>
#include <cstdio>
#include "core.h"
#include "gameaddr.h"
#include "gui.h"
#include "memtools.h"
#include "rtti.h"
#include "text.h"
#include "../log.h"
#include "../memory.h"

namespace {

uintptr_t g_manager = 0;

bool EndsWithI(const std::string& s, const char* tail) {
    size_t n = strlen(tail);
    return s.size() >= n && _stricmp(s.c_str() + s.size() - n, tail) == 0;
}

bool LooksLikeManager(uintptr_t a) {
    uint8_t init = 0;
    std::string rc, h;
    return SafeRead(a, &init, 1) && init == 1 && ReadStdString(a + 0x08, rc) && EndsWithI(rc, ".rc") &&
           ReadStdString(a + 0x28, h) && EndsWithI(h, ".h");
}

// Walks an MSVC std::list<T*> {head, size}: node {next, prev, value}.
template <class F> void ForList(uintptr_t list, F f, int limit = 2000) {
    uintptr_t head = 0, node = 0;
    if (!ReadPtr(list, head) || !ReadPtr(head, node)) return;
    for (int i = 0; node && node != head && i < limit; ++i) {
        uintptr_t value = 0;
        if (!ReadPtr(node + 0x10, value)) return;
        f(value);
        if (!ReadPtr(node, node)) return;
    }
}

std::wstring WStr(uintptr_t a) {
    std::wstring s;
    return ReadStdWString(a, s) ? s : std::wstring();
}

void ReadListbox(uintptr_t g, GadgetInfo& gi) {
    uintptr_t begin = 0, end = 0;
    SafeRead(g + 0xC4, &gi.selected, 4);
    if (!ReadPtr(g + 0xA8, begin) || !ReadPtr(g + 0xB0, end) || end < begin) return;
    size_t n = (end - begin) / 8;
    if (n > 500) n = 500;
    for (size_t i = 0; i < n; ++i) {
        uintptr_t entry = 0, fb = 0, fe = 0;
        if (!ReadPtr(begin + i * 8, entry) || !ReadPtr(entry + 0x98, fb) || !ReadPtr(entry + 0xA0, fe)) continue;
        std::wstring line;
        for (uintptr_t f = fb; f < fe && f < fb + 0x50 * 8; f += 0x50) {
            std::wstring t = WStr(f);
            if (t.empty()) continue;
            if (!line.empty()) line += L", ";
            line += t;
        }
        gi.entries.push_back(line);
    }
}

// Game texts carry "\n" as two characters and real line breaks; both read as a pause.
std::wstring Speakable(std::wstring s) {
    for (size_t p; (p = s.find(L"\\n")) != std::wstring::npos;) s.replace(p, 2, L" ");
    for (auto& c : s)
        if (c == L'\n' || c == L'\r' || c == L'\t') c = L' ';
    std::wstring out;
    for (wchar_t c : s)
        if (!(c == L' ' && !out.empty() && out.back() == L' ')) out += c;
    while (!out.empty() && out.back() == L' ') out.pop_back();
    return out;
}

GadgetInfo ReadGadget(uintptr_t g) {
    GadgetInfo gi;
    gi.ptr = g;
    gi.cls = RttiName(g);
    SafeRead(g + 0x08, &gi.id, 4);
    ReadStdString(g + 0x10, gi.idName);
    SafeRead(g + 0x30, &gi.kind, 4);
    SafeRead(g + 0x44, gi.rect, 16);
    SafeRead(g + 0x78, &gi.enabled, 1);
    SafeRead(g + 0x79, &gi.visible, 1);
    SafeRead(g + 0x92, &gi.focus, 1);
    // Pushbuttons: the text the game draws is a wstring at +0x3A0 in the release build (found
    // 2026-11-29 on the quit dialog: "Yes" there while CaptionTemp held "[[ BUTTON ]]"; +0x4A0 of
    // the PDB read garbage). CaptionTemp below is the fallback.
    if (gi.cls == "GUIGadgetPushbuttonClass") {
        gi.text = WStr(g + 0x3A0);
    } else if (gi.cls == "GUIGadgetRadiobuttonClass") {
        bool st = false;
        SafeRead(g + 0x98, &st, 1);
        gi.checked = st ? 1 : 0;
    } else if (gi.cls == "GUIGadgetTextClass") {
        gi.text = WStr(g + 0xB8);
        // Template defaults the game leaves in unused rows (battle end screen 2026-11-29: unit name
        // slots read "Static", the bounty line "bounty").
        if (gi.text == L"Static" || (gi.text == L"bounty" && gi.idName == "IDC_STATIC_BOUNTY")) {
            gi.text.clear();
            gi.noCaption = true;
        }
    } else if (gi.cls == "GUIGadgetCheckboxClass") {
        gi.text = WStr(g + 0x220);
        bool st = false;
        SafeRead(g + 0x98, &st, 1);
        gi.checked = st ? 1 : 0;
    } else if (gi.cls == "GUIGadgetComboboxClass") {
        gi.text = WStr(g + 0x98);
        SafeRead(g + 0xD8, &gi.selected, 4);  // SelectedEntryID
    } else if (gi.cls == "GUIGadgetEditboxClass" || gi.cls == "GUIGadgetIMEEditboxClass") {
        gi.text = WStr(g + 0xF0);
    } else if (gi.cls == "GUIGadgetListboxClass") {
        ReadListbox(g, gi);
    } else if (gi.cls == "GUIGadgetTrackbarSliderClass") {
        SafeRead(g + 0x9C, &gi.percent, 4);
    }
    if (gi.text.empty() && !gi.noCaption) {
        // CaptionTemp, unless it is one of the dialog templates' placeholders the game never shows
        // ("USER STRING 1 HERE", "[[ BUTTON ]]": message boxes fill or hide those gadgets).
        std::wstring cap = WStr(g + 0x58);
        bool placeholder = cap.find(L"USER STRING") != std::wstring::npos || cap.rfind(L"[[", 0) == 0 ||
                           cap == L"Static" || (cap == L"bounty" && gi.idName == "IDC_STATIC_BOUNTY");
        if (!placeholder) gi.text = cap;
    }
    gi.text = Speakable(Translate(gi.text));
    for (auto& e : gi.entries) e = Speakable(Translate(e));
    if (gi.cls == "GUIGadgetCustomImageClass") gi.text.clear();  // an image's caption is its texture name
    return gi;
}

}  // namespace

uintptr_t DialogManager() {
    if (g_manager && LooksLikeManager(g_manager)) return g_manager;
    g_manager = 0;
    const uintptr_t candidates[] = {G->gamePlayUI, G->dialogManager};  // tools\map_globals.py
    for (uintptr_t rva : candidates)
        if (LooksLikeManager(g_api->gameBase + rva)) return g_manager = g_api->gameBase + rva;
    // Fallback: scan .data (RVA 0x9CF000, 0x175B40 bytes) for the manager's shape.
    for (uintptr_t a = g_api->gameBase + G->dataStart; a < g_api->gameBase + G->dataStart + G->dataSize - 0x300; a += 8)
        if (LooksLikeManager(a)) {
            wchar_t s[80];
            swprintf_s(s, L"gui: dialog manager found by scan at +%llX", (unsigned long long)(a - g_api->gameBase));
            LogLine(s);
            return g_manager = a;
        }
    return 0;
}

std::vector<DialogInfo> ReadActiveDialogs() {
    std::vector<DialogInfo> out;
    uintptr_t m = DialogManager();
    if (!m) return out;
    ForList(m + 0x90, [&](uintptr_t d) {
        DialogInfo di;
        di.ptr = d;
        SafeRead(d, &di.id, 4);
        ReadStdString(d + 0x08, di.idName);
        SafeRead(d + 0xB8, di.rect, 16);
        SafeRead(d + 0xD8, &di.state, 4);
        ForList(d + 0xC8, [&](uintptr_t g) { di.gadgets.push_back(ReadGadget(g)); });
        out.push_back(std::move(di));
    });
    return out;
}

std::wstring DialogsText() {
    std::vector<DialogInfo> ds;
    uintptr_t m = 0;
    RunOnGameThread([&] {
        m = DialogManager();
        ds = ReadActiveDialogs();
    });
    wchar_t b[300];
    swprintf_s(b, L"manager +%llX, %zu active dialogs\n", m ? (unsigned long long)(m - g_api->gameBase) : 0ull, ds.size());
    std::wstring out = b;
    for (const DialogInfo& d : ds) {
        uintptr_t cb = 0;
        ReadPtr(d.ptr + 0xE8, cb);
        swprintf_s(b, L"dialog %S %llX id %d state %d callback +%llX, %zu gadgets\n", d.idName.c_str(),
                   (unsigned long long)d.ptr, d.id, d.state,
                   cb ? (unsigned long long)(cb - g_api->gameBase) : 0ull, d.gadgets.size());
        out += b;
        for (const GadgetInfo& g : d.gadgets) {
            swprintf_s(b, L"  %llX %S %S kind %d%s%s%s at %.3f,%.3f %.3fx%.3f: ", (unsigned long long)g.ptr, g.cls.c_str(), g.idName.c_str(), g.kind,
                       g.enabled ? L"" : L" disabled", g.visible ? L"" : L" hidden", g.focus ? L" FOCUS" : L"", g.rect[0],
                       g.rect[1], g.rect[2], g.rect[3]);
            out += b + g.text;
            if (g.checked >= 0) out += g.checked ? L" [x]" : L" [ ]";
            if (g.selected >= 0 && !g.entries.empty()) out += L" (selected " + std::to_wstring(g.selected) + L")";
            for (size_t i = 0; i < g.entries.size() && i < 30; ++i) out += L"\n      - " + g.entries[i];
            out += L"\n";
        }
    }
    return out;
}

// ---- pressing -----------------------------------------------------------------------------------

namespace {

// GUICallbackMsg (StarWarsI.pdb, size 0x70), the message a gadget sends to its dialog's callback.
struct GuiCallbackMsg {
    int Message;                // GUICallbackMsgType
    std::string GadgetName;     // +0x08
    bool BoolParam;             // +0x28
    int IntParam;               // +0x2C
    int IntParam2;              // +0x30
    unsigned UIntParam;         // +0x34
    float FloatParam;           // +0x38
    std::wstring StringParam;   // +0x40
    std::wstring* ReturnString; // +0x60
    int* ReturnInt;             // +0x68
};
static_assert(offsetof(GuiCallbackMsg, GadgetName) == 0x08, "layout");
static_assert(offsetof(GuiCallbackMsg, BoolParam) == 0x28, "layout");
static_assert(offsetof(GuiCallbackMsg, FloatParam) == 0x38, "layout");
static_assert(offsetof(GuiCallbackMsg, StringParam) == 0x40, "layout");
static_assert(offsetof(GuiCallbackMsg, ReturnInt) == 0x68, "layout");
static_assert(sizeof(GuiCallbackMsg) == 0x70, "layout");

typedef void (*GuiCallbackFn)(const GuiCallbackMsg&);

bool InImage(uintptr_t a) { return a > g_api->gameBase + 0x1000 && a < g_api->gameBase + G->textEnd; }  // .text

bool CallDialog(uintptr_t dialog, int message, const std::string& gadget, int intParam, bool boolParam,
                float floatParam, int intParam2) {
    uintptr_t cb = 0;
    if (!ReadPtr(dialog + 0xE8, cb) || !InImage(cb)) return false;
    GuiCallbackMsg msg{};
    msg.Message = message;
    msg.GadgetName = gadget;
    msg.IntParam = intParam;
    msg.IntParam2 = intParam2;
    msg.BoolParam = boolParam;
    msg.FloatParam = floatParam;
    std::wstring ret;
    int retInt = 0;
    msg.ReturnString = &ret;
    msg.ReturnInt = &retInt;
    ((GuiCallbackFn)cb)(msg);
    return true;
}

}  // namespace

// On the game thread.
bool GuiSend(uintptr_t dialog, int message, const std::string& gadget, int intParam, bool boolParam, float floatParam,
             int intParam2) {
    wchar_t b[200];
    swprintf_s(b, L"gui: message %d to dialog %llX gadget %S int %d int2 %d bool %d", message, (unsigned long long)dialog,
               gadget.c_str(), intParam, intParam2, (int)boolParam);
    LogLine(b);
    return CallDialog(dialog, message, gadget, intParam, boolParam, floatParam, intParam2);
}

std::wstring PressText(const std::string& gadget) {
    std::wstring result = L"no such gadget in the active dialogs\n";
    RunOnGameThread([&] {
        for (const DialogInfo& d : ReadActiveDialogs())
            for (const GadgetInfo& g : d.gadgets)
                if (_stricmp(g.idName.c_str(), gadget.c_str()) == 0) {
                    result = GuiSend(d.ptr, 1, g.idName, 0, false, 0) ? L"pressed\n" : L"dialog has no callback\n";
                    return;
                }
    });
    return result;
}

// Menu navigation: speaks the game's dialogs (GUIDialogManagerClass) and drives them by keyboard.
// While a dialog with something to press is on top: Up/Down move through its items (screen order),
// Home repeats, Enter or Space presses / toggles, Left/Right move a slider or a list. Enter on a
// list or drop-down list opens it as a mod-side list (PickKey): arrows, letters, Enter, Escape. Pressing sends
// the gadget's own message to the dialog's callback (gui.cpp, GuiSend). Esc stays the game's.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <string>
#include <vector>
#include "core.h"
#include "../lang.h"
#include "gui.h"
#include "menu.h"
#include "../log.h"
#include "memtools.h"
#include "../memory.h"
#include "text.h"
#include "gameaddr.h"

namespace {

enum class Kind { Button, Checkbox, Radio, Slider, Listbox, Combobox, Editbox, Text };

struct Item {
    uintptr_t gadget = 0, dialog = 0;
    std::string idName;
    Kind kind = Kind::Text;
    std::wstring label;
    std::wstring range;  // a slider's end labels ("от Off до Max")
    bool colorSlot = false;  // a player color box: its entries are color squares
    bool enabled = true;
};

// Game-thread state (only the window procedure and game-thread jobs touch it).
uintptr_t g_dialog = 0;      // the dialog being navigated
std::string g_dialogName;
std::vector<Item> g_items;
int g_index = 0;
std::string g_currentName;   // IDName of the current item, to keep it over refreshes
volatile LONG g_stop = 0;
HANDLE g_thread = nullptr;
std::vector<WPARAM> g_swallowChars;

bool IsInteractive(const GadgetInfo& g) {
    return g.cls == "GUIGadgetPushbuttonClass" || g.cls == "GUIGadgetCheckboxClass" ||
           g.cls == "GUIGadgetRadiobuttonClass" || g.cls == "GUIGadgetTrackbarSliderClass" ||
           g.cls == "GUIGadgetListboxClass" || g.cls == "GUIGadgetComboboxClass" ||
           g.cls == "GUIGadgetEditboxClass" || g.cls == "GUIGadgetIMEEditboxClass";
}

Kind KindOf(const GadgetInfo& g) {
    if (g.cls == "GUIGadgetPushbuttonClass") return Kind::Button;
    if (g.cls == "GUIGadgetCheckboxClass") return Kind::Checkbox;
    if (g.cls == "GUIGadgetRadiobuttonClass") return Kind::Radio;
    if (g.cls == "GUIGadgetTrackbarSliderClass") return Kind::Slider;
    if (g.cls == "GUIGadgetListboxClass") return Kind::Listbox;
    if (g.cls == "GUIGadgetComboboxClass") return Kind::Combobox;
    if (g.cls == "GUIGadgetEditboxClass" || g.cls == "GUIGadgetIMEEditboxClass") return Kind::Editbox;
    return Kind::Text;
}

bool IsTitle(const GadgetInfo& g) {
    return g.cls == "GUIGadgetTextClass" &&
           (g.idName.find("HEADER") != std::string::npos || g.idName.find("TITLE") != std::string::npos ||
            g.idName == "IDC_STATIC_OPTIONS" || g.idName == "IDC_STATIC_MEDIUM");
}

// A readable name from an IDName when the gadget has no text: IDC_MAIN_OPTIONS_MODS -> "mods".
std::wstring NameFromId(const std::string& id) {
    std::string s = id;
    if (s.rfind("IDC_", 0) == 0) s = s.substr(4);
    size_t last = s.rfind('_');
    std::string tail = last == std::string::npos ? s : s.substr(last + 1);
    std::wstring out;
    for (char c : tail) out += (wchar_t)tolower((unsigned char)c);
    return out;
}

// IDC_STAGING_MAP_LIST -> "staging map list"; TEXT_MODS_OPTIONS -> "mods options".
std::wstring HumanId(const std::string& id) {
    std::string s = id;
    if (s.rfind("IDC_", 0) == 0) s = s.substr(4);
    else if (s.rfind("TEXT_", 0) == 0) s = s.substr(5);
    std::wstring out;
    for (char c : s) out += c == '_' ? L' ' : (wchar_t)tolower((unsigned char)c);
    return out;
}

const DialogInfo* TopDialog(const std::vector<DialogInfo>& ds) {
    for (auto it = ds.rbegin(); it != ds.rend(); ++it) {
        int n = 0;
        for (const GadgetInfo& g : it->gadgets)
            if (g.visible && IsInteractive(g) && g.cls != "GUIGadgetPushbuttonClass") ++n;
            else if (g.visible && g.enabled && g.cls == "GUIGadgetPushbuttonClass" && !g.text.empty()) ++n;
        if (n > 0) return &*it;
    }
    return nullptr;
}

// Remake 5.0 (2026-11-30) keeps texts its own text file lacks as keys ("TEXT_MAIN_MENU",
// "TEXT_SINGLE_PLAYER_GAMES_MENU_TITLE") and shows its loading screen with the layout's
// placeholders ("current planet name", "Name 0" .. "Name 8"): none of them is worth speaking.
bool IsPlaceholderText(const std::wstring& s) {
    if (s.size() > 5 && s.compare(0, 5, L"TEXT_") == 0) {
        bool key = true;
        for (wchar_t c : s) key &= (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'_';
        if (key) return true;
    }
    if (s == L"current planet name") return true;
    if (s.size() > 5 && s.compare(0, 5, L"Name ") == 0) {
        bool digits = true;
        for (size_t i = 5; i < s.size(); ++i) digits &= s[i] >= L'0' && s[i] <= L'9';
        if (digits) return true;
    }
    return false;
}

std::vector<Item> BuildItems(const DialogInfo& d, std::wstring& title) {
    title.clear();
    std::vector<const GadgetInfo*> vis;
    for (const GadgetInfo& g : d.gadgets)
        if (g.visible) vis.push_back(&g);
    std::vector<bool> used(vis.size(), false);
    for (size_t i = 0; i < vis.size(); ++i)
        if (IsTitle(*vis[i]) && !vis[i]->text.empty() && !IsPlaceholderText(vis[i]->text) && title.empty()) {
            title = vis[i]->text;
            used[i] = true;
        }
    // Labels for gadgets without text: the nearest text on the same row.
    std::vector<std::wstring> labels(vis.size()), ranges(vis.size());
    for (size_t i = 0; i < vis.size(); ++i) {
        const GadgetInfo& g = *vis[i];
        bool edit = g.cls == "GUIGadgetEditboxClass" || g.cls == "GUIGadgetIMEEditboxClass";
        if (!IsInteractive(g) || (!g.text.empty() && g.cls != "GUIGadgetTrackbarSliderClass" &&
                                  g.cls != "GUIGadgetComboboxClass" && !edit))
            continue;
        if (g.cls == "GUIGadgetTrackbarSliderClass") {
            // Layouts seen 2026-11-29: video options "Anti-Aliasing" (far left), "Off" (next to the
            // slider), slider, "Max" (right), all on one row; game options "Land/Space Game Speed"
            // left of the slider, nothing on the right. With a text on the right, the nearest left
            // text and the right one are the scale's ends and the farther left one names it;
            // without, the nearest left text names it; with no text on the row, the one above.
            float cy = g.rect[1] + g.rect[3] / 2;
            std::vector<std::pair<float, int>> lefts, rights;
            int above = -1;
            float bestGap = 0.06f;
            for (size_t j = 0; j < vis.size(); ++j) {
                const GadgetInfo& t = *vis[j];
                if (used[j] || t.cls != "GUIGadgetTextClass" || t.text.empty()) continue;
                float ty = t.rect[1] + t.rect[3] / 2;
                bool sameRow = std::fabs(ty - cy) <= (std::max)(g.rect[3], t.rect[3]) * 0.75f;
                if (sameRow && t.rect[0] + t.rect[2] <= g.rect[0] + 0.01f)
                    lefts.push_back({g.rect[0] - (t.rect[0] + t.rect[2]), (int)j});
                else if (sameRow && t.rect[0] >= g.rect[0] + g.rect[2] - 0.01f)
                    rights.push_back({t.rect[0] - (g.rect[0] + g.rect[2]), (int)j});
                else if (!sameRow) {
                    float gap = g.rect[1] - (t.rect[1] + t.rect[3]);
                    bool overlapX = t.rect[0] < g.rect[0] + g.rect[2] && g.rect[0] < t.rect[0] + t.rect[2];
                    if (gap >= -0.005f && gap < bestGap && overlapX) {
                        bestGap = gap;
                        above = (int)j;
                    }
                }
            }
            std::sort(lefts.begin(), lefts.end());
            std::sort(rights.begin(), rights.end());
            int title = -1;
            // Galactic advanced options: "Starting Credits", slider, "10000": a number on the right is
            // the slider's value, not the end of its scale.
            auto numeric = [](const std::wstring& t) {
                if (t.empty()) return false;
                for (wchar_t c : t)
                    if (!iswdigit(c) && c != L' ' && c != L',' && c != L'.' && c != L'%' && c != 0xA0) return false;
                return true;
            };
            if (!rights.empty() && numeric(vis[rights[0].second]->text)) {
                ranges[i] = T(P::Value) + vis[rights[0].second]->text;
                used[rights[0].second] = true;
                rights.clear();
                if (!lefts.empty()) {
                    labels[i] = vis[lefts[0].second]->text;
                    used[lefts[0].second] = true;
                    continue;
                }
            }
            if (!rights.empty() && !lefts.empty()) {
                ranges[i] = T(P::From) + vis[lefts[0].second]->text + T(P::To) + vis[rights[0].second]->text;
                used[lefts[0].second] = used[rights[0].second] = true;
                title = lefts.size() >= 2 ? lefts[1].second : above;
            } else if (!lefts.empty()) {
                title = lefts[0].second;
            } else {
                title = above;
            }
            if (title >= 0) {
                labels[i] = vis[title]->text;
                used[title] = true;
            }
            continue;
        }
        if (edit) {
            // Keyboard options: the command's name is the text left of its key box on the same row.
            float cy = g.rect[1] + g.rect[3] / 2;
            int best = -1;
            float bestRight = -1;
            for (size_t j = 0; j < vis.size(); ++j) {
                const GadgetInfo& t = *vis[j];
                if (used[j] || t.cls != "GUIGadgetTextClass" || t.text.empty()) continue;
                float ty = t.rect[1] + t.rect[3] / 2;
                if (std::fabs(ty - cy) > (std::max)(g.rect[3], t.rect[3]) * 0.75f) continue;
                float r = t.rect[0] + t.rect[2];
                if (r <= g.rect[0] + 0.01f && r > bestRight) {
                    bestRight = r;
                    best = (int)j;
                }
            }
            if (best >= 0) {
                labels[i] = vis[best]->text;
                used[best] = true;
            }
            continue;
        }
        if (g.cls == "GUIGadgetListboxClass" || g.cls == "GUIGadgetComboboxClass") {
            // Tall gadgets: their label is a text just above them.
            int best = -1;
            float bestGap = 0.05f;
            for (size_t j = 0; j < vis.size(); ++j) {
                const GadgetInfo& t = *vis[j];
                if (used[j] || t.cls != "GUIGadgetTextClass" || t.text.empty()) continue;
                float gap = g.rect[1] - (t.rect[1] + t.rect[3]);
                bool overlapX = t.rect[0] < g.rect[0] + g.rect[2] && g.rect[0] < t.rect[0] + t.rect[2];
                if (gap >= -0.01f && gap < bestGap && overlapX) {
                    bestGap = gap;
                    best = (int)j;
                }
            }
            if (best >= 0) {
                labels[i] = vis[best]->text;
                used[best] = true;
                continue;
            }
            // No text above: a label to its left on the same row (falls through to the row rule).
            if (g.cls == "GUIGadgetListboxClass") continue;
        }
        float cy = g.rect[1] + g.rect[3] / 2;
        int best = -1;
        float bestDx = 1e9f;
        for (size_t j = 0; j < vis.size(); ++j) {
            const GadgetInfo& t = *vis[j];
            if (used[j] || t.cls != "GUIGadgetTextClass" || t.text.empty()) continue;
            float ty = t.rect[1] + t.rect[3] / 2;
            if (std::fabs(ty - cy) > (std::max)(g.rect[3], t.rect[3]) * 0.75f) continue;
            float dx = std::fabs((t.rect[0] + t.rect[2] / 2) - (g.rect[0] + g.rect[2] / 2));
            if (dx < bestDx) {
                bestDx = dx;
                best = (int)j;
            }
        }
        if (best >= 0) {
            labels[i] = vis[best]->text;
            used[best] = true;
        }
    }
    std::vector<std::pair<std::pair<int, float>, Item>> sorted;
    for (size_t i = 0; i < vis.size(); ++i) {
        const GadgetInfo& g = *vis[i];
        if (used[i] || g.idName == "Child Listbox") continue;  // a combobox's own drop-down list
        Item it;
        it.gadget = g.ptr;
        it.dialog = d.ptr;
        it.idName = g.idName;
        it.kind = KindOf(g);
        it.enabled = g.enabled;
        it.label = !labels[i].empty() ? labels[i] : g.text;
        if (it.kind == Kind::Combobox) it.label = labels[i];
        if (it.kind == Kind::Listbox && g.idName == "IDC_STAGING_MAP_LIST")
            it.label = d.idName == "IDD_SELECT_TUTORIAL_DIALOG" ? T(P::Lesson) : T(P::Map);
        if (it.kind == Kind::Listbox && g.idName == "IDC_GOAL_LIST") it.label = T(P::Goals2);
        if (it.kind == Kind::Listbox && g.idName == "IDC_MODS_LIST") it.label = T(P::Mods);
        if (it.kind == Kind::Listbox && g.idName == "IDC_HINT_LIST") {  // the single player menu's tip box
            if (g.entries.empty()) continue;
            it.label = T(P::Hint);
        }
        if (it.kind == Kind::Text && g.text == L"Select Mod") it.label = T(P::ModSelection);
        if (it.kind == Kind::Listbox && it.label.empty()) it.label = HumanId(g.idName);
        if (it.kind == Kind::Slider && !labels[i].empty()) it.label = labels[i];
        if ((it.kind == Kind::Listbox || it.kind == Kind::Combobox) && !it.label.empty() && it.label.back() == L':')
            it.label.pop_back();
        it.range = ranges[i];
        if (it.kind == Kind::Editbox && !labels[i].empty()) it.label = labels[i];
        // Skirmish and multiplayer setup rows (IDC_PLAYER_NAME_0 .. _7, FACTION, COLOR, TEAM): the
        // row's only text is the slot number, so name them from the gadget id.
        if (it.kind == Kind::Combobox && g.idName.rfind("IDC_PLAYER_", 0) == 0) {
            std::string rest = g.idName.substr(11);
            size_t us = rest.rfind('_');
            if (us != std::string::npos && us + 1 < rest.size() && isdigit((unsigned char)rest[us + 1])) {
                std::string field = rest.substr(0, us);
                int slot = atoi(rest.c_str() + us + 1) + 1;
                const wchar_t* f = field == "NAME" ? T(P::Player) : field == "FACTION" ? T(P::Faction)
                                 : field == "COLOR" ? T(P::Colour) : field == "TEAM" ? T(P::Team) : nullptr;
                if (f) {
                    it.label = T(P::Slot) + std::to_wstring(slot) + L", " + f;
                    if (field == "COLOR") it.colorSlot = true;
                    // an open slot: only its player box matters (choose an AI there)
                    if (field != "NAME" && g.text.empty() && (field != "COLOR" || g.selected < 0)) continue;
                }
            }
        }
        if (it.kind == Kind::Text && it.label.empty()) continue;
        if (it.kind == Kind::Text && IsPlaceholderText(it.label)) continue;
        // Labels of radio buttons the game keeps hidden (Game options: the difficulty radios
        // IDC_RADIO_EASY .. HARD are hidden and disabled, their texts IDC_RADIO_BLANK* stay).
        if (it.kind == Kind::Text && g.idName.rfind("IDC_RADIO_BLANK", 0) == 0) continue;
        // Battle end screen: two columns of unit names, own losses left, the enemy's right.
        if (it.kind == Kind::Text && g.idName.rfind("IDC_YOUR_UNIT_NAME", 0) == 0) it.label = T(P::YourLosses) + it.label;
        if (it.kind == Kind::Text && g.idName.rfind("IDC_ENEMY_UNIT_NAME", 0) == 0) it.label = T(P::EnemyLosses) + it.label;
        if (it.kind == Kind::Button && it.label.empty()) {
            if (!g.enabled || g.idName == "IDC_DIALOG_CLOSE_BUTTON" || g.idName.find("LOGO") != std::string::npos ||
                g.idName == "IDC_MENU_CREDITS")
                continue;
            it.label = NameFromId(g.idName);
        }
        if (it.label.empty()) it.label = NameFromId(g.idName);
        if (it.label.rfind(L"TEXT_", 0) == 0) it.label = HumanId(Utf8(it.label));
        int row = (int)std::lround(g.rect[1] * 100);  // rows 1% of the dialog apart
        sorted.push_back({{row, g.rect[0]}, it});
    }
    std::stable_sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<Item> out;
    for (auto& s : sorted) out.push_back(s.second);
    return out;
}

const GadgetInfo* FindGadget(const std::vector<DialogInfo>& ds, uintptr_t gadget) {
    for (const DialogInfo& d : ds)
        for (const GadgetInfo& g : d.gadgets)
            if (g.ptr == gadget) return &g;
    return nullptr;
}

// The game's own tooltip of a menu item: TEXT_GUI_DIALOG_TOOLTIP_<gadget id> (99 of them in the
// text file, 2026-11-29: graphics sliders, skirmish options, difficulty...). Empty when it only
// repeats the item's name.
std::wstring Tooltip(const Item& it) {
    std::wstring t;
    if (it.idName.empty() || !GameText("TEXT_GUI_DIALOG_TOOLTIP_" + it.idName, t)) return L"";
    while (!t.empty() && (t.back() == L' ' || t.back() == L'\n')) t.pop_back();
    if (t.empty() || it.label.find(t) != std::wstring::npos) return L"";
    return t;
}

// A game mode's description (TEXT_GAME_TYPE_X names the mode, TEXT_GAME_DESCRIPTION_X explains
// it): "Наземное управление" = CAPTURE_CONTROL_POINTS, "Командные наземные бои ... контролировать
// стратегические точки".
std::wstring ModeDescription(const std::wstring& entry) {
    static const char* kModes[] = {"TEAM_LAND", "TEAM_SPACE", "CAPTURE_CONTROL_POINTS", "EWOK_HUNTER", "SCENARIO", "CAMPAIGN"};
    for (const char* m : kModes) {
        std::wstring name, desc;
        if (GameText(std::string("TEXT_GAME_TYPE_") + m, name) && name == entry &&
            GameText(std::string("TEXT_GAME_DESCRIPTION_") + m, desc))
            return desc;
    }
    return L"";
}

std::wstring Describe(const Item& it, const GadgetInfo* g) {
    std::wstring s = it.label;
    switch (it.kind) {
    case Kind::Button: s += T(P::Button); break;
    case Kind::Checkbox: s += g && g->checked == 1 ? T(P::CheckBoxChecked) : T(P::CheckBoxNotChecked); break;
    case Kind::Radio: s += g && g->checked == 1 ? T(P::Selected) : T(P::NotSelected); break;
    case Kind::Slider:
        s += T(P::Slider);
        if (g && g->percent >= 0) s += L", " + std::to_wstring((int)std::lround(g->percent * 100)) + T(P::Percent);
        if (!it.range.empty()) s += L", " + it.range;
        break;
    case Kind::Listbox:
        s += T(P::List);
        if (g) {
            size_t n = g->entries.size();
            s += L", " + std::to_wstring(n) +
                 PluralForm((long long)n, P::Row, P::Rows, P::Rows2);
            if (g->selected >= 0 && g->selected < (int)g->entries.size())
                s += T(P::Selected2) + g->entries[g->selected];
            else if (!g->entries.empty())
                s += T(P::First) + g->entries[0];
        }
        break;
    case Kind::Combobox:
        s += T(P::DropDownList);
        if (it.colorSlot && g && g->selected >= 0) s += T(P::ColourNumber) + std::to_wstring(g->selected + 1);
        else if (g && !g->text.empty()) s += L", " + g->text;
        break;
    case Kind::Editbox:
        s += T(P::EditBox);
        if (g && !g->text.empty() && g->text != it.label) s += L", " + g->text;
        break;
    case Kind::Text: break;
    }
    if (!it.enabled && it.kind != Kind::Text) s += T(P::Unavailable2);
    if (it.kind == Kind::Listbox && g && g->selected >= 0 && g->selected < (int)g->entries.size()) {
        std::wstring d = ModeDescription(g->entries[g->selected]);
        if (!d.empty()) s += L". " + d;
    }
    std::wstring tip = it.kind == Kind::Text ? L"" : Tooltip(it);
    if (!tip.empty()) s += (!s.empty() && s.back() == L'.' ? L" " : L". ") + tip;
    return s;
}

// A loading screen's or the story summary's lists and texts, read whole (empty lines skipped).
// recapOnly: just the story summary's recap list (IDC_STORY_RECAP), which the game fills a moment
// after the dialog opens and refills when another goal is picked in the goal list.
std::wstring WholeText(const std::vector<DialogInfo>& ds, const std::vector<Item>& items, bool recapOnly) {
    std::wstring all;
    std::vector<bool> used(items.size(), false);
    for (size_t i = 0; i < items.size(); ++i) {
        const Item& it = items[i];
        if (used[i]) continue;
        const GadgetInfo* g = FindGadget(ds, it.gadget);
        if (recapOnly && (!g || g->idName != "IDC_STORY_RECAP")) continue;
        if (it.kind == Kind::Listbox && g) {
            all += it.label + L". ";
            for (const std::wstring& e : g->entries)
                if (!e.empty()) all += e + L" ";
        } else if (it.kind == Kind::Text) {
            // "Weather:" with its value on the same row to the right (loading screens)
            std::wstring value;
            if (g && !it.label.empty() && it.label.back() == L':') {
                float y = g->rect[1] + g->rect[3] / 2, best = 1;
                size_t bj = 0;
                for (size_t j = 0; j < items.size(); ++j) {
                    if (j == i || used[j] || items[j].kind != Kind::Text || items[j].label.empty() ||
                        items[j].label.back() == L':')
                        continue;
                    const GadgetInfo* v = FindGadget(ds, items[j].gadget);
                    if (!v || v->rect[0] <= g->rect[0]) continue;
                    float d = fabsf(v->rect[1] + v->rect[3] / 2 - y);
                    if (d < 0.015f && d < best) { best = d; bj = j; }
                }
                if (best < 1) {
                    used[bj] = true;
                    value = items[bj].label;
                }
            }
            all += it.label + (value.empty() ? L"" : L" " + value) + L". ";
        }
    }
    return all;
}

// True when the story summary shows the active goals (IDC_RADIO_ACTIVE), not the completed ones.
bool SummaryActive(const DialogInfo& d) {
    for (const GadgetInfo& g : d.gadgets)
        if (g.idName == "IDC_RADIO_ACTIVE") return g.checked != 0;
    return true;
}

std::wstring g_recapSpoken;  // the story summary's recap as last spoken

// Rebuilds the item list; on a new dialog speaks its title and first item. Game thread.
std::vector<uintptr_t> g_sentLists;  // lists whose selection the mod has sent (see CommitListSelections)

void Refresh(bool speakNew) {
    std::vector<DialogInfo> ds = ReadActiveDialogs();
    const DialogInfo* top = TopDialog(ds);
    if (!top) {
        if (g_dialog) LogLine(L"menu: no dialog on top");
        g_dialog = 0;
        g_dialogName.clear();
        g_items.clear();
        return;
    }
    std::wstring title;
    std::vector<Item> items = BuildItems(*top, title);
    bool changed = top->ptr != g_dialog || top->idName != g_dialogName;
    g_items = items;
    if (changed) {
        g_dialog = top->ptr;
        g_dialogName = top->idName;
        g_index = 0;
        for (size_t i = 0; i < g_items.size(); ++i)
            if (g_items[i].kind != Kind::Text && g_items[i].enabled) {
                g_index = (int)i;
                break;
            }
        LogLine(L"menu: dialog " + Widen(top->idName.c_str()) + L", " + std::to_wstring(g_items.size()) + L" items");
        g_sentLists.clear();
        if (speakNew && !g_items.empty()) {
            std::wstring s = title.empty() ? L"" : title + L". ";
            // Loading screens (IDD_LAND_MISSION_LOAD_DIALOG, IDD_SPACE_BATTLE_LOAD_DIALOG ...): their
            // briefing or planet history is a list of wrapped lines; read it whole, with the texts.
            // The galactic story summary (IDD_STORY_SUMMARY_DIALOG): goals and the story recap, the
            // victory conditions and the time limit included, also read whole.
            if ((top->idName.find("LOAD_DIALOG") != std::string::npos && top->idName != "IDD_LOAD_GAME_DIALOG") ||
                top->idName == "IDD_STORY_SUMMARY_DIALOG") {
                std::wstring all = WholeText(ds, g_items, false);
                Say(s + all);
                g_recapSpoken = WholeText(ds, g_items, true);
                if (top->idName == "IDD_STORY_SUMMARY_DIALOG" && SummaryActive(*top)) SetStoryRecap(all);
            } else {
                Say(s + Describe(g_items[g_index], FindGadget(ds, g_items[g_index].gadget)));
            }
        }
    } else {
        g_index = 0;
        for (size_t i = 0; i < g_items.size(); ++i)
            if (g_items[i].idName == g_currentName) g_index = (int)i;
        if (top->idName == "IDD_STORY_SUMMARY_DIALOG") {
            std::wstring recap = WholeText(ds, g_items, true);
            if (speakNew && recap != g_recapSpoken) {  // the poll speaks it; key refreshes leave it
                // the game appends lines to what was already read: say only the new part
                std::wstring add = recap;
                if (!g_recapSpoken.empty() && recap.compare(0, g_recapSpoken.size(), g_recapSpoken) == 0)
                    add = recap.substr(g_recapSpoken.size());
                g_recapSpoken = recap;
                if (!add.empty()) Say(add);
                if (SummaryActive(*top)) SetStoryRecap(WholeText(ds, g_items, false));
            }
        }
        // A loading screen's Begin button shows up when loading ends: say so and stand on it.
        static uintptr_t s_beganFor = 0;
        for (size_t i = 0; i < g_items.size(); ++i)
            if (g_items[i].idName == "IDC_BEGIN_BUTTON" && g_items[i].enabled && s_beganFor != g_dialog) {
                s_beganFor = g_dialog;
                g_index = (int)i;
                g_currentName = g_items[i].idName;
                if (speakNew) Say(T(P::LoadingFinished) + g_items[i].label + L", Enter");
            }
    }
    if (!g_items.empty()) g_currentName = g_items[g_index].idName;
}

void SpeakCurrent() {
    if (g_items.empty()) return;
    std::vector<DialogInfo> ds = ReadActiveDialogs();
    Say(Describe(g_items[g_index], FindGadget(ds, g_items[g_index].gadget)));
}

// ---- the gadgets' own event handlers (as the mouse drives them) ----
// GUIGadgetClass::Handle_Event is virtual slot 14 (+0x70) of every gadget class (debug vtables
// mapped to release by RTTI, 2026-11-29: pushbutton +1EF5D0, checkbox +1F0C40, radio +1F19E0,
// combobox +1E8970, listbox +1CECA0). Event (PDB GUIGadgetClass::GadgetEvent, 0x40 bytes):
// +0 EventKind, +4 mouse position (Vector2), +0xC BoolParam, +0x10 IntParam, +0x14 IntParam2,
// +0x18 FloatParam, +0x20 StringParam (std::wstring). Kinds (enum GUIEventType): 0 left button
// down, 1 left button up, 19 cursor over, 20 cursor not over. What the handlers do (Ghidra):
//   pushbutton: down plays GUI_Common_Dialog_Button_Press and shows the pressed look; up, when
//     FlagMouseButtonDownFocus (+0x90) is set, sends message 1 to the dialog; over plays
//     GUI_Common_Dialog_Button_Hilight and sends message 13 (hover) to the dialog;
//   checkbox: up with +0x90 toggles State (+0x98), redraws the mark, plays the press sound and
//     sends message 3; over plays the highlight sound;
//   radio: up with +0x90 sets itself, redraws, sends message 2 and clears the other radios of its
//     group (event 21 to each); down plays the press sound, over the highlight sound.
// The dialog sets +0x90 itself when the button goes down on a gadget (FlagMouseButtonDownFocus).
struct GadgetEventRaw {
    int kind;
    float x, y;
    uint8_t boolParam, pad[3];
    int intParam, intParam2;
    float floatParam;
    int pad2;
    uint8_t text[0x10];      // std::wstring: buffer
    uint64_t size, capacity;  // empty: 0, 7
};
static_assert(sizeof(GadgetEventRaw) == 0x40, "GadgetEvent layout");

typedef void (*HandleEventFn)(uintptr_t gadget, GadgetEventRaw* ev);

bool CallHandleEvent(uintptr_t gadget, int kind) {
    uintptr_t vt = 0, fn = 0;
    if (!ReadPtr(gadget, vt) || !ReadPtr(vt + 14 * 8, fn)) return false;
    if (fn < g_api->gameBase || fn >= g_api->gameBase + 0xCC0000) return false;  // not the game's code
    GadgetEventRaw ev{};
    ev.kind = kind;
    ev.capacity = 7;
    __try {
        ((HandleEventFn)fn)(gadget, &ev);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool GadgetAlive(uintptr_t dialog, uintptr_t gadget) {
    for (const DialogInfo& d : ReadActiveDialogs())
        if (d.ptr == dialog)
            for (const GadgetInfo& g : d.gadgets)
                if (g.ptr == gadget) return true;
    return false;
}

// A left click as the dialog delivers it: down, then up with the button-down focus set. The
// handler of the up may close the dialog (Back, Start), so the flag is cleared only when the
// gadget still exists.
bool Click(const Item& it) {
    SafeWriteU8(it.gadget + 0x90, 1);
    if (!CallHandleEvent(it.gadget, 0)) {
        SafeWriteU8(it.gadget + 0x90, 0);
        return false;
    }
    bool ok = CallHandleEvent(it.gadget, 1);
    if (GadgetAlive(it.dialog, it.gadget)) SafeWriteU8(it.gadget + 0x90, 0);
    return ok;
}

// The cursor "moves" with the mod's current item: not-over for the last one, over for the new one
// (the game's highlight sound and the dialog's hover message).
uintptr_t g_hoverGadget = 0, g_hoverDialog = 0;

void HoverCurrent() {
    if (g_items.empty()) return;
    const Item& it = g_items[g_index];
    if (it.gadget == g_hoverGadget) return;
    if (g_hoverGadget && g_hoverDialog == g_dialog && GadgetAlive(g_hoverDialog, g_hoverGadget))
        CallHandleEvent(g_hoverGadget, 20);
    g_hoverGadget = 0;
    if (!it.enabled || (it.kind != Kind::Button && it.kind != Kind::Checkbox && it.kind != Kind::Radio)) return;
    if (CallHandleEvent(it.gadget, 19)) {
        g_hoverGadget = it.gadget;
        g_hoverDialog = it.dialog;
    }
}

void Move(int delta) {
    if (g_items.empty()) return;
    int n = (int)g_items.size();
    g_index = ((g_index + delta) % n + n) % n;
    g_currentName = g_items[g_index].idName;
    SpeakCurrent();
    HoverCurrent();
}

void CommitListSelections(const std::vector<DialogInfo>& ds, uintptr_t dialog);  // below
void OpenPick(const Item& it, const std::vector<DialogInfo>& ds, const GadgetInfo* g);  // below

void Activate() {
    if (g_items.empty()) return;
    const Item it = g_items[g_index];
    std::vector<DialogInfo> ds = ReadActiveDialogs();
    const GadgetInfo* g = FindGadget(ds, it.gadget);
    if (!g) return;
    if (!it.enabled) {
        Say(it.label + T(P::Unavailable2));
        return;
    }
    switch (it.kind) {
    case Kind::Button:
        Say(T(P::Pressed));
        CommitListSelections(ds, it.dialog);
        g_hoverGadget = 0;  // the press may close the dialog
        if (!Click(it)) GuiSend(it.dialog, kMsgPushbutton, it.idName);
        break;
    case Kind::Checkbox: {
        if (Click(it)) {
            uint8_t st = 0;
            SafeRead(it.gadget + 0x98, &st, 1);
            Say(st ? T(P::Checked) : T(P::NotChecked));
            break;
        }
        bool st = g->checked != 1;
        SafeWriteU8(it.gadget + 0x98, st ? 1 : 0);
        GuiSend(it.dialog, kMsgCheckbox, it.idName, 0, st);
        Say(st ? T(P::Checked) : T(P::NotChecked));
        break;
    }
    case Kind::Radio: {
        if (Click(it)) {
            Say(T(P::Selected3));
            break;
        }
        // One choice per group: clear the other radio buttons of the same GroupID (+0x9C) first,
        // as the gadget itself does when clicked (2026-11-28: Easy and Medium both stayed on).
        int group = 0;
        SafeRead(it.gadget + 0x9C, &group, 4);
        for (const DialogInfo& d : ds)
            if (d.ptr == it.dialog)
                for (const GadgetInfo& o : d.gadgets) {
                    if (o.ptr == it.gadget || o.cls != "GUIGadgetRadiobuttonClass") continue;
                    int og = 0;
                    SafeRead(o.ptr + 0x9C, &og, 4);
                    if (og == group) SafeWriteU8(o.ptr + 0x98, 0);
                }
        SafeWriteU8(it.gadget + 0x98, 1);
        GuiSend(it.dialog, kMsgRadio, it.idName, 0, true);
        Say(T(P::Selected3));
        break;
    }
    case Kind::Listbox:
    case Kind::Combobox:
        OpenPick(it, ds, g);
        break;
    default:
        SpeakCurrent();
        break;
    }
}

// A list shows a selection the dialog itself never heard of until a selection message comes: the
// load dialog's Load button did nothing with its only save shown as selected (2026-11-29) and
// worked after one. Before a button press, every list of that dialog whose selection the mod
// has not sent yet gets one message for its current entry.

void CommitListSelections(const std::vector<DialogInfo>& ds, uintptr_t dialog) {
    for (const DialogInfo& d : ds) {
        if (d.ptr != dialog) continue;
        for (const GadgetInfo& g : d.gadgets) {
            if (g.cls != "GUIGadgetListboxClass" || !g.visible || g.selected < 0 || g.idName == "Child Listbox") continue;
            if (std::find(g_sentLists.begin(), g_sentLists.end(), g.ptr) != g_sentLists.end()) continue;
            int entryId = g.selected;
            uintptr_t vb = 0, entry = 0;
            if (ReadPtr(g.ptr + 0xA8, vb) && ReadPtr(vb + (uintptr_t)g.selected * 8, entry)) SafeRead(entry, &entryId, 4);
            GuiSend(dialog, kMsgListboxSelect, g.idName, g.selected, false, 0, entryId);
            g_sentLists.push_back(g.ptr);
        }
    }
}

// A combobox's own drop-down list: the combobox keeps a pointer to it at +0xE0 (release; read
// live 2026-11-29 on the skirmish setup: IDC_PLAYER_FACTION_0 +0xE0 = its own Child Listbox).
// The old lookup by position took the player-name list of the same row for the faction box.
const GadgetInfo* ComboList(const std::vector<DialogInfo>& ds, const Item& it, const GadgetInfo* g) {
    uintptr_t child = 0;
    if (ReadPtr(it.gadget + 0xE0, child) && child) {
        const GadgetInfo* c = FindGadget(ds, child);
        if (c && c->cls == "GUIGadgetListboxClass") return c;
    }
    const GadgetInfo* list = nullptr;  // fallback: the child list right below it, overlapping in x
    for (const DialogInfo& d : ds)
        if (d.ptr == it.dialog)
            for (const GadgetInfo& c : d.gadgets) {
                bool overlapX = c.rect[0] < g->rect[0] + g->rect[2] - 0.005f && g->rect[0] < c.rect[0] + c.rect[2] - 0.005f;
                if (c.idName == "Child Listbox" && overlapX && c.rect[1] >= g->rect[1] - 0.01f &&
                    c.rect[1] <= g->rect[1] + g->rect[3] + 0.02f && (!list || c.rect[1] < list->rect[1]))
                    list = &c;
            }
    return list;
}

int EntryId(uintptr_t list, int sel);  // below

// The choices of a list or combobox and the current one (-1: none).
std::vector<std::wstring> Choices(const std::vector<DialogInfo>& ds, const Item& it, const GadgetInfo* g, int& cur) {
    cur = -1;
    if (!g) return {};
    if (it.kind == Kind::Listbox) {
        cur = g->selected;
        return g->entries;
    }
    const GadgetInfo* list = ComboList(ds, it, g);
    if (!list) return {};
    // The combobox's own choice: its text, or (color boxes: entries without text) its
    // SelectedEntryID; the child list's selection is only where its highlight was last.
    cur = -1;
    int n = (int)list->entries.size();
    for (int k = 0; k < n && cur < 0; ++k)
        if (!g->text.empty() && list->entries[k] == g->text) cur = k;
    for (int k = 0; k < n && cur < 0; ++k)
        if (g->text.empty() && g->selected >= 0 && EntryId(list->ptr, k) == g->selected) cur = k;
    if (cur < 0) cur = list->selected;
    return list->entries;
}

int EntryId(uintptr_t list, int sel) {
    int entryId = sel;  // the messages carry the entry's EntryID (+0x00), not its index
    uintptr_t vb = 0, entry = 0;
    if (ReadPtr(list + 0xA8, vb) && ReadPtr(vb + (uintptr_t)sel * 8, entry)) SafeRead(entry, &entryId, 4);
    return entryId;
}

// The game's own list calls (release, Ghidra 2026-11-29, from GUIGadgetListboxClass::Handle_Event
// +1CECA0, what a click on an entry runs):
//   listbox: SelectionBar +0xC4 = index, +0xC1 = 1, message 11 to the dialog (IntParam = index,
//     IntParam2 = the entry's EntryID), then +1D02A0 (redraw the entries) and +1D01E0 (scrollbar);
//   a combobox's child list: the same, then the linked combobox (+0xD0 of the list) gets
//     +1E9150 (combobox, EntryID, &text, &color1, &color2) with the entry's first text field
//     (entry +0x98: vector of 0x50-byte fields: wstring +0, colors +0x20 / +0x30). That call hides
//     the list, copies the text (a real string assign), stores the EntryID (+0xD8) and the colors,
//     rebuilds the shown text (+1E8520) and sends message 7 with IntParam = new EntryID,
//     IntParam2 = the previous one.
// Before 2026-11-29 the mod wrote the text in place and sent message 7 with (index, EntryID); the
// player-name boxes list their entries in another order than their IDs, so the setup dialog got
// a wrong slot state, and the game crashed in its draw list (+26F161) minutes later.
typedef void (*ComboSelectFn)(uintptr_t combo, int entryId, uintptr_t text, uintptr_t color1, uintptr_t color2);
typedef void (*ListboxFn)(uintptr_t listbox);

bool CallComboSelect(uintptr_t combo, int entryId, uintptr_t field) {
    __try {
        ((ComboSelectFn)(g_api->gameBase + G->comboSelectEntry))(combo, entryId, field, field + 0x20, field + 0x30);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void CallListboxRedraw(uintptr_t listbox) {
    __try {
        if (G->listboxRefresh) ((ListboxFn)(g_api->gameBase + G->listboxRefresh))(listbox);
        if (G->listboxScrollbar) ((ListboxFn)(g_api->gameBase + G->listboxScrollbar))(listbox);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// The entry's first text field (see above), 0 when the entry has none.
uintptr_t EntryField(uintptr_t list, int sel) {
    uintptr_t vb = 0, entry = 0, fb = 0, fe = 0;
    if (!ReadPtr(list + 0xA8, vb) || !ReadPtr(vb + (uintptr_t)sel * 8, entry) || !entry) return 0;
    if (!ReadPtr(entry + 0x98, fb) || !ReadPtr(entry + 0xA0, fe) || fe <= fb) return 0;
    return fb;
}

// Makes entry sel the choice, as a click on it does.
bool Choose(const std::vector<DialogInfo>& ds, const Item& it, const GadgetInfo* g, int sel) {
    if (it.kind == Kind::Listbox) {
        if (sel < 0 || sel >= (int)g->entries.size()) return false;
        SafeWriteI32(it.gadget + 0xC4, sel);
        SafeWriteU8(it.gadget + 0xC1, 1);
        GuiSend(it.dialog, kMsgListboxSelect, it.idName, sel, false, 0, EntryId(it.gadget, sel));
        CallListboxRedraw(it.gadget);
        if (std::find(g_sentLists.begin(), g_sentLists.end(), it.gadget) == g_sentLists.end()) g_sentLists.push_back(it.gadget);
        return true;
    }
    const GadgetInfo* list = ComboList(ds, it, g);
    if (!list || sel < 0 || sel >= (int)list->entries.size() || !G->comboSelectEntry) return false;
    uintptr_t field = EntryField(list->ptr, sel);
    if (!field) return false;
    SafeWriteI32(list->ptr + 0xC4, sel);
    SafeWriteU8(list->ptr + 0xC1, 1);
    CallListboxRedraw(list->ptr);
    int entryId = EntryId(list->ptr, sel);
    bool ok = CallComboSelect(it.gadget, entryId, field);
    LogLine(L"menu: combobox " + Widen(it.idName.c_str()) + L" entry " + std::to_wstring(sel) + L" id " +
            std::to_wstring(entryId) + (ok ? L" chosen by the game's own call" : L" FAILED"));
    return ok;
}

std::wstring Choice(const Item& it, const std::vector<std::wstring>& e, int k, bool chosen = false, int pos = -1,
                    int total = -1) {
    std::wstring t = it.colorSlot ? T(P::ColourNumber2) + std::to_wstring(k + 1) : e[k];
    if (t.empty()) t = T(P::Empty);
    std::wstring d = ModeDescription(e[k]);
    if (pos < 0) pos = k;
    if (total < 0) total = (int)e.size();
    return t + L", " + std::to_wstring(pos + 1) + T(P::Of) + std::to_wstring(total) + (chosen ? T(P::Selected4) : L"") +
           (d.empty() ? L"" : L". " + d);
}

// Maps a mod cannot play. Remake 5.0 lists every map but says (TEXT_SKIRMISH_HINT, its text file,
// 2026-11-30): "Any ground or space map WITHOUT the [Re]-tag is NOT PLAYABLE". When the loaded
// text has such a hint, the map list skips the maps without the tag.
std::wstring RequiredMapTag() {
    std::wstring hint;
    if (!GameText("TEXT_SKIRMISH_HINT", hint)) return L"";
    return hint.find(L"[Re]") != std::wstring::npos ? L"[Re]" : L"";
}

// Indexes of the choices the player can move through.
std::vector<int> VisibleChoices(const Item& it, const std::vector<std::wstring>& e, int& hidden) {
    std::vector<int> v;
    hidden = 0;
    std::wstring tag = it.idName == "IDC_STAGING_MAP_LIST" ? RequiredMapTag() : L"";
    for (int k = 0; k < (int)e.size(); ++k) {
        if (!tag.empty() && e[k].find(tag) == std::wstring::npos) { ++hidden; continue; }
        v.push_back(k);
    }
    if (v.empty()) {  // nothing tagged: show all
        hidden = 0;
        for (int k = 0; k < (int)e.size(); ++k) v.push_back(k);
    }
    return v;
}

int PosOf(const std::vector<int>& v, int k) {
    for (int p = 0; p < (int)v.size(); ++p)
        if (v[p] == k) return p;
    return -1;
}

// ---- the open list (Enter on a list or a drop-down list) ----
// Up/Down (PageUp/PageDown by 10, Home/End first/last, a letter: the next choice starting with it)
// move a mod-side cursor and speak each choice without changing anything; Enter makes it the
// choice, Escape leaves the list unchanged. All other keys are held while it is open.
struct Pick {
    bool open = false;
    uintptr_t gadget = 0, dialog = 0;
    int index = 0;
} g_pick;

const Item* PickItem() {
    for (const Item& it : g_items)
        if (it.gadget == g_pick.gadget) return &it;
    return nullptr;
}

void OpenPick(const Item& it, const std::vector<DialogInfo>& ds, const GadgetInfo* g) {
    int cur;
    std::vector<std::wstring> e = Choices(ds, it, g, cur);
    if (e.empty()) {
        if (it.idName == "IDC_MODS_LIST") {
            Say(T(P::ModsTheListIsEmptySubscribe));
            return;
        }
        Say(it.label + T(P::NoChoices));
        return;
    }
    int hidden = 0;
    std::vector<int> vis = VisibleChoices(it, e, hidden);
    g_pick.open = true;
    g_pick.gadget = it.gadget;
    g_pick.dialog = it.dialog;
    g_pick.index = cur >= 0 && PosOf(vis, cur) >= 0 ? cur : vis[0];
    size_t n = vis.size();
    const wchar_t* word = PluralForm((long long)n, P::Choice, P::Choices, P::Choices2);
    std::wstring skip = hidden > 0 ? T(P::MapsWithoutTheReTagHidden) + std::to_wstring(hidden) + T(P::TheyDoNotWorkInThis) : L"";
    Say(it.label + T(P::Open) + std::to_wstring(n) + word + skip +
        Choice(it, e, g_pick.index, cur == g_pick.index, PosOf(vis, g_pick.index), (int)n));
}

// Game thread. vk for WM_KEYDOWN, ch for WM_CHAR (0 otherwise).
void PickKey(unsigned vk, wchar_t ch, bool repeat = false) {
    std::vector<DialogInfo> ds = ReadActiveDialogs();
    const Item* it = PickItem();
    const GadgetInfo* g = it ? FindGadget(ds, it->gadget) : nullptr;
    int cur = -1;
    std::vector<std::wstring> e;
    if (it && g) e = Choices(ds, *it, g, cur);
    if (!it || !g || e.empty()) {
        g_pick.open = false;
        Say(T(P::ListClosed));
        return;
    }
    int hidden = 0;
    std::vector<int> vis = VisibleChoices(*it, e, hidden);
    int n = (int)vis.size();
    int p = PosOf(vis, g_pick.index);
    if (p < 0) p = 0;
    int k = vis[p];
    auto say = [&](int pos) { Say(Choice(*it, e, vis[pos], vis[pos] == cur, pos, n)); };
    if (ch) {
        wchar_t up[2] = {ch, 0};
        CharUpperW(up);
        for (int s = 1; s <= n; ++s) {
            int jp = (p + s) % n;
            int j = vis[jp];
            const std::wstring& t = e[j];
            // map names start with "(6) ": a letter skips that, a digit finds "1280 x 1024"
            bool digit = up[0] >= L'0' && up[0] <= L'9';
            size_t b = t.find_first_not_of(digit ? L" (" : L" (0123456789)");
            if (b == std::wstring::npos) continue;
            wchar_t c[2] = {t[b], 0};
            CharUpperW(c);
            if (c[0] == up[0]) {
                g_pick.index = j;
                say(jp);
                return;
            }
        }
        Say(T(P::NothingWithThisLetter));
        return;
    }
    switch (vk) {
    case VK_UP: p = (std::max)(0, p - 1); k = vis[p]; break;
    case VK_DOWN: p = (std::min)(n - 1, p + 1); k = vis[p]; break;
    case VK_PRIOR: p = (std::max)(0, p - 10); k = vis[p]; break;
    case VK_NEXT: p = (std::min)(n - 1, p + 10); k = vis[p]; break;
    case VK_HOME: p = 0; k = vis[p]; break;
    case VK_END: p = n - 1; k = vis[p]; break;
    case VK_RETURN:
    case VK_SPACE:
        g_pick.open = false;
        if (Choose(ds, *it, g, k)) {
            // A list's Enter also sends its activate message, as Enter on a list did before.
            if (it->kind == Kind::Listbox)
                GuiSend(it->dialog, kMsgListbox, it->idName, EntryId(it->gadget, k), false, 0, EntryId(it->gadget, k));
            Say((it->colorSlot ? T(P::ColourNumber2) + std::to_wstring(k + 1) : e[k]) + T(P::SelectedListClosed));
        } else {
            Say(T(P::CouldNotChoose));
        }
        return;
    case VK_ESCAPE:
        g_pick.open = false;
        Say(T(P::ListClosedTheChoiceIsUnchanged) +
            (cur >= 0 ? L": " + (it->colorSlot ? T(P::ColourNumber2) + std::to_wstring(cur + 1) : e[cur]) : std::wstring()));
        return;
    default: return;
    }
    if (k == g_pick.index && (vk == VK_UP || vk == VK_DOWN)) {
        if (repeat) return;  // a held arrow at the end: said once is enough
        Say((vk == VK_UP ? T(P::Start) : T(P::End)) + Choice(*it, e, k, k == cur, p, n));
        return;
    }
    g_pick.index = k;
    say(p);
}

void Adjust(int dir) {
    if (g_items.empty()) return;
    const Item it = g_items[g_index];
    std::vector<DialogInfo> ds = ReadActiveDialogs();
    const GadgetInfo* g = FindGadget(ds, it.gadget);
    if (!g || !it.enabled) return;
    if (it.kind == Kind::Slider) {
        float steps = 10;
        SafeRead(it.gadget + 0xA0, &steps, 4);
        if (steps < 1 || steps > 1000) steps = 10;
        float p = g->percent + dir / steps;
        p = (std::min)(1.0f, (std::max)(0.0f, p));
        SafeWriteF32(it.gadget + 0x9C, p);
        GuiSend(it.dialog, kMsgSlider, it.idName, 0, false, p);
        GuiSend(it.dialog, kMsgSliderReleased, it.idName, 0, false, p);
        Say(std::to_wstring((int)std::lround(p * 100)) + T(P::Percent));
    } else if (it.kind == Kind::Listbox || it.kind == Kind::Combobox) {
        // Left/Right change nothing on a list (the player, 2026-11-29): Enter opens it.
        Say(T(P::EnterOpensTheList));
    } else {
        SpeakCurrent();
    }
}

bool g_devKey = false;  // MenuKey: a dev-server key, whatever modifiers the game thread thinks are down
bool g_devShift = false;  // MenuKey: Shift held for that key

// Tab stops: settings (lists, drop-down lists, checkboxes, sliders, radio buttons, edit boxes), a
// skirmish or multiplayer player row (IDC_PLAYER_*_<n>) counting as one stop, its first item.
std::string Block(const Item& it) {
    if (it.idName.rfind("IDC_PLAYER_", 0) == 0) {
        size_t us = it.idName.rfind('_');
        if (us != std::string::npos) return "row" + it.idName.substr(us + 1);
    }
    return it.idName + "#" + std::to_string((unsigned long long)it.gadget);
}

bool IsSetting(const Item& it) { return it.kind != Kind::Button && it.kind != Kind::Text; }

// Next (dir 1) or previous (-1) Tab stop or button, round the list. Says why when there is none.
void Jump(int dir, bool buttons) {
    int n = (int)g_items.size();
    if (!n) return;
    std::string here = Block(g_items[g_index]);
    for (int s = 1; s <= n; ++s) {
        int i = ((g_index + dir * s) % n + n) % n;
        const Item& it = g_items[i];
        if (!it.enabled) continue;
        if (buttons ? it.kind != Kind::Button : !IsSetting(it)) continue;
        if (!buttons) {
            std::string b = Block(it);
            if (b == here) continue;
            // the first item of its block (a player row starts at its player box)
            int first = i;
            while (first > 0 && Block(g_items[first - 1]) == b) --first;
            i = first;
            while (i < n && !g_items[i].enabled) ++i;
            if (i >= n || Block(g_items[i]) != b) continue;
        }
        g_index = i;
        g_currentName = g_items[i].idName;
        SpeakCurrent();
        HoverCurrent();
        return;
    }
    Say(buttons ? T(P::NoOtherButtons) : T(P::NoOtherSettings));
}

void LastButton() {
    for (int i = (int)g_items.size() - 1; i >= 0; --i)
        if (g_items[i].kind == Kind::Button && g_items[i].enabled) {
            g_index = i;
            g_currentName = g_items[i].idName;
            SpeakCurrent();
            HoverCurrent();
            return;
        }
    Say(T(P::NoButtons));
}

bool __cdecl OnKey(UINT msg, WPARAM vk, LPARAM lp) {
    if (g_pick.open) {
        if (!g_devKey && GetKeyState(VK_MENU) < 0) return false;  // Alt+Tab and the like stay Windows'
        if (vk == VK_F1 && msg != WM_CHAR) return false;
        Refresh(false);
        if (g_dialog != g_pick.dialog || !PickItem()) {
            g_pick.open = false;  // its dialog went away: the keys are the menu's again
        } else {
            if (msg == WM_CHAR) {
                auto sw = std::find(g_swallowChars.begin(), g_swallowChars.end(), vk);
                if (sw != g_swallowChars.end()) g_swallowChars.erase(sw);
                else if (vk > L' ') PickKey(0, (wchar_t)vk);
                return true;
            }
            bool repeat = (lp & (1 << 30)) != 0;
            if (msg == WM_KEYDOWN && !(repeat && (vk == VK_RETURN || vk == VK_SPACE || vk == VK_ESCAPE))) {
                if (vk == VK_RETURN) g_swallowChars.push_back(L'\r');
                if (vk == VK_SPACE) g_swallowChars.push_back(L' ');
                if (vk == VK_ESCAPE) g_swallowChars.push_back(27);
                PickKey((unsigned)vk, 0, repeat);
            }
            return true;  // every other key is held while the list is open
        }
    }
    if (msg == WM_CHAR) {
        auto it = std::find(g_swallowChars.begin(), g_swallowChars.end(), vk);
        if (it != g_swallowChars.end()) {
            g_swallowChars.erase(it);
            return true;
        }
        return false;
    }
    bool down = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
    bool ctrl = !g_devKey && GetKeyState(VK_CONTROL) < 0, alt = !g_devKey && GetKeyState(VK_MENU) < 0;
    if (ctrl || alt) return false;
    if (vk != VK_UP && vk != VK_DOWN && vk != VK_LEFT && vk != VK_RIGHT && vk != VK_RETURN && vk != VK_SPACE &&
        vk != VK_HOME && vk != VK_TAB && vk != VK_PRIOR && vk != VK_NEXT && vk != VK_END)
        return false;
    if (!g_dialog) Refresh(false);
    if (!g_dialog || g_items.empty()) return false;
    // The mission holocron (story summary) keeps the game's own Tab, which closes it.
    if (vk == VK_TAB && g_dialogName == "IDD_STORY_SUMMARY_DIALOG") return false;
    if (!down) return true;  // the key-up of a key we handle
    Refresh(false);
    if (!g_dialog || g_items.empty()) return false;
    switch (vk) {
    case VK_UP: Move(-1); break;
    case VK_DOWN: Move(1); break;
    case VK_LEFT: Adjust(-1); break;
    case VK_RIGHT: Adjust(1); break;
    case VK_HOME: SpeakCurrent(); break;
    case VK_TAB:
        g_swallowChars.push_back(L'\t');
        Jump((g_devKey ? g_devShift : GetKeyState(VK_SHIFT) < 0) ? -1 : 1, false);
        break;
    case VK_NEXT: Jump(1, true); break;
    case VK_PRIOR: Jump(-1, true); break;
    case VK_END: LastButton(); break;
    case VK_RETURN:
    case VK_SPACE:
        if (lp & (1 << 30)) break;  // auto-repeat
        g_swallowChars.push_back(vk == VK_RETURN ? L'\r' : L' ');
        Activate();
        break;
    }
    return true;
}

DWORD WINAPI PollThread(LPVOID) {
    while (!g_stop) {
        Sleep(200);
        if (g_stop) break;
        RunOnGameThread([] { Refresh(true); }, 2000);
    }
    return 0;
}

}  // namespace

void MenuStart() {
    InterlockedExchange(&g_stop, 0);
    g_thread = CreateThread(nullptr, 0, PollThread, nullptr, 0, nullptr);
}

void MenuStop() {
    InterlockedExchange(&g_stop, 1);
    if (g_thread) {
        WaitForSingleObject(g_thread, 5000);
        CloseHandle(g_thread);
        g_thread = nullptr;
    }
}

std::wstring MenuText() {
    std::wstring out;
    RunOnGameThread([&] {
        Refresh(false);
        out = L"dialog " + Widen(g_dialogName.c_str()) + L", item " + std::to_wstring(g_index) + L"\n";
        std::vector<DialogInfo> ds = ReadActiveDialogs();
        for (size_t i = 0; i < g_items.size(); ++i)
            out += (i == (size_t)g_index ? L"> " : L"  ") + Describe(g_items[i], FindGadget(ds, g_items[i].gadget)) +
                   L"\n";
    });
    return out;
}

bool MenuKey(unsigned vk) {
    bool took = false;
    RunOnGameThread([&] {
        g_devKey = true;
        g_devShift = (vk & 0x10000) != 0;  // dev "shift+tab"
        vk &= 0xFFFF;
        took = OnKey(WM_KEYDOWN, vk, 1);
        OnKey(WM_KEYUP, vk, 1 | (1u << 30) | (1u << 31));
        g_devKey = false;
        g_swallowChars.clear();
    }, 15000);  // a game in the background pumps its messages rarely: 5 s dropped some dev keys
    return took;
}

bool MenuHandleKey(UINT msg, WPARAM vk, LPARAM lp) { return OnKey(msg, vk, lp); }

bool MenuIsOpen() {
    Refresh(false);
    return g_dialog != 0 && !g_items.empty();
}

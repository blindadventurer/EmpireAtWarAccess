#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct GadgetInfo {
    uintptr_t ptr = 0;
    std::string cls, idName;
    int id = 0, kind = 0;
    float rect[4] = {};  // position and size relative to the dialog (fractions of the screen?)
    bool enabled = false, visible = false, focus = false;
    std::wstring text;
    int checked = -1;   // checkbox state, -1 for other gadgets
    int selected = -1;  // listbox selection index
    float percent = -1; // slider
    bool noCaption = false;  // its text was a template default: do not fall back to CaptionTemp
    std::vector<std::wstring> entries;  // listbox lines
};

struct DialogInfo {
    uintptr_t ptr = 0;
    std::string idName;
    int id = 0, state = 0;
    float rect[4] = {};
    std::vector<GadgetInfo> gadgets;
};

// The dialog manager (TheGUIDialogManager) in StarWarsG, 0 if not found.
uintptr_t DialogManager();
// Call on the game thread.
std::vector<DialogInfo> ReadActiveDialogs();
// For the dev server: runs the read on the game thread.
std::wstring DialogsText();

// GUICallbackMsgType values (StarWarsI.pdb).
enum : int { kMsgEsc = 0, kMsgPushbutton = 1, kMsgRadio = 2, kMsgCheckbox = 3, kMsgSlider = 4, kMsgSliderReleased = 5,
             kMsgEditbox = 6, kMsgCombobox = 7, kMsgListbox = 10, kMsgListboxSelect = 11 };
// Sends a gadget message to a dialog's callback, as the gadget itself would. Game thread only.
bool GuiSend(uintptr_t dialog, int message, const std::string& gadget, int intParam = 0, bool boolParam = false,
             float floatParam = 0, int intParam2 = 0);
std::wstring PressText(const std::string& gadget);  // dev server: press a button by its IDName

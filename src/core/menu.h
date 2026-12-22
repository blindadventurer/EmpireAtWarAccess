#pragma once
#include <string>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

void MenuStart();  // installs the key callback and the dialog poll
void MenuStop();
std::wstring MenuText();  // dev server: the current dialog's items as the mod speaks them
// dev server: handles vk as if pressed (on the game thread); returns whether the menu took it.
bool MenuKey(unsigned vk);
bool MenuHandleKey(UINT msg, WPARAM vk, LPARAM lp);  // game thread: true when the menu took it
bool MenuIsOpen();  // a game dialog with items is on top (game thread)

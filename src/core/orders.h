#pragma once
#include <string>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

void OrdersStart();  // swaps the attack notification slots (game thread or before the game uses them)
void OrdersStop();   // puts them back
bool OrdersHandleKey(UINT msg, WPARAM vk, LPARAM lp);  // [ status, Shift+End, Ctrl+Shift+End, Backspace
bool OrdersKey(unsigned vk, bool ctrl, bool shift);   // dev server
std::wstring OrdersText();                            // dev server
int SelectionCount();
uintptr_t GameSelectionFirst();  // the first object of the game's selection (GameObjectClass*), 0 if none
DWORD GameSelectionTick();       // GetTickCount when the selection last changed or a group key was pressed                                 // objects in the game's selection
// Game thread: the selection goes to pos (attack-move when attack), the game's own move event.
bool SendMoveToPosition(const float pos[3], bool attack);
// Game thread: ends the movie camera (Space) or unit preview with the game's own
// End_Cinematic_Mode; true when one was on.
bool LeaveMovieCamera();

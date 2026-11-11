#ifndef SCREEN_PILOT_HOTKEY_H
#define SCREEN_PILOT_HOTKEY_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdbool.h>

#define DT_HOTKEY_ID 1

bool dt_hotkey_register(HWND window);
void dt_hotkey_unregister(HWND window);

#endif

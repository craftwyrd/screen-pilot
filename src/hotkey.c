#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "hotkey.h"

bool dt_hotkey_register(HWND window) {
    return RegisterHotKey(window, DT_HOTKEY_ID,
                          MOD_WIN | MOD_SHIFT | MOD_NOREPEAT, 'D') != FALSE;
}

void dt_hotkey_unregister(HWND window) {
    UnregisterHotKey(window, DT_HOTKEY_ID);
}

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "win32_util.h"

#include <stdio.h>

bool dt_get_executable_path(wchar_t *path, size_t capacity) {
    DWORD length;

    if (path == NULL || capacity == 0 || capacity > MAXDWORD) {
        return false;
    }

    length = GetModuleFileNameW(NULL, path, (DWORD)capacity);
    return length > 0 && length < capacity;
}

void dt_show_last_error(const wchar_t *context) {
    DWORD code = GetLastError();
    wchar_t system_message[512] = L"Unknown Windows error.";
    wchar_t message[768];

    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   NULL, code, 0, system_message, ARRAYSIZE(system_message), NULL);
    swprintf(message, ARRAYSIZE(message), L"%ls\n\nWindows error %lu: %ls",
             context, (unsigned long)code, system_message);
    MessageBoxW(NULL, message, L"Current Monitor Desktop", MB_OK | MB_ICONERROR);
}

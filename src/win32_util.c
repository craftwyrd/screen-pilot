#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include "win32_util.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

bool dt_open_file_location(const wchar_t *path) {
    static const wchar_t prefix[] = L"/select,\"";
    size_t path_length;
    size_t capacity;
    wchar_t *parameters;
    HINSTANCE result;

    if (path == NULL || path[0] == L'\0') {
        SetLastError(ERROR_INVALID_PARAMETER);
        return false;
    }

    path_length = wcslen(path);
    capacity = ARRAYSIZE(prefix) + path_length + 1;
    parameters = malloc(capacity * sizeof(*parameters));
    if (parameters == NULL) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return false;
    }
    swprintf(parameters, capacity, L"%ls%ls\"", prefix, path);

    result = ShellExecuteW(NULL, L"open", L"explorer.exe", parameters,
                           NULL, SW_SHOWNORMAL);
    free(parameters);
    return (intptr_t)result > 32;
}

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
    MessageBoxW(NULL, message, L"Screen Pilot", MB_OK | MB_ICONERROR);
}

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "autostart.h"

#include <stdlib.h>
#include <wctype.h>

static const wchar_t *DT_RUN_KEY =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t *DT_RUN_VALUE = L"CurrentMonitorDesktop";

static wchar_t *dt_trim_and_unquote(const wchar_t *command) {
    const wchar_t *start = command;
    const wchar_t *end;
    size_t length;
    wchar_t *copy;

    if (command == NULL) {
        return NULL;
    }

    while (iswspace(*start)) {
        ++start;
    }
    end = start + wcslen(start);
    while (end > start && iswspace(end[-1])) {
        --end;
    }

    if (end - start >= 2 && start[0] == L'"' && end[-1] == L'"') {
        ++start;
        --end;
    }

    length = (size_t)(end - start);
    copy = malloc((length + 1) * sizeof(*copy));
    if (copy == NULL) {
        return NULL;
    }

    wmemcpy(copy, start, length);
    copy[length] = L'\0';
    return copy;
}

static wchar_t *dt_normalized_path(const wchar_t *path) {
    DWORD required;
    wchar_t *expanded;
    wchar_t *normalized;

    required = ExpandEnvironmentStringsW(path, NULL, 0);
    if (required == 0) {
        return NULL;
    }
    expanded = malloc((size_t)required * sizeof(*expanded));
    if (expanded == NULL || ExpandEnvironmentStringsW(path, expanded, required) == 0) {
        free(expanded);
        return NULL;
    }

    required = GetFullPathNameW(expanded, 0, NULL, NULL);
    if (required == 0) {
        free(expanded);
        return NULL;
    }
    normalized = malloc((size_t)required * sizeof(*normalized));
    if (normalized == NULL ||
        GetFullPathNameW(expanded, required, normalized, NULL) == 0) {
        free(expanded);
        free(normalized);
        return NULL;
    }

    free(expanded);
    return normalized;
}

bool dt_autostart_make_command(
    const wchar_t *executable_path,
    wchar_t *command,
    size_t command_capacity
) {
    size_t path_length;

    if (executable_path == NULL || command == NULL) {
        return false;
    }
    path_length = wcslen(executable_path);
    if (path_length + 3 > command_capacity) {
        return false;
    }

    command[0] = L'"';
    wmemcpy(command + 1, executable_path, path_length);
    command[path_length + 1] = L'"';
    command[path_length + 2] = L'\0';
    return true;
}

bool dt_autostart_command_matches(
    const wchar_t *stored_command,
    const wchar_t *executable_path
) {
    wchar_t *unquoted = dt_trim_and_unquote(stored_command);
    wchar_t *stored_path;
    wchar_t *current_path;
    bool matches = false;

    if (unquoted == NULL || executable_path == NULL ||
        wcschr(unquoted, L'"') != NULL) {
        free(unquoted);
        return false;
    }

    stored_path = dt_normalized_path(unquoted);
    current_path = dt_normalized_path(executable_path);
    if (stored_path != NULL && current_path != NULL) {
        matches = _wcsicmp(stored_path, current_path) == 0;
    }

    free(unquoted);
    free(stored_path);
    free(current_path);
    return matches;
}

bool dt_autostart_is_enabled(const wchar_t *executable_path) {
    HKEY key;
    DWORD type = 0;
    DWORD bytes = 0;
    wchar_t *command;
    bool enabled = false;

    if (RegOpenKeyExW(HKEY_CURRENT_USER, DT_RUN_KEY, 0, KEY_QUERY_VALUE, &key) !=
        ERROR_SUCCESS) {
        return false;
    }
    if (RegQueryValueExW(key, DT_RUN_VALUE, NULL, &type, NULL, &bytes) != ERROR_SUCCESS ||
        (type != REG_SZ && type != REG_EXPAND_SZ) || bytes < sizeof(wchar_t)) {
        RegCloseKey(key);
        return false;
    }

    command = calloc(1, (size_t)bytes + sizeof(wchar_t));
    if (command != NULL &&
        RegQueryValueExW(key, DT_RUN_VALUE, NULL, &type, (BYTE *)command, &bytes) ==
            ERROR_SUCCESS) {
        enabled = dt_autostart_command_matches(command, executable_path);
    }

    free(command);
    RegCloseKey(key);
    return enabled;
}

bool dt_autostart_set_enabled(const wchar_t *executable_path, bool enabled) {
    HKEY key;
    LONG status;

    status = RegCreateKeyExW(HKEY_CURRENT_USER, DT_RUN_KEY, 0, NULL, 0,
                             KEY_SET_VALUE, NULL, &key, NULL);
    if (status != ERROR_SUCCESS) {
        SetLastError((DWORD)status);
        return false;
    }

    if (enabled) {
        size_t capacity = wcslen(executable_path) + 3;
        wchar_t *command = malloc(capacity * sizeof(*command));
        if (command == NULL ||
            !dt_autostart_make_command(executable_path, command, capacity)) {
            free(command);
            RegCloseKey(key);
            return false;
        }
        status = RegSetValueExW(key, DT_RUN_VALUE, 0, REG_SZ,
                                (const BYTE *)command,
                                (DWORD)((wcslen(command) + 1) * sizeof(wchar_t)));
        free(command);
    } else {
        status = RegDeleteValueW(key, DT_RUN_VALUE);
        if (status == ERROR_FILE_NOT_FOUND) {
            status = ERROR_SUCCESS;
        }
    }

    RegCloseKey(key);
    if (status != ERROR_SUCCESS) {
        SetLastError((DWORD)status);
    }
    return status == ERROR_SUCCESS;
}

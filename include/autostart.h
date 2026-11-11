#ifndef CURRENT_MONITOR_DESKTOP_AUTOSTART_H
#define CURRENT_MONITOR_DESKTOP_AUTOSTART_H

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

bool dt_autostart_make_command(
    const wchar_t *executable_path,
    wchar_t *command,
    size_t command_capacity
);
bool dt_autostart_command_matches(
    const wchar_t *stored_command,
    const wchar_t *executable_path
);
bool dt_autostart_is_enabled(const wchar_t *executable_path);
bool dt_autostart_set_enabled(const wchar_t *executable_path, bool enabled);

#endif

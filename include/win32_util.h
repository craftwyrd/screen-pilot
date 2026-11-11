#ifndef CURRENT_MONITOR_DESKTOP_WIN32_UTIL_H
#define CURRENT_MONITOR_DESKTOP_WIN32_UTIL_H

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

bool dt_get_executable_path(wchar_t *path, size_t capacity);
void dt_show_last_error(const wchar_t *context);

#endif

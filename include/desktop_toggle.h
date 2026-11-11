#ifndef CURRENT_MONITOR_DESKTOP_DESKTOP_TOGGLE_H
#define CURRENT_MONITOR_DESKTOP_DESKTOP_TOGGLE_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdbool.h>

#include "batch.h"

#define DT_MESSAGE_WINDOW_RESTORED (WM_APP + 2)
#define DT_DESKTOP_PRUNE_TIMER_ID 41

typedef struct DtDesktopToggle {
    HWND message_window;
    DWORD process_id;
    DtMonitorStore monitors;
    HWINEVENTHOOK minimize_end_hook;
} DtDesktopToggle;

bool dt_desktop_toggle_init(DtDesktopToggle *toggle, HWND message_window);
void dt_desktop_toggle_dispose(DtDesktopToggle *toggle);
bool dt_desktop_toggle_at_cursor(DtDesktopToggle *toggle);
void dt_desktop_toggle_settle(DtDesktopToggle *toggle);
void dt_desktop_toggle_forget_window(DtDesktopToggle *toggle, HWND window);

#endif

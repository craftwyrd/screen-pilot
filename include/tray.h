#ifndef CURRENT_MONITOR_DESKTOP_TRAY_H
#define CURRENT_MONITOR_DESKTOP_TRAY_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdbool.h>

#define DT_TRAY_CALLBACK_MESSAGE (WM_APP + 1)
#define DT_TRAY_ICON_ID 1
#define DT_COMMAND_AUTOSTART 1001
#define DT_COMMAND_EXIT 1002

typedef struct DtTray {
    HWND window;
    HICON icon;
    bool installed;
} DtTray;

bool dt_tray_add(DtTray *tray, HWND window);
void dt_tray_remove(DtTray *tray);
void dt_tray_show_menu(HWND window, bool autostart_enabled, POINT location);

#endif

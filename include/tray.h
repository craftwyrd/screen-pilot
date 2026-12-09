#ifndef SCREEN_PILOT_TRAY_H
#define SCREEN_PILOT_TRAY_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdbool.h>
#include <stddef.h>

#define DT_TRAY_CALLBACK_MESSAGE (WM_APP + 1)
#define DT_TRAY_ICON_ID 1
#define DT_COMMAND_AUTOSTART 1001
#define DT_COMMAND_EXIT 1002
#define DT_COMMAND_OPEN_LOCATION 1003
#define DT_COMMAND_PIN_PICK 1004
#define DT_COMMAND_UNPIN_ALL 1005
/* Unpins the pinned window listed at (command - DT_COMMAND_UNPIN_FIRST). */
#define DT_COMMAND_UNPIN_FIRST 1100
#define DT_TRAY_MAX_PINNED 64

typedef struct DtTray {
    HWND window;
    HICON icon;
    bool installed;
} DtTray;

bool dt_tray_add(DtTray *tray, HWND window);
void dt_tray_remove(DtTray *tray);

/* Shows the tray menu; pinned_labels name the pinned windows, in order. */
void dt_tray_show_menu(HWND window, bool autostart_enabled,
                       const wchar_t *const *pinned_labels, size_t pinned_count,
                       POINT location);

#endif

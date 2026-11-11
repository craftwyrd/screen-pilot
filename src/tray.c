#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include "tray.h"
#include "resource_ids.h"

#include <string.h>

static void dt_fill_notify_data(const DtTray *tray, NOTIFYICONDATAW *data) {
    memset(data, 0, sizeof(*data));
    data->cbSize = sizeof(*data);
    data->hWnd = tray->window;
    data->uID = DT_TRAY_ICON_ID;
}

bool dt_tray_add(DtTray *tray, HWND window) {
    NOTIFYICONDATAW data;

    if (tray == NULL || window == NULL) {
        return false;
    }

    if (tray->installed) {
        dt_tray_remove(tray);
    }

    tray->window = window;
    tray->icon = LoadIconW(GetModuleHandleW(NULL),
                           MAKEINTRESOURCEW(IDI_SCREEN_PILOT));
    dt_fill_notify_data(tray, &data);
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    data.uCallbackMessage = DT_TRAY_CALLBACK_MESSAGE;
    data.hIcon = tray->icon;
    wcsncpy(data.szTip, L"Screen Pilot", ARRAYSIZE(data.szTip) - 1);

    if (!Shell_NotifyIconW(NIM_ADD, &data)) {
        return false;
    }

    data.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &data);
    tray->installed = true;
    return true;
}

void dt_tray_remove(DtTray *tray) {
    NOTIFYICONDATAW data;

    if (tray == NULL || !tray->installed) {
        return;
    }

    dt_fill_notify_data(tray, &data);
    Shell_NotifyIconW(NIM_DELETE, &data);
    tray->installed = false;
}

void dt_tray_show_menu(HWND window, bool autostart_enabled, POINT location) {
    HMENU menu = CreatePopupMenu();

    if (menu == NULL) {
        return;
    }

    AppendMenuW(menu,
                MF_STRING | (autostart_enabled ? MF_CHECKED : MF_UNCHECKED),
                DT_COMMAND_AUTOSTART,
                L"Start with Windows");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, DT_COMMAND_EXIT, L"Exit");

    SetForegroundWindow(window);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_LEFTALIGN,
                   location.x, location.y, 0, window, NULL);
    PostMessageW(window, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

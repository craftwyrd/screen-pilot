#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include "tray.h"
#include "resource_ids.h"

#include <string.h>
#include <wchar.h>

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

static void dt_tray_append_pinned(HMENU menu, const wchar_t *const *pinned_labels,
                                  size_t pinned_count) {
    HMENU pinned_menu;
    wchar_t caption[64];
    size_t index;

    if (pinned_count > DT_TRAY_MAX_PINNED) {
        pinned_count = DT_TRAY_MAX_PINNED;
    }
    if (pinned_labels == NULL || pinned_count == 0 ||
        (pinned_menu = CreatePopupMenu()) == NULL) {
        AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, L"Pinned Windows");
        return;
    }

    AppendMenuW(pinned_menu, MF_STRING | MF_GRAYED, 0, L"Click a window to unpin it");
    AppendMenuW(pinned_menu, MF_SEPARATOR, 0, NULL);
    for (index = 0; index < pinned_count; ++index) {
        AppendMenuW(pinned_menu, MF_STRING | MF_CHECKED,
                    DT_COMMAND_UNPIN_FIRST + index, pinned_labels[index]);
    }
    AppendMenuW(pinned_menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(pinned_menu, MF_STRING, DT_COMMAND_UNPIN_ALL, L"Unpin All");

    swprintf(caption, ARRAYSIZE(caption), L"Pinned Windows (%u)", (unsigned)pinned_count);
    AppendMenuW(menu, MF_STRING | MF_POPUP, (UINT_PTR)pinned_menu, caption);
}

void dt_tray_show_menu(HWND window, bool autostart_enabled,
                       const wchar_t *const *pinned_labels, size_t pinned_count,
                       POINT location) {
    HMENU menu = CreatePopupMenu();

    if (menu == NULL) {
        return;
    }

    AppendMenuW(menu, MF_STRING, DT_COMMAND_PIN_PICK, L"Pin Window...");
    dt_tray_append_pinned(menu, pinned_labels, pinned_count);
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu,
                MF_STRING | (autostart_enabled ? MF_CHECKED : MF_UNCHECKED),
                DT_COMMAND_AUTOSTART,
                L"Start with Windows");
    AppendMenuW(menu, MF_STRING, DT_COMMAND_OPEN_LOCATION, L"Open File Location");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, DT_COMMAND_EXIT, L"Exit");

    SetForegroundWindow(window);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_LEFTALIGN,
                   location.x, location.y, 0, window, NULL);
    PostMessageW(window, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

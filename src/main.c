#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include <stdbool.h>
#include <string.h>

#include "autostart.h"
#include "desktop_toggle.h"
#include "hotkey.h"
#include "resource_ids.h"
#include "tray.h"
#include "win32_util.h"
#include "window_pin.h"

#define DT_WINDOW_CLASS L"ScreenPilot.MessageWindow"
#define DT_MUTEX_NAME L"Local\\ScreenPilot.Singleton"
#define DT_MAX_PATH_LENGTH 32768

typedef struct DtApplication {
    HINSTANCE instance;
    HWND window;
    HANDLE mutex;
    UINT taskbar_created_message;
    wchar_t executable_path[DT_MAX_PATH_LENGTH];
    DtDesktopToggle desktop_toggle;
    DtTray tray;
    DtWindowPin window_pin;
} DtApplication;

static DtApplication application;

static void dt_show_tray_menu(HWND window, LPARAM parameter) {
    POINT location;
    UINT event = LOWORD(parameter);
    wchar_t pinned_labels[DT_PIN_MAX_WINDOWS][DT_PIN_MENU_LABEL_CAPACITY];
    const wchar_t *pinned_items[DT_PIN_MAX_WINDOWS];
    size_t pinned_count;
    size_t index;

    if (event != WM_CONTEXTMENU && event != NIN_SELECT &&
        event != NIN_KEYSELECT && event != WM_RBUTTONUP) {
        return;
    }

    if (event == WM_CONTEXTMENU) {
        DWORD message_position = GetMessagePos();
        location.x = (short)LOWORD(message_position);
        location.y = (short)HIWORD(message_position);
    } else if (!GetCursorPos(&location)) {
        location.x = 0;
        location.y = 0;
    }

    pinned_count = dt_window_pin_menu_snapshot(&application.window_pin,
                                               pinned_labels, DT_PIN_MAX_WINDOWS);
    for (index = 0; index < pinned_count; ++index) {
        pinned_items[index] = pinned_labels[index];
    }

    dt_tray_show_menu(window,
                      dt_autostart_is_enabled(application.executable_path),
                      pinned_items, pinned_count,
                      location);
}

static void dt_open_executable_location(void) {
    if (!dt_open_file_location(application.executable_path)) {
        dt_show_last_error(L"Could not open the Screen Pilot file location.");
    }
}

static void dt_toggle_autostart(void) {
    bool currently_enabled = dt_autostart_is_enabled(application.executable_path);

    if (!dt_autostart_set_enabled(application.executable_path, !currently_enabled)) {
        dt_show_last_error(L"Could not update the Start with Windows setting.");
    }
}

static LRESULT CALLBACK dt_window_procedure(
    HWND window,
    UINT message,
    WPARAM w_parameter,
    LPARAM l_parameter
) {
    if (message == application.taskbar_created_message &&
        application.taskbar_created_message != 0) {
        if (!dt_tray_add(&application.tray, window)) {
            dt_show_last_error(L"Could not restore the notification-area icon.");
            PostQuitMessage(1);
        }
        return 0;
    }

    switch (message) {
        case WM_HOTKEY:
            if (w_parameter == DT_HOTKEY_ID &&
                !dt_desktop_toggle_at_cursor(&application.desktop_toggle)) {
                MessageBeep(MB_ICONWARNING);
            }
            return 0;

        case DT_TRAY_CALLBACK_MESSAGE:
            dt_show_tray_menu(window, l_parameter);
            return 0;

        case DT_MESSAGE_WINDOW_RESTORED:
            dt_desktop_toggle_forget_window(&application.desktop_toggle,
                                            (HWND)w_parameter);
            return 0;

        case WM_COMMAND:
            if (LOWORD(w_parameter) >= DT_COMMAND_UNPIN_FIRST &&
                LOWORD(w_parameter) < DT_COMMAND_UNPIN_FIRST + DT_PIN_MAX_WINDOWS) {
                dt_window_pin_unpin_menu_item(
                    &application.window_pin,
                    (size_t)(LOWORD(w_parameter) - DT_COMMAND_UNPIN_FIRST));
                return 0;
            }
            switch (LOWORD(w_parameter)) {
                case DT_COMMAND_PIN_PICK:
                    dt_window_pin_begin_pick(&application.window_pin);
                    return 0;
                case DT_COMMAND_UNPIN_ALL:
                    dt_window_pin_unpin_all(&application.window_pin);
                    return 0;
                case DT_COMMAND_AUTOSTART:
                    dt_toggle_autostart();
                    return 0;
                case DT_COMMAND_OPEN_LOCATION:
                    dt_open_executable_location();
                    return 0;
                case DT_COMMAND_EXIT:
                    PostQuitMessage(0);
                    return 0;
                default:
                    break;
            }
            break;

        case WM_TIMER:
            if (w_parameter == DT_DESKTOP_PRUNE_TIMER_ID) {
                KillTimer(window, DT_DESKTOP_PRUNE_TIMER_ID);
                dt_desktop_toggle_settle(&application.desktop_toggle);
            }
            return 0;

        case WM_DISPLAYCHANGE:
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }

    return DefWindowProcW(window, message, w_parameter, l_parameter);
}

static bool dt_create_message_window(HINSTANCE instance) {
    WNDCLASSEXW window_class;

    memset(&window_class, 0, sizeof(window_class));
    window_class.cbSize = sizeof(window_class);
    window_class.lpfnWndProc = dt_window_procedure;
    window_class.hInstance = instance;
    window_class.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_SCREEN_PILOT));
    window_class.hCursor = LoadCursorW(NULL, IDC_ARROW);
    window_class.lpszClassName = DT_WINDOW_CLASS;

    if (RegisterClassExW(&window_class) == 0) {
        return false;
    }

    application.window = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        DT_WINDOW_CLASS,
        L"Screen Pilot",
        WS_OVERLAPPED,
        0, 0, 0, 0,
        NULL, NULL, instance, NULL
    );
    return application.window != NULL;
}

int WINAPI wWinMain(
    HINSTANCE instance,
    HINSTANCE previous_instance,
    PWSTR command_line,
    int show_command
) {
    MSG message;
    int exit_code = 0;

    (void)previous_instance;
    (void)command_line;
    (void)show_command;

    memset(&application, 0, sizeof(application));
    application.instance = instance;

    application.mutex = CreateMutexW(NULL, FALSE, DT_MUTEX_NAME);
    if (application.mutex == NULL) {
        dt_show_last_error(L"Could not create the single-instance lock.");
        return 1;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(application.mutex);
        return 0;
    }

    if (!dt_get_executable_path(application.executable_path,
                                ARRAYSIZE(application.executable_path))) {
        dt_show_last_error(L"Could not determine the executable path.");
        exit_code = 1;
        goto cleanup_mutex;
    }

    application.taskbar_created_message = RegisterWindowMessageW(L"TaskbarCreated");
    if (!dt_create_message_window(instance)) {
        dt_show_last_error(L"Could not create the message window.");
        exit_code = 1;
        goto cleanup_mutex;
    }

    if (!dt_desktop_toggle_init(&application.desktop_toggle, application.window)) {
        MessageBoxW(NULL, L"Could not initialize desktop toggling.",
                    L"Screen Pilot", MB_OK | MB_ICONERROR);
        exit_code = 1;
        goto cleanup_window;
    }

    if (!dt_hotkey_register(application.window)) {
        MessageBoxW(NULL,
                    L"Win+Shift+D is already in use by another application.",
                    L"Screen Pilot", MB_OK | MB_ICONERROR);
        exit_code = 1;
        goto cleanup_toggle;
    }

    if (!dt_window_pin_init(&application.window_pin, instance, application.window)) {
        dt_show_last_error(L"Could not initialize window pinning.");
        exit_code = 1;
        goto cleanup_hotkey;
    }

    if (!dt_tray_add(&application.tray, application.window)) {
        dt_show_last_error(L"Could not create the notification-area icon.");
        exit_code = 1;
        goto cleanup_pin;
    }

    for (;;) {
        BOOL message_result = GetMessageW(&message, NULL, 0, 0);
        if (message_result == 0) {
            exit_code = (int)message.wParam;
            break;
        }
        if (message_result == -1) {
            dt_show_last_error(L"The Windows message loop failed.");
            exit_code = 1;
            break;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    dt_tray_remove(&application.tray);
cleanup_pin:
    dt_window_pin_dispose(&application.window_pin);
cleanup_hotkey:
    dt_hotkey_unregister(application.window);
cleanup_toggle:
    dt_desktop_toggle_dispose(&application.desktop_toggle);
cleanup_window:
    if (IsWindow(application.window)) {
        DestroyWindow(application.window);
    }
cleanup_mutex:
    CloseHandle(application.mutex);
    return exit_code;
}

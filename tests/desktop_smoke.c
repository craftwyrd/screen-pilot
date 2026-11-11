#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define DT_TARGET_CLASS L"CurrentMonitorDesktop.MessageWindow"
#define DT_TEST_CLASS L"CurrentMonitorDesktop.SmokeWindow"

static LRESULT CALLBACK dt_smoke_window_procedure(
    HWND window,
    UINT message,
    WPARAM w_parameter,
    LPARAM l_parameter
) {
    if (message == WM_CLOSE) {
        DestroyWindow(window);
        return 0;
    }
    return DefWindowProcW(window, message, w_parameter, l_parameter);
}

static bool dt_wait_for_iconic(HWND window, bool expected) {
    DWORD elapsed;

    for (elapsed = 0; elapsed < 3000; elapsed += 50) {
        MSG message;
        while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if ((IsIconic(window) != FALSE) == expected) {
            return true;
        }
        Sleep(50);
    }
    return false;
}

static void dt_pump_messages_for(DWORD duration_ms) {
    DWORD start = GetTickCount();

    while (GetTickCount() - start < duration_ms) {
        MSG message;
        while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        Sleep(10);
    }
}

int wmain(void) {
    HINSTANCE instance = GetModuleHandleW(NULL);
    WNDCLASSEXW window_class;
    HWND utility;
    HWND left;
    HWND left_new;
    HWND left_rapid;
    HWND right;
    POINT original_cursor;
    int failures = 0;

    utility = FindWindowW(DT_TARGET_CLASS, NULL);
    if (utility == NULL) {
        fwprintf(stderr, L"Utility message window was not found.\n");
        return 2;
    }

    memset(&window_class, 0, sizeof(window_class));
    window_class.cbSize = sizeof(window_class);
    window_class.hInstance = instance;
    window_class.lpfnWndProc = dt_smoke_window_procedure;
    window_class.hCursor = LoadCursorW(NULL, IDC_ARROW);
    window_class.lpszClassName = DT_TEST_CLASS;
    if (RegisterClassExW(&window_class) == 0) {
        fwprintf(stderr, L"Could not register smoke window class.\n");
        return 2;
    }

    left = CreateWindowExW(0, DT_TEST_CLASS, L"Desktop Toggle Smoke Left",
                           WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                           100, 100, 500, 400,
                           NULL, NULL, instance, NULL);
    right = CreateWindowExW(0, DT_TEST_CLASS, L"Desktop Toggle Smoke Right",
                            WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                            2100, 100, 500, 400,
                            NULL, NULL, instance, NULL);
    if (left == NULL || right == NULL) {
        fwprintf(stderr, L"Could not create smoke windows.\n");
        return 2;
    }
    UpdateWindow(left);
    UpdateWindow(right);
    Sleep(300);

    GetCursorPos(&original_cursor);
    SetCursorPos(300, 300);

    if (!PostMessageW(utility, WM_HOTKEY, 1, 0)) {
        fwprintf(stderr, L"Could not post test hotkey message.\n");
        failures++;
    }
    if (!dt_wait_for_iconic(left, true)) {
        fwprintf(stderr, L"Left monitor test window was not minimized.\n");
        failures++;
    }
    if (IsIconic(right)) {
        fwprintf(stderr, L"Right monitor test window was minimized unexpectedly.\n");
        failures++;
    }

    Sleep(700);
    left_new = CreateWindowExW(0, DT_TEST_CLASS, L"Desktop Toggle Smoke New Left",
                               WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                               700, 100, 500, 400,
                               NULL, NULL, instance, NULL);
    if (left_new == NULL) {
        fwprintf(stderr, L"Could not create the new left monitor smoke window.\n");
        failures++;
    } else {
        UpdateWindow(left_new);
    }

    PostMessageW(utility, WM_HOTKEY, 1, 0);
    if (left_new == NULL || !dt_wait_for_iconic(left_new, true)) {
        fwprintf(stderr, L"New left monitor window was not minimized.\n");
        failures++;
    }
    if (!IsIconic(left)) {
        fwprintf(stderr, L"The earlier left monitor window was restored unexpectedly.\n");
        failures++;
    }
    if (IsIconic(right)) {
        fwprintf(stderr, L"Right monitor test window changed unexpectedly.\n");
        failures++;
    }

    Sleep(700);
    PostMessageW(utility, WM_HOTKEY, 1, 0);
    if (left_new == NULL || !dt_wait_for_iconic(left_new, false)) {
        fwprintf(stderr, L"New left monitor window was not restored.\n");
        failures++;
    }
    if (!IsIconic(left)) {
        fwprintf(stderr, L"The earlier left monitor window changed unexpectedly.\n");
        failures++;
    }

    left_rapid = CreateWindowExW(0, DT_TEST_CLASS, L"Desktop Toggle Smoke Rapid Left",
                                 WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                 1300, 100, 500, 400,
                                 NULL, NULL, instance, NULL);
    if (left_rapid == NULL) {
        fwprintf(stderr, L"Could not create the rapid-toggle smoke window.\n");
        failures++;
    } else {
        UpdateWindow(left_rapid);
    }
    Sleep(300);
    PostMessageW(utility, WM_HOTKEY, 1, 0);
    PostMessageW(utility, WM_HOTKEY, 1, 0);
    dt_pump_messages_for(1500);
    if (left_rapid == NULL || IsIconic(left_rapid)) {
        fwprintf(stderr, L"Rapid double toggle stranded the new left window.\n");
        failures++;
    }
    if (!IsIconic(left)) {
        fwprintf(stderr, L"Rapid double toggle changed the earlier left window.\n");
        failures++;
    }
    if (IsIconic(right)) {
        fwprintf(stderr, L"Rapid double toggle changed the right test window.\n");
        failures++;
    }

    SetCursorPos(original_cursor.x, original_cursor.y);
    DestroyWindow(left);
    if (left_new != NULL) {
        DestroyWindow(left_new);
    }
    if (left_rapid != NULL) {
        DestroyWindow(left_rapid);
    }
    DestroyWindow(right);
    UnregisterClassW(DT_TEST_CLASS, instance);

    if (failures != 0) {
        fwprintf(stderr, L"Desktop smoke test failed: %d issue(s).\n", failures);
        return 1;
    }

    wprintf(L"Desktop smoke test passed.\n");
    return 0;
}

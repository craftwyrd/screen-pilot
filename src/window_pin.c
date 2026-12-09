#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwmapi.h>

#include "window_pin.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "pin_icon.h"

#define DT_PIN_PICKER_CLASS L"ScreenPilot.PinPicker"
#define DT_PIN_BADGE_CLASS L"ScreenPilot.PinBadge"
#define DT_PIN_BADGE_LOGICAL_SIZE 22
#define DT_PIN_TIMER_INTERVAL 200

typedef HRESULT (WINAPI *DtGetDpiForMonitor)(HMONITOR, int, UINT *, UINT *);

typedef struct DtPinHitContext {
    POINT point;
    DWORD own_process_id;
    HWND found;
} DtPinHitContext;

static DtWindowPin *dt_active_pin;

/* ---------------------------------------------------------------- helpers */

static bool dt_pin_is_topmost(HWND window) {
    return (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
}

static bool dt_pin_is_cloaked(HWND window) {
    DWORD cloaked = 0;

    return SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_CLOAKED,
                                           &cloaked, sizeof(cloaked))) &&
           cloaked != 0;
}

static bool dt_pin_get_bounds(HWND window, RECT *bounds) {
    if (SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS,
                                        bounds, sizeof(*bounds)))) {
        return true;
    }
    return GetWindowRect(window, bounds) != FALSE;
}

static UINT dt_pin_monitor_dpi(HMONITOR monitor) {
    static DtGetDpiForMonitor get_dpi_for_monitor;
    static bool resolved;
    UINT dpi_x = 96;
    UINT dpi_y = 96;

    if (!resolved) {
        HMODULE shcore = LoadLibraryW(L"shcore.dll");

        resolved = true;
        if (shcore != NULL) {
            get_dpi_for_monitor = (DtGetDpiForMonitor)(void (*)(void))
                GetProcAddress(shcore, "GetDpiForMonitor");
        }
    }

    /* 0 is MDT_EFFECTIVE_DPI. */
    if (get_dpi_for_monitor == NULL ||
        FAILED(get_dpi_for_monitor(monitor, 0, &dpi_x, &dpi_y)) || dpi_x == 0) {
        return 96;
    }
    return dpi_x;
}

static HBITMAP dt_pin_create_bitmap(int size, bool premultiplied) {
    BITMAPINFO info;
    void *bits = NULL;
    HBITMAP bitmap;
    size_t count = (size_t)size * (size_t)size;

    memset(&info, 0, sizeof(info));
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = size;
    info.bmiHeader.biHeight = -size;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    if (bitmap == NULL || bits == NULL) {
        if (bitmap != NULL) {
            DeleteObject(bitmap);
        }
        return NULL;
    }

    dt_pin_icon_render((uint32_t *)bits, size);
    if (premultiplied) {
        dt_pin_icon_premultiply((uint32_t *)bits, count);
    }
    GdiFlush();
    return bitmap;
}

static HCURSOR dt_pin_create_cursor(void) {
    int size = GetSystemMetrics(SM_CXCURSOR);
    size_t mask_stride;
    void *mask_bits;
    ICONINFO info;
    HCURSOR cursor = NULL;
    int hotspot_x;
    int hotspot_y;

    if (size <= 0) {
        size = 32;
    }

    mask_stride = ((size_t)size + 15) / 16 * 2;
    mask_bits = calloc(mask_stride * (size_t)size, 1);
    if (mask_bits == NULL) {
        return NULL;
    }

    dt_pin_icon_hotspot(size, &hotspot_x, &hotspot_y);
    memset(&info, 0, sizeof(info));
    info.fIcon = FALSE;
    info.xHotspot = (DWORD)hotspot_x;
    info.yHotspot = (DWORD)hotspot_y;
    info.hbmMask = CreateBitmap(size, size, 1, 1, mask_bits);
    info.hbmColor = dt_pin_create_bitmap(size, false);

    if (info.hbmMask != NULL && info.hbmColor != NULL) {
        cursor = (HCURSOR)CreateIconIndirect(&info);
    }

    if (info.hbmMask != NULL) {
        DeleteObject(info.hbmMask);
    }
    if (info.hbmColor != NULL) {
        DeleteObject(info.hbmColor);
    }
    free(mask_bits);
    return cursor;
}

/* ---------------------------------------------------------------- badges */

static bool dt_pin_paint_badge(HWND badge, int size, POINT position) {
    HDC screen = GetDC(NULL);
    HDC memory;
    HBITMAP bitmap;
    HGDIOBJ previous;
    SIZE extent = {size, size};
    POINT source = {0, 0};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    BOOL painted = FALSE;

    if (screen == NULL) {
        return false;
    }

    memory = CreateCompatibleDC(screen);
    bitmap = dt_pin_create_bitmap(size, true);
    if (memory != NULL && bitmap != NULL) {
        previous = SelectObject(memory, bitmap);
        painted = UpdateLayeredWindow(badge, screen, &position, &extent, memory,
                                      &source, 0, &blend, ULW_ALPHA);
        SelectObject(memory, previous);
    }

    if (bitmap != NULL) {
        DeleteObject(bitmap);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    ReleaseDC(NULL, screen);
    return painted != FALSE;
}

static void dt_pin_hide_badge(DtPinEntry *entry) {
    if (IsWindowVisible(entry->badge)) {
        ShowWindow(entry->badge, SW_HIDE);
    }
}

/* Moves the badge to the target's corner; raise also puts it above the target. */
static void dt_pin_refresh(DtPinEntry *entry, bool raise) {
    RECT bounds;
    HMONITOR monitor;
    MONITORINFO monitor_info;
    DtRect window_rect;
    DtRect monitor_rect;
    long x;
    long y;
    int size;
    UINT flags = SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW;

    if (!IsWindow(entry->target) || !IsWindowVisible(entry->target) ||
        IsIconic(entry->target) || dt_pin_is_cloaked(entry->target) ||
        !dt_pin_get_bounds(entry->target, &bounds)) {
        dt_pin_hide_badge(entry);
        return;
    }

    monitor = MonitorFromWindow(entry->target, MONITOR_DEFAULTTONEAREST);
    memset(&monitor_info, 0, sizeof(monitor_info));
    monitor_info.cbSize = sizeof(monitor_info);
    if (monitor == NULL || !GetMonitorInfoW(monitor, &monitor_info)) {
        dt_pin_hide_badge(entry);
        return;
    }

    size = MulDiv(DT_PIN_BADGE_LOGICAL_SIZE, (int)dt_pin_monitor_dpi(monitor), 96);
    window_rect = (DtRect){bounds.left, bounds.top, bounds.right, bounds.bottom};
    monitor_rect = (DtRect){
        monitor_info.rcMonitor.left,
        monitor_info.rcMonitor.top,
        monitor_info.rcMonitor.right,
        monitor_info.rcMonitor.bottom
    };
    dt_pin_badge_position(window_rect, monitor_rect, size, &x, &y);

    if (size != entry->badge_size) {
        POINT position = {x, y};

        if (!dt_pin_paint_badge(entry->badge, size, position)) {
            dt_pin_hide_badge(entry);
            return;
        }
        entry->badge_size = size;
    }

    if (!raise) {
        flags |= SWP_NOZORDER;
    }
    SetWindowPos(entry->badge, HWND_TOPMOST, (int)x, (int)y, 0, 0, flags);
}

static void dt_pin_refresh_all(DtWindowPin *pin, bool raise) {
    size_t index;

    for (index = 0; index < pin->count; ++index) {
        dt_pin_refresh(&pin->entries[index], raise);
    }
}

static size_t dt_pin_find_target(const DtWindowPin *pin, HWND target) {
    size_t index;

    for (index = 0; index < pin->count; ++index) {
        if (pin->entries[index].target == target) {
            return index;
        }
    }
    return pin->count;
}

static size_t dt_pin_find_badge(const DtWindowPin *pin, HWND badge) {
    size_t index;

    for (index = 0; index < pin->count; ++index) {
        if (pin->entries[index].badge == badge) {
            return index;
        }
    }
    return pin->count;
}

static void CALLBACK dt_pin_timer(HWND window, UINT message, UINT_PTR id, DWORD time);

static void dt_pin_stop_tracking_if_idle(DtWindowPin *pin) {
    if (pin->count != 0) {
        return;
    }
    if (pin->timer_running) {
        KillTimer(pin->message_window, DT_PIN_TIMER_ID);
        pin->timer_running = false;
    }
    if (pin->foreground_hook != NULL) {
        UnhookWinEvent(pin->foreground_hook);
        pin->foreground_hook = NULL;
    }
}

static void dt_pin_remove_at(DtWindowPin *pin, size_t index, bool unpin) {
    DtPinEntry entry = pin->entries[index];

    memmove(&pin->entries[index], &pin->entries[index + 1],
            (pin->count - index - 1) * sizeof(pin->entries[0]));
    pin->count--;

    if (unpin && IsWindow(entry.target)) {
        SetWindowPos(entry.target, HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    if (entry.hook != NULL) {
        UnhookWinEvent(entry.hook);
    }
    if (entry.badge != NULL) {
        DestroyWindow(entry.badge);
    }
    dt_pin_stop_tracking_if_idle(pin);
}

/*
 * Keeps a pinned window topmost. Some applications, such as WeCom, reset their
 * own z-order every few seconds, and Explorer ignores the first request while
 * it is being activated, so a lost topmost state is restored rather than
 * taken as an unpin. Only the timer passes allow_remove: event callbacks leave
 * closed and abandoned windows to it. Returns false when the entry is gone.
 */
static bool dt_pin_enforce(DtWindowPin *pin, size_t index, bool allow_remove) {
    DtPinEntry *entry = &pin->entries[index];
    uint32_t now = (uint32_t)GetTickCount();
    bool topmost;

    if (!IsWindow(entry->target)) {
        if (allow_remove) {
            dt_pin_remove_at(pin, index, false);
            return false;
        }
        return true;
    }

    topmost = dt_pin_is_topmost(entry->target);
    if (topmost) {
        entry->confirmed = true;
    }

    switch (dt_pin_decide(topmost, entry->confirmed, now,
                          (uint32_t)entry->pinned_at, (uint32_t)entry->last_reassert)) {
        case DT_PIN_ACTION_REASSERT:
            entry->last_reassert = now;
            /* Asynchronous, so a hung application cannot block Screen Pilot. */
            SetWindowPos(entry->target, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
            return true;

        case DT_PIN_ACTION_GIVE_UP:
            if (allow_remove) {
                dt_pin_remove_at(pin, index, false);
                MessageBeep(MB_ICONWARNING);
                return false;
            }
            return true;

        case DT_PIN_ACTION_KEEP:
        default:
            return true;
    }
}

static void dt_pin_enforce_all(DtWindowPin *pin, bool allow_remove) {
    size_t index;

    for (index = pin->count; index > 0; --index) {
        dt_pin_enforce(pin, index - 1, allow_remove);
    }
}

static void CALLBACK dt_pin_target_event(
    HWINEVENTHOOK hook,
    DWORD event,
    HWND window,
    LONG object_id,
    LONG child_id,
    DWORD event_thread,
    DWORD event_time
) {
    size_t index;

    (void)hook;
    (void)event_thread;
    (void)event_time;

    if (dt_active_pin == NULL) {
        return;
    }

    /*
     * A z-order change in the target's process, reported on the desktop
     * window rather than the target: put any window it unpinned back at once.
     */
    if (event == EVENT_OBJECT_REORDER) {
        dt_pin_enforce_all(dt_active_pin, false);
        return;
    }

    if (window == NULL || object_id != OBJID_WINDOW || child_id != CHILDID_SELF) {
        return;
    }

    index = dt_pin_find_target(dt_active_pin, window);
    if (index < dt_active_pin->count) {
        dt_pin_refresh(&dt_active_pin->entries[index], true);
    }
}

static void CALLBACK dt_pin_foreground_event(
    HWINEVENTHOOK hook,
    DWORD event,
    HWND window,
    LONG object_id,
    LONG child_id,
    DWORD event_thread,
    DWORD event_time
) {
    (void)hook;
    (void)event;
    (void)window;
    (void)object_id;
    (void)child_id;
    (void)event_thread;
    (void)event_time;

    if (dt_active_pin != NULL) {
        dt_pin_enforce_all(dt_active_pin, false);
        dt_pin_refresh_all(dt_active_pin, true);
    }
}

static void CALLBACK dt_pin_timer(HWND window, UINT message, UINT_PTR id, DWORD time) {
    size_t index;
    DtWindowPin *pin = dt_active_pin;

    (void)window;
    (void)message;
    (void)id;
    (void)time;

    if (pin == NULL) {
        return;
    }

    for (index = pin->count; index > 0; --index) {
        if (dt_pin_enforce(pin, index - 1, true)) {
            dt_pin_refresh(&pin->entries[index - 1], false);
        }
    }
}

static bool dt_pin_add(DtWindowPin *pin, HWND target) {
    DtPinEntry *entry;
    DWORD process_id = 0;
    bool was_topmost = dt_pin_is_topmost(target);

    if (pin->count >= DT_PIN_MAX_WINDOWS) {
        return false;
    }

    /*
     * Fails for windows of elevated processes. Success does not mean the
     * window is topmost yet; the timer retries until it is confirmed.
     */
    if (!SetWindowPos(target, HWND_TOPMOST, 0, 0, 0, 0,
                      SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE)) {
        return false;
    }

    entry = &pin->entries[pin->count];
    memset(entry, 0, sizeof(*entry));
    entry->target = target;
    entry->was_topmost = was_topmost;
    entry->confirmed = dt_pin_is_topmost(target);
    entry->pinned_at = GetTickCount();
    entry->last_reassert = entry->pinned_at;
    entry->badge = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
        DT_PIN_BADGE_CLASS,
        L"Pinned",
        WS_POPUP,
        0, 0, 0, 0,
        NULL, NULL, pin->instance, NULL
    );
    if (entry->badge == NULL) {
        if (!was_topmost) {
            SetWindowPos(target, HWND_NOTOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        return false;
    }

    GetWindowThreadProcessId(target, &process_id);
    entry->hook = SetWinEventHook(EVENT_OBJECT_DESTROY, EVENT_OBJECT_LOCATIONCHANGE,
                                  NULL, dt_pin_target_event, process_id, 0,
                                  WINEVENT_OUTOFCONTEXT);
    pin->count++;

    if (pin->foreground_hook == NULL) {
        pin->foreground_hook = SetWinEventHook(
            EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
            NULL, dt_pin_foreground_event, 0, 0,
            WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS
        );
    }
    if (!pin->timer_running) {
        pin->timer_running = SetTimer(pin->message_window, DT_PIN_TIMER_ID,
                                      DT_PIN_TIMER_INTERVAL, dt_pin_timer) != 0;
    }

    dt_pin_refresh(entry, true);
    return true;
}

static LRESULT CALLBACK dt_pin_badge_procedure(
    HWND window,
    UINT message,
    WPARAM w_parameter,
    LPARAM l_parameter
) {
    switch (message) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;

        case WM_SETCURSOR:
            SetCursor(LoadCursorW(NULL, IDC_HAND));
            return TRUE;

        case WM_LBUTTONUP:
            if (dt_active_pin != NULL) {
                size_t index = dt_pin_find_badge(dt_active_pin, window);

                if (index < dt_active_pin->count) {
                    dt_pin_remove_at(dt_active_pin, index, true);
                }
            }
            return 0;

        default:
            break;
    }

    return DefWindowProcW(window, message, w_parameter, l_parameter);
}

/* ---------------------------------------------------------------- picking */

static BOOL CALLBACK dt_pin_hit_window(HWND window, LPARAM parameter) {
    DtPinHitContext *context = (DtPinHitContext *)parameter;
    DWORD process_id = 0;
    LONG_PTR extended_style;
    RECT bounds;

    GetWindowThreadProcessId(window, &process_id);
    if (process_id == context->own_process_id ||
        !IsWindowVisible(window) || IsIconic(window)) {
        return TRUE;
    }

    /* Click-through overlays never receive the user's click. */
    extended_style = GetWindowLongPtrW(window, GWL_EXSTYLE);
    if ((extended_style & WS_EX_LAYERED) != 0 &&
        (extended_style & WS_EX_TRANSPARENT) != 0) {
        return TRUE;
    }

    if (dt_pin_is_cloaked(window) || !dt_pin_get_bounds(window, &bounds) ||
        !PtInRect(&bounds, context->point)) {
        return TRUE;
    }

    context->found = window;
    return FALSE;
}

static bool dt_pin_is_shell_window(HWND window) {
    wchar_t class_name[64];

    if (window == GetShellWindow()) {
        return true;
    }
    if (GetClassNameW(window, class_name, 64) == 0) {
        return false;
    }
    return wcscmp(class_name, L"Progman") == 0 ||
           wcscmp(class_name, L"WorkerW") == 0 ||
           wcscmp(class_name, L"Shell_TrayWnd") == 0 ||
           wcscmp(class_name, L"Shell_SecondaryTrayWnd") == 0;
}

static bool dt_pin_is_usable_owner(HWND window) {
    RECT bounds;

    return IsWindowVisible(window) && !IsIconic(window) && !dt_pin_is_cloaked(window) &&
           dt_pin_get_bounds(window, &bounds) &&
           dt_pin_rect_is_usable((DtRect){bounds.left, bounds.top, bounds.right, bounds.bottom});
}

/* Captionless tool or non-activating windows, such as WeCom's title-bar overlay. */
static bool dt_pin_is_decoration(HWND window) {
    LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    LONG_PTR extended_style = GetWindowLongPtrW(window, GWL_EXSTYLE);

    return (style & WS_CAPTION) != WS_CAPTION &&
           (extended_style & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) != 0;
}

/*
 * The application window behind a clicked window: its top-level window, or,
 * for decoration windows, the visible window that owns them. Dialogs keep
 * their own identity, so they can still be pinned on their own.
 */
static HWND dt_pin_resolve_target(HWND window) {
    HWND root = GetAncestor(window, GA_ROOT);
    int depth;

    for (depth = 0; root != NULL && depth < 16 && dt_pin_is_decoration(root); ++depth) {
        HWND owner = GetWindow(root, GW_OWNER);

        if (owner == NULL || !dt_pin_is_usable_owner(owner)) {
            break;
        }
        root = owner;
    }
    return root;
}

static void dt_pin_toggle_at(DtWindowPin *pin, POINT point) {
    HWND hit;
    HWND target;
    DWORD process_id = 0;
    size_t index;

    /* The system hit test skips click-through and fully transparent pixels. */
    hit = WindowFromPoint(point);
    if (hit != NULL) {
        hit = GetAncestor(hit, GA_ROOT);
    }
    if (hit != NULL) {
        GetWindowThreadProcessId(hit, &process_id);
        if (process_id == GetCurrentProcessId()) {
            /* Clicking a badge in pin mode unpins its window. */
            index = dt_pin_find_badge(pin, hit);
            if (index < pin->count) {
                dt_pin_remove_at(pin, index, true);
                return;
            }
            hit = NULL;
        }
    }
    if (hit == NULL) {
        DtPinHitContext context;

        memset(&context, 0, sizeof(context));
        context.point = point;
        context.own_process_id = GetCurrentProcessId();
        EnumWindows(dt_pin_hit_window, (LPARAM)&context);
        hit = context.found;
    }

    target = hit != NULL ? dt_pin_resolve_target(hit) : NULL;
    if (target == NULL || dt_pin_is_shell_window(target)) {
        MessageBeep(MB_ICONWARNING);
        return;
    }

    index = dt_pin_find_target(pin, target);
    if (index < pin->count) {
        dt_pin_remove_at(pin, index, true);
    } else if (!dt_pin_add(pin, target)) {
        MessageBeep(MB_ICONWARNING);
    }
}

static void dt_pin_end_pick(DtWindowPin *pin) {
    HWND picker = pin->picker;

    if (picker != NULL) {
        pin->picker = NULL;
        DestroyWindow(picker);
    }
}

static LRESULT CALLBACK dt_pin_picker_procedure(
    HWND window,
    UINT message,
    WPARAM w_parameter,
    LPARAM l_parameter
) {
    DtWindowPin *pin = dt_active_pin;

    if (pin == NULL || window != pin->picker) {
        return DefWindowProcW(window, message, w_parameter, l_parameter);
    }

    switch (message) {
        case WM_SETCURSOR:
            SetCursor(pin->cursor != NULL ? pin->cursor : LoadCursorW(NULL, IDC_CROSS));
            return TRUE;

        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
            return 0;

        case WM_LBUTTONUP: {
            POINT point;

            if (!GetCursorPos(&point)) {
                point.x = (short)LOWORD(l_parameter);
                point.y = (short)HIWORD(l_parameter);
                ClientToScreen(window, &point);
            }
            dt_pin_end_pick(pin);
            dt_pin_toggle_at(pin, point);
            return 0;
        }

        case WM_RBUTTONUP:
        case WM_CLOSE:
            dt_pin_end_pick(pin);
            return 0;

        case WM_KEYDOWN:
            if (w_parameter == VK_ESCAPE) {
                dt_pin_end_pick(pin);
            }
            return 0;

        case WM_ACTIVATE:
            /* Alt+Tab, the Windows key and similar abandon the pick. */
            if (LOWORD(w_parameter) == WA_INACTIVE) {
                PostMessageW(window, WM_CLOSE, 0, 0);
            }
            return 0;

        default:
            break;
    }

    return DefWindowProcW(window, message, w_parameter, l_parameter);
}

void dt_window_pin_begin_pick(DtWindowPin *pin) {
    int left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int height = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    if (pin == NULL || pin->picker != NULL) {
        return;
    }

    /* A nearly transparent window over every monitor catches the click. */
    pin->picker = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        DT_PIN_PICKER_CLASS,
        L"Screen Pilot - pick a window to pin",
        WS_POPUP,
        left, top, width, height,
        NULL, NULL, pin->instance, NULL
    );
    if (pin->picker == NULL) {
        MessageBeep(MB_ICONWARNING);
        return;
    }

    SetLayeredWindowAttributes(pin->picker, 0, 1, LWA_ALPHA);
    ShowWindow(pin->picker, SW_SHOW);
    SetForegroundWindow(pin->picker);
    SetFocus(pin->picker);
    if (pin->cursor != NULL) {
        SetCursor(pin->cursor);
    }
}

/* ---------------------------------------------------------------- lifetime */

static bool dt_pin_register_class(HINSTANCE instance, const wchar_t *name,
                                  WNDPROC procedure) {
    WNDCLASSEXW window_class;

    memset(&window_class, 0, sizeof(window_class));
    window_class.cbSize = sizeof(window_class);
    window_class.lpfnWndProc = procedure;
    window_class.hInstance = instance;
    window_class.lpszClassName = name;
    return RegisterClassExW(&window_class) != 0;
}

bool dt_window_pin_init(DtWindowPin *pin, HINSTANCE instance, HWND message_window) {
    if (pin == NULL || message_window == NULL) {
        return false;
    }

    memset(pin, 0, sizeof(*pin));
    pin->instance = instance;
    pin->message_window = message_window;

    if (!dt_pin_register_class(instance, DT_PIN_PICKER_CLASS, dt_pin_picker_procedure) ||
        !dt_pin_register_class(instance, DT_PIN_BADGE_CLASS, dt_pin_badge_procedure)) {
        UnregisterClassW(DT_PIN_PICKER_CLASS, instance);
        return false;
    }

    pin->cursor = dt_pin_create_cursor();
    dt_active_pin = pin;
    return true;
}

void dt_window_pin_dispose(DtWindowPin *pin) {
    if (pin == NULL) {
        return;
    }

    dt_pin_end_pick(pin);
    while (pin->count > 0) {
        size_t index = pin->count - 1;
        dt_pin_remove_at(pin, index, !pin->entries[index].was_topmost);
    }
    if (pin->cursor != NULL) {
        DestroyCursor(pin->cursor);
    }
    if (dt_active_pin == pin) {
        dt_active_pin = NULL;
    }
    UnregisterClassW(DT_PIN_BADGE_CLASS, pin->instance);
    UnregisterClassW(DT_PIN_PICKER_CLASS, pin->instance);
    memset(pin, 0, sizeof(*pin));
}

/* ---------------------------------------------------------------- menu */

/* The executable name of a window's process, or its class name. */
static void dt_pin_window_fallback_name(HWND window, wchar_t *name, DWORD capacity) {
    DWORD process_id = 0;
    HANDLE process;

    name[0] = L'\0';
    GetWindowThreadProcessId(window, &process_id);
    process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id);
    if (process != NULL) {
        wchar_t path[MAX_PATH];
        DWORD length = MAX_PATH;

        if (QueryFullProcessImageNameW(process, 0, path, &length)) {
            const wchar_t *file = wcsrchr(path, L'\\');

            wcsncpy(name, file != NULL ? file + 1 : path, capacity - 1);
            name[capacity - 1] = L'\0';
        }
        CloseHandle(process);
    }
    if (name[0] == L'\0') {
        GetClassNameW(window, name, (int)capacity);
    }
}

size_t dt_window_pin_menu_snapshot(DtWindowPin *pin,
                                   wchar_t labels[][DT_PIN_MENU_LABEL_CAPACITY],
                                   size_t max_items) {
    size_t index;
    size_t count = 0;

    if (pin == NULL || labels == NULL) {
        return 0;
    }

    for (index = 0; index < pin->count && count < max_items &&
                    count < DT_PIN_MAX_WINDOWS; ++index) {
        HWND target = pin->entries[index].target;
        wchar_t title[256];
        wchar_t fallback[MAX_PATH];

        if (!IsWindow(target)) {
            continue;
        }
        /* Reads the stored caption; does not wait on the target application. */
        if (GetWindowTextW(target, title, ARRAYSIZE(title)) <= 0) {
            title[0] = L'\0';
        }
        dt_pin_window_fallback_name(target, fallback, ARRAYSIZE(fallback));
        dt_pin_format_menu_label(title, fallback, DT_PIN_MENU_LABEL_CHARS,
                                 labels[count], DT_PIN_MENU_LABEL_CAPACITY);
        pin->menu_targets[count++] = target;
    }

    pin->menu_count = count;
    return count;
}

void dt_window_pin_unpin_menu_item(DtWindowPin *pin, size_t index) {
    size_t entry;

    if (pin == NULL || index >= pin->menu_count) {
        return;
    }

    entry = dt_pin_find_target(pin, pin->menu_targets[index]);
    if (entry < pin->count) {
        dt_pin_remove_at(pin, entry, true);
    }
}

void dt_window_pin_unpin_all(DtWindowPin *pin) {
    if (pin == NULL) {
        return;
    }

    while (pin->count > 0) {
        dt_pin_remove_at(pin, pin->count - 1, true);
    }
}

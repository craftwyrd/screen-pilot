#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwmapi.h>

#include "desktop_toggle.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "desktop_logic.h"
#include "geometry.h"

typedef struct DtMonitorRecord {
    HMONITOR handle;
    RECT rect;
    wchar_t device_name[CCHDEVICENAME];
} DtMonitorRecord;

typedef struct DtMonitorList {
    DtMonitorRecord *items;
    DtRect *geometry;
    size_t count;
    size_t capacity;
    bool allocation_failed;
    bool query_failed;
} DtMonitorList;

typedef struct DtWindowCollectContext {
    DtDesktopToggle *toggle;
    const DtMonitorList *monitors;
    size_t target_index;
    DWORD shell_process_id;
    HWND shell_window;
    DtHandleBatch candidates;
    bool allocation_failed;
} DtWindowCollectContext;

static HWND dt_event_message_window;

static bool dt_grow_monitor_list(DtMonitorList *list) {
    size_t next_capacity = list->capacity == 0 ? 4 : list->capacity * 2;
    DtMonitorRecord *next_items;

    if (next_capacity < list->capacity ||
        next_capacity > SIZE_MAX / sizeof(*list->items)) {
        return false;
    }

    next_items = realloc(list->items, next_capacity * sizeof(*list->items));
    if (next_items == NULL) {
        return false;
    }

    list->items = next_items;
    list->capacity = next_capacity;
    return true;
}

static BOOL CALLBACK dt_collect_monitor(
    HMONITOR monitor,
    HDC device_context,
    LPRECT monitor_rect,
    LPARAM parameter
) {
    DtMonitorList *list = (DtMonitorList *)parameter;
    MONITORINFOEXW info;
    DtMonitorRecord *record;

    (void)device_context;
    (void)monitor_rect;

    if (list->count == list->capacity && !dt_grow_monitor_list(list)) {
        list->allocation_failed = true;
        return FALSE;
    }

    memset(&info, 0, sizeof(info));
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, (MONITORINFO *)&info)) {
        list->query_failed = true;
        return FALSE;
    }

    record = &list->items[list->count++];
    record->handle = monitor;
    record->rect = info.rcMonitor;
    wcsncpy(record->device_name, info.szDevice, CCHDEVICENAME - 1);
    record->device_name[CCHDEVICENAME - 1] = L'\0';
    return TRUE;
}

static bool dt_get_monitors(DtMonitorList *list) {
    size_t index;

    memset(list, 0, sizeof(*list));
    if (!EnumDisplayMonitors(NULL, NULL, dt_collect_monitor, (LPARAM)list) ||
        list->allocation_failed || list->query_failed || list->count == 0) {
        free(list->items);
        memset(list, 0, sizeof(*list));
        return false;
    }

    list->geometry = malloc(list->count * sizeof(*list->geometry));
    if (list->geometry == NULL) {
        free(list->items);
        memset(list, 0, sizeof(*list));
        return false;
    }
    for (index = 0; index < list->count; ++index) {
        RECT rect = list->items[index].rect;
        list->geometry[index] = (DtRect){
            rect.left, rect.top, rect.right, rect.bottom
        };
    }
    return true;
}

static void dt_dispose_monitors(DtMonitorList *list) {
    free(list->geometry);
    free(list->items);
    memset(list, 0, sizeof(*list));
}

static size_t dt_find_monitor_index(const DtMonitorList *list, HMONITOR monitor) {
    size_t index;

    for (index = 0; index < list->count; ++index) {
        if (list->items[index].handle == monitor) {
            return index;
        }
    }
    return list->count;
}

static bool dt_get_window_bounds(HWND window, RECT *bounds) {
    HRESULT result = DwmGetWindowAttribute(
        window,
        DWMWA_EXTENDED_FRAME_BOUNDS,
        bounds,
        sizeof(*bounds)
    );

    if (FAILED(result)) {
        return GetWindowRect(window, bounds) != FALSE;
    }
    return true;
}

static bool dt_is_shell_infrastructure(
    HWND window,
    HWND shell_window,
    DWORD shell_process_id,
    DWORD window_process_id
) {
    wchar_t class_name[64];

    if (window == shell_window) {
        return true;
    }
    if (shell_process_id == 0 || window_process_id != shell_process_id) {
        return false;
    }
    if (GetClassNameW(window, class_name, 64) == 0) {
        return false;
    }

    return wcscmp(class_name, L"Progman") == 0 ||
           wcscmp(class_name, L"WorkerW") == 0 ||
           wcscmp(class_name, L"Shell_TrayWnd") == 0 ||
           wcscmp(class_name, L"Shell_SecondaryTrayWnd") == 0;
}

static bool dt_window_belongs_to_target(
    HWND window,
    const DtMonitorList *monitors,
    size_t target_index,
    RECT *bounds_out
) {
    DtRect window_rect;
    size_t chosen;

    if (!dt_get_window_bounds(window, bounds_out)) {
        return false;
    }

    window_rect = (DtRect){
        bounds_out->left,
        bounds_out->top,
        bounds_out->right,
        bounds_out->bottom
    };
    chosen = dt_choose_monitor(window_rect, monitors->geometry, monitors->count);
    return chosen == target_index;
}

static BOOL CALLBACK dt_collect_window(HWND window, LPARAM parameter) {
    DtWindowCollectContext *context = (DtWindowCollectContext *)parameter;
    DWORD window_process_id = 0;
    DWORD cloaked = 0;
    LONG_PTR extended_style;
    RECT bounds;
    DtWindowTraits traits = {0};

    GetWindowThreadProcessId(window, &window_process_id);
    extended_style = GetWindowLongPtrW(window, GWL_EXSTYLE);

    traits.visible = IsWindowVisible(window) != FALSE;
    traits.minimized = IsIconic(window) != FALSE;
    traits.cloaked = SUCCEEDED(DwmGetWindowAttribute(
        window, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0;
    traits.own_process = window_process_id == context->toggle->process_id;
    traits.shell_window = dt_is_shell_infrastructure(
        window,
        context->shell_window,
        context->shell_process_id,
        window_process_id
    );
    traits.tool_window = (extended_style & WS_EX_TOOLWINDOW) != 0;
    traits.app_window = (extended_style & WS_EX_APPWINDOW) != 0;

    if (!dt_get_window_bounds(window, &bounds)) {
        return TRUE;
    }
    traits.has_nonempty_rect = bounds.right > bounds.left && bounds.bottom > bounds.top;

    if (!dt_window_is_eligible(traits) ||
        !dt_window_belongs_to_target(window, context->monitors,
                                     context->target_index, &bounds)) {
        return TRUE;
    }

    if (!dt_batch_push(&context->candidates, (uintptr_t)window)) {
        context->allocation_failed = true;
        return FALSE;
    }

    return TRUE;
}

static bool dt_keep_existing_minimized(uintptr_t handle, void *context) {
    HWND window = (HWND)handle;
    (void)context;
    return IsWindow(window) && IsIconic(window);
}

static void CALLBACK dt_minimize_end_event(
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
    (void)child_id;
    (void)event_thread;
    (void)event_time;

    if (window != NULL && object_id == OBJID_WINDOW && dt_event_message_window != NULL) {
        PostMessageW(dt_event_message_window, DT_MESSAGE_WINDOW_RESTORED,
                     (WPARAM)window, 0);
    }
}

bool dt_desktop_toggle_init(DtDesktopToggle *toggle, HWND message_window) {
    if (toggle == NULL || message_window == NULL) {
        return false;
    }

    memset(toggle, 0, sizeof(*toggle));
    toggle->message_window = message_window;
    toggle->process_id = GetCurrentProcessId();
    dt_event_message_window = message_window;
    toggle->minimize_end_hook = SetWinEventHook(
        EVENT_SYSTEM_MINIMIZEEND,
        EVENT_SYSTEM_MINIMIZEEND,
        NULL,
        dt_minimize_end_event,
        0,
        0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS
    );
    if (toggle->minimize_end_hook == NULL) {
        dt_event_message_window = NULL;
        memset(toggle, 0, sizeof(*toggle));
        return false;
    }

    return true;
}

void dt_desktop_toggle_dispose(DtDesktopToggle *toggle) {
    if (toggle == NULL) {
        return;
    }

    if (toggle->minimize_end_hook != NULL) {
        UnhookWinEvent(toggle->minimize_end_hook);
    }
    if (dt_event_message_window == toggle->message_window) {
        dt_event_message_window = NULL;
    }
    dt_monitor_store_dispose(&toggle->monitors);
    memset(toggle, 0, sizeof(*toggle));
}

static void dt_restore_batch(DtDesktopToggle *toggle, DtMonitorState *state) {
    size_t index;
    HWND frontmost = state->batch.count == 0 ? NULL : (HWND)state->batch.items[0];

    for (index = 0; index < state->batch.count; ++index) {
        HWND window = (HWND)dt_batch_reverse_item(&state->batch, index);
        if (IsWindow(window)) {
            ShowWindowAsync(window, SW_RESTORE);
        }
    }
    if (IsWindow(frontmost)) {
        SetForegroundWindow(frontmost);
    }
    SetTimer(toggle->message_window, DT_DESKTOP_PRUNE_TIMER_ID, 500, NULL);
}

static void dt_prune_ready_state(DtMonitorState *state) {
    if (state->toggle_state.phase != DT_TOGGLE_PHASE_READY) {
        return;
    }

    dt_batch_prune(&state->batch, dt_keep_existing_minimized, NULL);
    if (state->batch.count == 0) {
        dt_toggle_cancel(&state->toggle_state);
    }
}

static bool dt_batch_contains(const DtHandleBatch *batch, uintptr_t handle) {
    size_t index;

    if (batch == NULL || handle == 0) {
        return false;
    }
    for (index = 0; index < batch->count; ++index) {
        if (batch->items[index] == handle) {
            return true;
        }
    }
    return false;
}

void dt_desktop_toggle_settle(DtDesktopToggle *toggle) {
    size_t index;

    if (toggle == NULL) {
        return;
    }

    for (index = 0; index < toggle->monitors.count; ++index) {
        DtMonitorState *state = &toggle->monitors.items[index];

        if (state->toggle_state.phase == DT_TOGGLE_PHASE_MINIMIZING) {
            DtToggleAction action = dt_toggle_minimize_settled(
                &state->toggle_state, state->batch.count
            );
            if (action == DT_TOGGLE_ACTION_RESTORE) {
                dt_restore_batch(toggle, state);
            }
        } else if (state->toggle_state.phase == DT_TOGGLE_PHASE_RESTORING) {
            dt_batch_prune(&state->batch, dt_keep_existing_minimized, NULL);
            dt_toggle_restore_settled(&state->toggle_state, state->batch.count);
        } else {
            dt_prune_ready_state(state);
        }
    }
}

void dt_desktop_toggle_forget_window(DtDesktopToggle *toggle, HWND window) {
    if (toggle != NULL && window != NULL) {
        dt_monitor_store_remove_handle(&toggle->monitors, (uintptr_t)window);
    }
}

bool dt_desktop_toggle_at_cursor(DtDesktopToggle *toggle) {
    POINT cursor;
    HMONITOR target_monitor;
    DtMonitorList monitors;
    size_t target_index;
    DtMonitorState *state;
    DtHandleBatch *batch;
    size_t index;
    HWND shell_window;
    DWORD shell_process_id = 0;
    DtWindowCollectContext collect_context;
    DtToggleAction action;
    BOOL enumeration_result;
    bool was_minimizing;
    size_t candidate_count;

    if (toggle == NULL || !GetCursorPos(&cursor)) {
        return false;
    }
    target_monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    if (target_monitor == NULL || !dt_get_monitors(&monitors)) {
        return false;
    }
    target_index = dt_find_monitor_index(&monitors, target_monitor);
    if (target_index == monitors.count) {
        dt_dispose_monitors(&monitors);
        return false;
    }

    state = dt_monitor_store_get_state(
        &toggle->monitors,
        monitors.items[target_index].device_name,
        true
    );
    if (state == NULL) {
        dt_dispose_monitors(&monitors);
        return false;
    }
    dt_prune_ready_state(state);
    batch = &state->batch;

    shell_window = GetShellWindow();
    if (shell_window != NULL) {
        GetWindowThreadProcessId(shell_window, &shell_process_id);
    }
    memset(&collect_context, 0, sizeof(collect_context));
    collect_context.toggle = toggle;
    collect_context.monitors = &monitors;
    collect_context.target_index = target_index;
    collect_context.shell_process_id = shell_process_id;
    collect_context.shell_window = shell_window;

    enumeration_result = EnumWindows(dt_collect_window, (LPARAM)&collect_context);
    if (!enumeration_result || collect_context.allocation_failed) {
        dt_batch_dispose(&collect_context.candidates);
        dt_dispose_monitors(&monitors);
        return false;
    }

    was_minimizing = state->toggle_state.phase == DT_TOGGLE_PHASE_MINIMIZING;
    candidate_count = collect_context.candidates.count;
    action = dt_toggle_request_for_windows(
        &state->toggle_state,
        collect_context.candidates.count,
        batch->count
    );

    if (action == DT_TOGGLE_ACTION_NONE) {
        dt_batch_dispose(&collect_context.candidates);
        dt_dispose_monitors(&monitors);
        return true;
    }

    if (action == DT_TOGGLE_ACTION_RESTORE) {
        dt_batch_dispose(&collect_context.candidates);
        dt_restore_batch(toggle, state);
        dt_dispose_monitors(&monitors);
        return true;
    }

    if (!was_minimizing) {
        dt_batch_dispose(batch);
        *batch = collect_context.candidates;
        for (index = 0; index < candidate_count; ++index) {
            ShowWindowAsync((HWND)batch->items[index], SW_MINIMIZE);
        }
    } else {
        DtHandleBatch candidates = collect_context.candidates;
        for (index = 0; index < candidates.count; ++index) {
            uintptr_t handle = candidates.items[index];
            if (!dt_batch_contains(batch, handle) && !dt_batch_push(batch, handle)) {
                dt_batch_dispose(&candidates);
                dt_dispose_monitors(&monitors);
                return false;
            }
        }
        for (index = 0; index < candidates.count; ++index) {
            ShowWindowAsync((HWND)candidates.items[index], SW_MINIMIZE);
        }
        dt_batch_dispose(&candidates);
    }
    if (batch->count == 0) {
        dt_toggle_minimize_settled(&state->toggle_state, 0);
    } else {
        SetTimer(toggle->message_window, DT_DESKTOP_PRUNE_TIMER_ID, 500, NULL);
    }

    dt_dispose_monitors(&monitors);
    return true;
}

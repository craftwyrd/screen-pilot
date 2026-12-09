#ifndef SCREEN_PILOT_WINDOW_PIN_H
#define SCREEN_PILOT_WINDOW_PIN_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdbool.h>
#include <stddef.h>

#include "pin_logic.h"

#define DT_PIN_TIMER_ID 42
#define DT_PIN_MENU_LABEL_CAPACITY 128

typedef struct DtPinEntry {
    HWND target;
    HWND badge;
    HWINEVENTHOOK hook;
    int badge_size;
    /* The window was already topmost before it was pinned. */
    bool was_topmost;
    /* The window has been seen topmost since it was pinned. */
    bool confirmed;
    DWORD pinned_at;
    DWORD last_reassert;
} DtPinEntry;

typedef struct DtWindowPin {
    HINSTANCE instance;
    HWND message_window;
    HWND picker;
    HCURSOR cursor;
    HWINEVENTHOOK foreground_hook;
    DtPinEntry entries[DT_PIN_MAX_WINDOWS];
    size_t count;
    bool timer_running;
    /* The windows listed by the last dt_window_pin_menu_snapshot call. */
    HWND menu_targets[DT_PIN_MAX_WINDOWS];
    size_t menu_count;
} DtWindowPin;

bool dt_window_pin_init(DtWindowPin *pin, HINSTANCE instance, HWND message_window);

/* Removes every badge and unpins the windows that Screen Pilot pinned. */
void dt_window_pin_dispose(DtWindowPin *pin);

/*
 * Turns the cursor into a pin until the next click: left-clicking a window
 * pins it, or unpins it when it is already pinned. Right-click or Esc cancels.
 */
void dt_window_pin_begin_pick(DtWindowPin *pin);

/*
 * Writes a menu label for each pinned window, at most max_items, and
 * remembers the windows so a later menu choice can name one by its index.
 * Returns the number of labels written.
 */
size_t dt_window_pin_menu_snapshot(DtWindowPin *pin,
                                   wchar_t labels[][DT_PIN_MENU_LABEL_CAPACITY],
                                   size_t max_items);

/* Unpins the window at index in the last menu snapshot, if still pinned. */
void dt_window_pin_unpin_menu_item(DtWindowPin *pin, size_t index);

/* Unpins every window Screen Pilot pinned. */
void dt_window_pin_unpin_all(DtWindowPin *pin);

#endif

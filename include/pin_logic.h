#ifndef SCREEN_PILOT_PIN_LOGIC_H
#define SCREEN_PILOT_PIN_LOGIC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "geometry.h"

#define DT_PIN_MAX_WINDOWS 32

/* Shortest gap between two attempts to put a window back on top. */
#define DT_PIN_REASSERT_INTERVAL_MS 50u

/*
 * How long a newly pinned window may take to become topmost. Explorer, for
 * one, ignores the first request while it is being activated.
 */
#define DT_PIN_CONFIRM_TIMEOUT_MS 2000u

/* Characters of a window title shown in the pinned-windows menu. */
#define DT_PIN_MENU_LABEL_CHARS 48u

typedef enum DtPinAction {
    DT_PIN_ACTION_KEEP,
    DT_PIN_ACTION_REASSERT,
    DT_PIN_ACTION_GIVE_UP
} DtPinAction;

/*
 * Places a square pin badge of the given size over the top-left corner of a
 * window, sticking out of the corner by a third of its size, and keeps it
 * inside the monitor so badges of maximized windows stay visible.
 */
void dt_pin_badge_position(DtRect window, DtRect monitor, long size,
                           long *x, long *y);

/*
 * Decides what to do with a pinned window. A window that loses its topmost
 * state, usually because the application reset it, is put back on top; a
 * window that never became topmost after being pinned is given up. Times are
 * millisecond tick counts and may wrap around.
 */
DtPinAction dt_pin_decide(bool topmost, bool confirmed, uint32_t now,
                          uint32_t pinned_at, uint32_t last_reassert);

/* False for the zero-size or 1x1 helper windows some applications own. */
bool dt_pin_rect_is_usable(DtRect rect);

/*
 * Writes a window title as a menu item label: surrounding whitespace removed,
 * '&' doubled so it is not taken as a mnemonic, and titles longer than
 * max_chars shortened with an ellipsis. An empty title uses fallback.
 */
void dt_pin_format_menu_label(const wchar_t *title, const wchar_t *fallback,
                              size_t max_chars, wchar_t *label, size_t capacity);

#endif

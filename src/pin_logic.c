#include "pin_logic.h"

#include <wchar.h>
#include <wctype.h>

static long dt_clamp_long(long value, long minimum, long maximum) {
    if (maximum < minimum) {
        return minimum;
    }
    if (value < minimum) {
        return minimum;
    }
    if (value > maximum) {
        return maximum;
    }
    return value;
}

void dt_pin_badge_position(DtRect window, DtRect monitor, long size,
                           long *x, long *y) {
    long overhang = size / 3;

    if (x == NULL || y == NULL) {
        return;
    }

    *x = dt_clamp_long(window.left - overhang, monitor.left, monitor.right - size);
    *y = dt_clamp_long(window.top - overhang, monitor.top, monitor.bottom - size);
}

DtPinAction dt_pin_decide(bool topmost, bool confirmed, uint32_t now,
                          uint32_t pinned_at, uint32_t last_reassert) {
    if (topmost) {
        return DT_PIN_ACTION_KEEP;
    }
    if (!confirmed && (uint32_t)(now - pinned_at) >= DT_PIN_CONFIRM_TIMEOUT_MS) {
        return DT_PIN_ACTION_GIVE_UP;
    }
    if ((uint32_t)(now - last_reassert) < DT_PIN_REASSERT_INTERVAL_MS) {
        return DT_PIN_ACTION_KEEP;
    }
    return DT_PIN_ACTION_REASSERT;
}

bool dt_pin_rect_is_usable(DtRect rect) {
    return rect.right - rect.left > 2 && rect.bottom - rect.top > 2;
}

void dt_pin_format_menu_label(const wchar_t *title, const wchar_t *fallback,
                              size_t max_chars, wchar_t *label, size_t capacity) {
    const wchar_t *start;
    const wchar_t *end;
    size_t length;
    size_t index;
    size_t written = 0;
    bool shortened;

    if (label == NULL || capacity == 0) {
        return;
    }
    label[0] = L'\0';

    start = title != NULL ? title : L"";
    while (*start != L'\0' && iswspace((wint_t)*start)) {
        ++start;
    }
    end = start + wcslen(start);
    while (end > start && iswspace((wint_t)end[-1])) {
        --end;
    }
    if (end == start) {
        start = fallback != NULL ? fallback : L"";
        end = start + wcslen(start);
    }

    length = (size_t)(end - start);
    shortened = max_chars > 0 && length > max_chars;
    if (shortened) {
        length = max_chars - 1;
    }

    for (index = 0; index < length; ++index) {
        size_t needed = start[index] == L'&' ? 2 : 1;

        if (written + needed + (shortened ? 1 : 0) >= capacity) {
            break;
        }
        label[written++] = start[index];
        if (start[index] == L'&') {
            label[written++] = L'&';
        }
    }
    if (shortened && written + 1 < capacity) {
        label[written++] = L'…';
    }
    label[written] = L'\0';
}

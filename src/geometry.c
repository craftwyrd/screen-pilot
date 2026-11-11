#include "geometry.h"

#include <stdbool.h>

static long dt_max_long(long first, long second) {
    return first > second ? first : second;
}

static long dt_min_long(long first, long second) {
    return first < second ? first : second;
}

static bool dt_rect_contains_point(DtRect rect, int64_t x, int64_t y) {
    return x >= rect.left && x < rect.right &&
           y >= rect.top && y < rect.bottom;
}

uint64_t dt_rect_area(DtRect rect) {
    if (rect.right <= rect.left || rect.bottom <= rect.top) {
        return 0;
    }

    return (uint64_t)((int64_t)rect.right - rect.left) *
           (uint64_t)((int64_t)rect.bottom - rect.top);
}

uint64_t dt_intersection_area(DtRect first, DtRect second) {
    DtRect intersection = {
        dt_max_long(first.left, second.left),
        dt_max_long(first.top, second.top),
        dt_min_long(first.right, second.right),
        dt_min_long(first.bottom, second.bottom)
    };

    return dt_rect_area(intersection);
}

size_t dt_choose_monitor(DtRect window_rect, const DtRect *monitor_rects, size_t monitor_count) {
    uint64_t largest_area = 0;
    size_t first_largest = monitor_count;
    int64_t center_x = ((int64_t)window_rect.left + window_rect.right) / 2;
    int64_t center_y = ((int64_t)window_rect.top + window_rect.bottom) / 2;
    size_t index;

    for (index = 0; index < monitor_count; ++index) {
        uint64_t area = dt_intersection_area(window_rect, monitor_rects[index]);

        if (area > largest_area) {
            largest_area = area;
            first_largest = index;
        }
    }

    if (largest_area == 0) {
        return monitor_count;
    }

    for (index = 0; index < monitor_count; ++index) {
        if (dt_intersection_area(window_rect, monitor_rects[index]) == largest_area &&
            dt_rect_contains_point(monitor_rects[index], center_x, center_y)) {
            return index;
        }
    }

    return first_largest;
}

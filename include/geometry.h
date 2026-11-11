#ifndef CURRENT_MONITOR_DESKTOP_GEOMETRY_H
#define CURRENT_MONITOR_DESKTOP_GEOMETRY_H

#include <stddef.h>
#include <stdint.h>

typedef struct DtRect {
    long left;
    long top;
    long right;
    long bottom;
} DtRect;

uint64_t dt_rect_area(DtRect rect);
uint64_t dt_intersection_area(DtRect first, DtRect second);
size_t dt_choose_monitor(DtRect window_rect, const DtRect *monitor_rects, size_t monitor_count);

#endif

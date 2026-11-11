#ifndef CURRENT_MONITOR_DESKTOP_DESKTOP_LOGIC_H
#define CURRENT_MONITOR_DESKTOP_DESKTOP_LOGIC_H

#include <stdbool.h>

typedef struct DtWindowTraits {
    bool visible;
    bool minimized;
    bool cloaked;
    bool own_process;
    bool shell_window;
    bool tool_window;
    bool app_window;
    bool has_nonempty_rect;
} DtWindowTraits;

bool dt_window_is_eligible(DtWindowTraits traits);

#endif

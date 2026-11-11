#include "desktop_logic.h"

bool dt_window_is_eligible(DtWindowTraits traits) {
    if (!traits.visible || traits.minimized || traits.cloaked ||
        traits.own_process || traits.shell_window || !traits.has_nonempty_rect) {
        return false;
    }

    return !traits.tool_window || traits.app_window;
}

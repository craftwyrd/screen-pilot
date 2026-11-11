#ifndef CURRENT_MONITOR_DESKTOP_TOGGLE_STATE_H
#define CURRENT_MONITOR_DESKTOP_TOGGLE_STATE_H

#include <stdbool.h>
#include <stddef.h>

typedef enum DtTogglePhase {
    DT_TOGGLE_PHASE_IDLE = 0,
    DT_TOGGLE_PHASE_MINIMIZING,
    DT_TOGGLE_PHASE_READY,
    DT_TOGGLE_PHASE_RESTORING
} DtTogglePhase;

typedef enum DtToggleAction {
    DT_TOGGLE_ACTION_NONE = 0,
    DT_TOGGLE_ACTION_MINIMIZE,
    DT_TOGGLE_ACTION_RESTORE
} DtToggleAction;

typedef struct DtToggleState {
    DtTogglePhase phase;
    bool restore_requested;
} DtToggleState;

DtToggleAction dt_toggle_request(DtToggleState *state);
DtToggleAction dt_toggle_request_for_windows(
    DtToggleState *state,
    size_t visible_window_count,
    size_t pending_batch_count
);
DtToggleAction dt_toggle_minimize_settled(DtToggleState *state, size_t pending_count);
void dt_toggle_restore_settled(DtToggleState *state, size_t pending_count);
void dt_toggle_cancel(DtToggleState *state);

#endif

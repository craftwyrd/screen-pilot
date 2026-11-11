#include "toggle_state.h"

DtToggleAction dt_toggle_request(DtToggleState *state) {
    if (state == NULL) {
        return DT_TOGGLE_ACTION_NONE;
    }

    switch (state->phase) {
        case DT_TOGGLE_PHASE_IDLE:
            state->phase = DT_TOGGLE_PHASE_MINIMIZING;
            state->restore_requested = false;
            return DT_TOGGLE_ACTION_MINIMIZE;

        case DT_TOGGLE_PHASE_MINIMIZING:
            state->restore_requested = true;
            return DT_TOGGLE_ACTION_NONE;

        case DT_TOGGLE_PHASE_READY:
            state->phase = DT_TOGGLE_PHASE_RESTORING;
            return DT_TOGGLE_ACTION_RESTORE;

        case DT_TOGGLE_PHASE_RESTORING:
            return DT_TOGGLE_ACTION_NONE;
    }

    return DT_TOGGLE_ACTION_NONE;
}

DtToggleAction dt_toggle_request_for_windows(
    DtToggleState *state,
    size_t visible_window_count,
    size_t pending_batch_count
) {
    if (state == NULL) {
        return DT_TOGGLE_ACTION_NONE;
    }

    switch (state->phase) {
        case DT_TOGGLE_PHASE_IDLE:
            if (visible_window_count == 0) {
                return DT_TOGGLE_ACTION_NONE;
            }
            state->phase = DT_TOGGLE_PHASE_MINIMIZING;
            state->restore_requested = false;
            return DT_TOGGLE_ACTION_MINIMIZE;

        case DT_TOGGLE_PHASE_MINIMIZING:
            if (visible_window_count == 0) {
                state->restore_requested = true;
                return DT_TOGGLE_ACTION_NONE;
            }
            state->restore_requested = false;
            return DT_TOGGLE_ACTION_MINIMIZE;

        case DT_TOGGLE_PHASE_READY:
            if (visible_window_count != 0) {
                state->phase = DT_TOGGLE_PHASE_MINIMIZING;
                state->restore_requested = false;
                return DT_TOGGLE_ACTION_MINIMIZE;
            }
            if (pending_batch_count != 0) {
                state->phase = DT_TOGGLE_PHASE_RESTORING;
                state->restore_requested = false;
                return DT_TOGGLE_ACTION_RESTORE;
            }
            state->phase = DT_TOGGLE_PHASE_IDLE;
            return DT_TOGGLE_ACTION_NONE;

        case DT_TOGGLE_PHASE_RESTORING:
            return DT_TOGGLE_ACTION_NONE;
    }

    return DT_TOGGLE_ACTION_NONE;
}

DtToggleAction dt_toggle_minimize_settled(DtToggleState *state, size_t pending_count) {
    if (state == NULL || state->phase != DT_TOGGLE_PHASE_MINIMIZING) {
        return DT_TOGGLE_ACTION_NONE;
    }

    if (pending_count == 0) {
        state->phase = DT_TOGGLE_PHASE_IDLE;
        state->restore_requested = false;
        return DT_TOGGLE_ACTION_NONE;
    }

    if (state->restore_requested) {
        state->phase = DT_TOGGLE_PHASE_RESTORING;
        state->restore_requested = false;
        return DT_TOGGLE_ACTION_RESTORE;
    }

    state->phase = DT_TOGGLE_PHASE_READY;
    return DT_TOGGLE_ACTION_NONE;
}

void dt_toggle_restore_settled(DtToggleState *state, size_t pending_count) {
    if (state == NULL || state->phase != DT_TOGGLE_PHASE_RESTORING) {
        return;
    }

    state->phase = pending_count == 0 ? DT_TOGGLE_PHASE_IDLE : DT_TOGGLE_PHASE_READY;
    state->restore_requested = false;
}

void dt_toggle_cancel(DtToggleState *state) {
    if (state != NULL) {
        state->phase = DT_TOGGLE_PHASE_IDLE;
        state->restore_requested = false;
    }
}

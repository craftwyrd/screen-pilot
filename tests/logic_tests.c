#include "autostart.h"
#include "batch.h"
#include "desktop_logic.h"
#include "geometry.h"
#include "toggle_state.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>

static int failures = 0;

#define EXPECT_U64(name, expected, actual)                                      \
    do {                                                                        \
        uint64_t value = (actual);                                              \
        if (value != (uint64_t)(expected)) {                                    \
            fprintf(stderr, "%s: expected %" PRIu64 ", got %" PRIu64 "\n",   \
                    (name), (uint64_t)(expected), value);                       \
            failures++;                                                        \
        }                                                                       \
    } while (0)

#define EXPECT_SIZE(name, expected, actual)                                     \
    do {                                                                        \
        size_t value = (actual);                                                \
        if (value != (size_t)(expected)) {                                      \
            fprintf(stderr, "%s: expected %zu, got %zu\n",                    \
                    (name), (size_t)(expected), value);                         \
            failures++;                                                        \
        }                                                                       \
    } while (0)

#define EXPECT_TRUE(name, actual)                                               \
    do {                                                                        \
        if (!(actual)) {                                                        \
            fprintf(stderr, "%s: expected true\n", (name));                  \
            failures++;                                                        \
        }                                                                       \
    } while (0)

#define EXPECT_FALSE(name, actual)                                              \
    do {                                                                        \
        if ((actual)) {                                                         \
            fprintf(stderr, "%s: expected false\n", (name));                 \
            failures++;                                                        \
        }                                                                       \
    } while (0)

static void test_rectangle_area(void) {
    EXPECT_U64("normal rectangle", 200, dt_rect_area((DtRect){0, 0, 10, 20}));
    EXPECT_U64("empty rectangle", 0, dt_rect_area((DtRect){10, 5, 10, 20}));
    EXPECT_U64("inverted rectangle", 0, dt_rect_area((DtRect){10, 20, 0, 0}));
}

static void test_intersection_area(void) {
    EXPECT_U64("partial intersection", 25,
               dt_intersection_area((DtRect){0, 0, 10, 10},
                                    (DtRect){5, 5, 15, 15}));
    EXPECT_U64("touching edges", 0,
               dt_intersection_area((DtRect){0, 0, 10, 10},
                                    (DtRect){10, 0, 20, 10}));
}

static void test_monitor_with_largest_visible_area_wins(void) {
    const DtRect monitors[] = {
        {0, 0, 100, 100},
        {100, 0, 200, 100}
    };

    EXPECT_SIZE("largest overlap", 1,
                dt_choose_monitor((DtRect){80, 10, 180, 90}, monitors, 2));
}

static void test_tie_uses_window_center(void) {
    const DtRect monitors[] = {
        {0, 0, 100, 100},
        {100, 0, 200, 100}
    };

    EXPECT_SIZE("center on right monitor", 1,
                dt_choose_monitor((DtRect){50, 0, 150, 100}, monitors, 2));
}

static void test_no_monitor_returns_count(void) {
    const DtRect monitor = {0, 0, 100, 100};

    EXPECT_SIZE("no overlap", 1,
                dt_choose_monitor((DtRect){200, 200, 210, 210}, &monitor, 1));
    EXPECT_SIZE("empty monitor list", 0,
                dt_choose_monitor((DtRect){0, 0, 10, 10}, NULL, 0));
}

typedef struct FakeWindowStatus {
    uintptr_t handle;
    bool exists;
    bool minimized;
} FakeWindowStatus;

typedef struct FakeWindowTable {
    const FakeWindowStatus *items;
    size_t count;
} FakeWindowTable;

static bool keep_existing_minimized(uintptr_t handle, void *context) {
    const FakeWindowTable *table = context;
    size_t index;

    for (index = 0; index < table->count; ++index) {
        if (table->items[index].handle == handle) {
            return table->items[index].exists && table->items[index].minimized;
        }
    }

    return false;
}

static void test_monitor_batches_are_independent(void) {
    DtMonitorStore store = {0};
    DtHandleBatch *left = dt_monitor_store_get(&store, L"DISPLAY1", true);
    DtHandleBatch *right = dt_monitor_store_get(&store, L"DISPLAY2", true);

    EXPECT_TRUE("left monitor state created", left != NULL);
    EXPECT_TRUE("right monitor state created", right != NULL);
    EXPECT_TRUE("left handle added", dt_batch_push(left, 101));
    EXPECT_TRUE("right handle added", dt_batch_push(right, 202));
    EXPECT_SIZE("left batch count", 1,
                dt_monitor_store_get(&store, L"DISPLAY1", false)->count);
    EXPECT_SIZE("right batch count", 1,
                dt_monitor_store_get(&store, L"DISPLAY2", false)->count);
    EXPECT_SIZE("missing monitor not created", 0,
                dt_monitor_store_get(&store, L"DISPLAY3", false) != NULL);

    dt_monitor_store_dispose(&store);
}

static void test_batch_prunes_closed_and_manually_restored_windows(void) {
    DtHandleBatch batch = {0};
    const FakeWindowStatus statuses[] = {
        {101, true, true},
        {202, false, true},
        {303, true, false}
    };
    const FakeWindowTable table = {statuses, 3};

    dt_batch_push(&batch, 101);
    dt_batch_push(&batch, 202);
    dt_batch_push(&batch, 303);
    dt_batch_prune(&batch, keep_existing_minimized, (void *)&table);

    EXPECT_SIZE("only pending minimized window remains", 1, batch.count);
    EXPECT_SIZE("remaining handle", 101, batch.items[0]);
    dt_batch_dispose(&batch);
}

static void test_restore_order_is_back_to_front(void) {
    DtHandleBatch batch = {0};

    dt_batch_push(&batch, 11);
    dt_batch_push(&batch, 22);
    dt_batch_push(&batch, 33);

    EXPECT_SIZE("restore first", 33, dt_batch_reverse_item(&batch, 0));
    EXPECT_SIZE("restore second", 22, dt_batch_reverse_item(&batch, 1));
    EXPECT_SIZE("restore frontmost last", 11, dt_batch_reverse_item(&batch, 2));
    EXPECT_SIZE("restore out of range", 0, dt_batch_reverse_item(&batch, 3));
    dt_batch_dispose(&batch);
}

static void test_failed_restore_stays_pending(void) {
    DtHandleBatch batch = {0};
    const FakeWindowStatus statuses[] = {
        {11, true, false},
        {22, true, true}
    };
    const FakeWindowTable table = {statuses, 2};

    dt_batch_push(&batch, 11);
    dt_batch_push(&batch, 22);
    dt_batch_prune(&batch, keep_existing_minimized, (void *)&table);

    EXPECT_SIZE("failed restore retained", 1, batch.count);
    EXPECT_SIZE("failed restore handle", 22, batch.items[0]);
    dt_batch_dispose(&batch);
}

static DtWindowTraits eligible_window(void) {
    DtWindowTraits traits = {0};
    traits.visible = true;
    traits.has_nonempty_rect = true;
    return traits;
}

static void test_window_eligibility_rules(void) {
    DtWindowTraits traits = eligible_window();

    EXPECT_TRUE("ordinary visible window", dt_window_is_eligible(traits));

    traits.minimized = true;
    EXPECT_FALSE("already minimized", dt_window_is_eligible(traits));
    traits = eligible_window();
    traits.cloaked = true;
    EXPECT_FALSE("cloaked", dt_window_is_eligible(traits));
    traits = eligible_window();
    traits.own_process = true;
    EXPECT_FALSE("own process", dt_window_is_eligible(traits));
    traits = eligible_window();
    traits.shell_window = true;
    EXPECT_FALSE("shell infrastructure", dt_window_is_eligible(traits));
    traits = eligible_window();
    traits.tool_window = true;
    EXPECT_FALSE("tool window", dt_window_is_eligible(traits));
    traits.app_window = true;
    EXPECT_TRUE("tool app window", dt_window_is_eligible(traits));
    traits = eligible_window();
    traits.visible = false;
    EXPECT_FALSE("hidden window", dt_window_is_eligible(traits));
}

static void test_startup_command_is_quoted(void) {
    wchar_t command[260];

    EXPECT_TRUE("quote startup path",
                dt_autostart_make_command(L"C:\\Program Files\\Desktop Tool\\tool.exe",
                                          command, 260));
    EXPECT_TRUE("quoted command content",
                wcscmp(command, L"\"C:\\Program Files\\Desktop Tool\\tool.exe\"") == 0);
}

static void test_startup_command_matches_normalized_path(void) {
    EXPECT_TRUE("quoted path matches case-insensitively",
                dt_autostart_command_matches(
                    L"  \"C:\\Tools\\Current Monitor Desktop.exe\"  ",
                    L"c:\\tools\\CURRENT MONITOR DESKTOP.exe"));
    EXPECT_FALSE("different executable does not match",
                 dt_autostart_command_matches(
                    L"\"C:\\Tools\\other.exe\"",
                    L"C:\\Tools\\current.exe"));
    EXPECT_FALSE("arguments are not accepted",
                 dt_autostart_command_matches(
                    L"\"C:\\Tools\\current.exe\" --unexpected",
                    L"C:\\Tools\\current.exe"));
}

static void test_second_toggle_during_minimize_queues_restore(void) {
    DtToggleState state = {0};

    EXPECT_SIZE("idle starts minimize", DT_TOGGLE_ACTION_MINIMIZE,
                dt_toggle_request(&state));
    EXPECT_SIZE("state is minimizing", DT_TOGGLE_PHASE_MINIMIZING, state.phase);
    EXPECT_SIZE("rapid second press is deferred", DT_TOGGLE_ACTION_NONE,
                dt_toggle_request(&state));
    EXPECT_TRUE("restore was queued", state.restore_requested);
    EXPECT_SIZE("settled minimize requests restore", DT_TOGGLE_ACTION_RESTORE,
                dt_toggle_minimize_settled(&state, 2));
    EXPECT_SIZE("state is restoring", DT_TOGGLE_PHASE_RESTORING, state.phase);
}

static void test_settled_batches_toggle_normally(void) {
    DtToggleState state = {0};

    dt_toggle_request(&state);
    EXPECT_SIZE("minimized batch becomes ready", DT_TOGGLE_ACTION_NONE,
                dt_toggle_minimize_settled(&state, 2));
    EXPECT_SIZE("ready phase", DT_TOGGLE_PHASE_READY, state.phase);
    EXPECT_SIZE("ready batch requests restore", DT_TOGGLE_ACTION_RESTORE,
                dt_toggle_request(&state));
    EXPECT_SIZE("restoring phase", DT_TOGGLE_PHASE_RESTORING, state.phase);
    dt_toggle_restore_settled(&state, 0);
    EXPECT_SIZE("idle after restore", DT_TOGGLE_PHASE_IDLE, state.phase);
}

static void test_failed_restore_returns_to_ready(void) {
    DtToggleState state = {DT_TOGGLE_PHASE_READY, false};

    dt_toggle_request(&state);
    dt_toggle_restore_settled(&state, 1);
    EXPECT_SIZE("failed restore can be retried", DT_TOGGLE_PHASE_READY, state.phase);
}

static void test_cancelled_minimize_returns_idle(void) {
    DtToggleState state = {0};

    dt_toggle_request(&state);
    dt_toggle_cancel(&state);
    EXPECT_SIZE("cancelled operation is idle", DT_TOGGLE_PHASE_IDLE, state.phase);
    EXPECT_FALSE("cancel clears queued restore", state.restore_requested);
}

static void test_visible_windows_take_priority_over_restore_batch(void) {
    DtToggleState state = {DT_TOGGLE_PHASE_READY, false};

    EXPECT_SIZE("visible window starts a new minimize cycle",
                DT_TOGGLE_ACTION_MINIMIZE,
                dt_toggle_request_for_windows(&state, 1, 2));
    EXPECT_SIZE("new cycle enters minimizing phase",
                DT_TOGGLE_PHASE_MINIMIZING,
                state.phase);
    EXPECT_FALSE("new cycle does not queue restore",
                 state.restore_requested);
}

static void test_empty_desktop_restores_previous_batch(void) {
    DtToggleState state = {DT_TOGGLE_PHASE_READY, false};

    EXPECT_SIZE("empty target restores pending batch",
                DT_TOGGLE_ACTION_RESTORE,
                dt_toggle_request_for_windows(&state, 0, 2));
    EXPECT_SIZE("restore enters restoring phase",
                DT_TOGGLE_PHASE_RESTORING,
                state.phase);
}

static void test_empty_desktop_without_batch_is_noop(void) {
    DtToggleState state = {DT_TOGGLE_PHASE_IDLE, false};

    EXPECT_SIZE("empty target without batch does nothing",
                DT_TOGGLE_ACTION_NONE,
                dt_toggle_request_for_windows(&state, 0, 0));
    EXPECT_SIZE("empty target remains idle",
                DT_TOGGLE_PHASE_IDLE,
                state.phase);
}

static void test_new_visible_window_cancels_queued_restore(void) {
    DtToggleState state = {DT_TOGGLE_PHASE_MINIMIZING, true};

    EXPECT_SIZE("visible window keeps desktop action active",
                DT_TOGGLE_ACTION_MINIMIZE,
                dt_toggle_request_for_windows(&state, 1, 1));
    EXPECT_FALSE("visible window clears queued restore",
                 state.restore_requested);
}

int main(void) {
    test_rectangle_area();
    test_intersection_area();
    test_monitor_with_largest_visible_area_wins();
    test_tie_uses_window_center();
    test_no_monitor_returns_count();
    test_monitor_batches_are_independent();
    test_batch_prunes_closed_and_manually_restored_windows();
    test_restore_order_is_back_to_front();
    test_failed_restore_stays_pending();
    test_window_eligibility_rules();
    test_startup_command_is_quoted();
    test_startup_command_matches_normalized_path();
    test_second_toggle_during_minimize_queues_restore();
    test_settled_batches_toggle_normally();
    test_failed_restore_returns_to_ready();
    test_cancelled_minimize_returns_idle();
    test_visible_windows_take_priority_over_restore_batch();
    test_empty_desktop_restores_previous_batch();
    test_empty_desktop_without_batch_is_noop();
    test_new_visible_window_cancels_queued_restore();

    if (failures != 0) {
        fprintf(stderr, "%d logic test(s) failed\n", failures);
        return 1;
    }

    puts("All logic tests passed.");
    return 0;
}

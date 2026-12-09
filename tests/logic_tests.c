#include "autostart.h"
#include "batch.h"
#include "desktop_logic.h"
#include "geometry.h"
#include "pin_icon.h"
#include "pin_logic.h"
#include "toggle_state.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <wchar.h>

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
                    L"  \"C:\\Tools\\Screen Pilot.exe\"  ",
                    L"c:\\tools\\SCREEN PILOT.exe"));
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

static void test_pin_badge_overhangs_window_corner(void) {
    long x = 0;
    long y = 0;

    dt_pin_badge_position((DtRect){300, 200, 900, 700},
                          (DtRect){0, 0, 1920, 1080}, 24, &x, &y);
    EXPECT_TRUE("badge sticks out left of the window", x == 292);
    EXPECT_TRUE("badge sticks out above the window", y == 192);
}

static void test_pin_badge_stays_on_monitor(void) {
    long x = 0;
    long y = 0;

    dt_pin_badge_position((DtRect){-1920, 0, 0, 1040},
                          (DtRect){-1920, 0, 0, 1080}, 24, &x, &y);
    EXPECT_TRUE("maximized badge clamped to monitor left", x == -1920);
    EXPECT_TRUE("maximized badge clamped to monitor top", y == 0);

    dt_pin_badge_position((DtRect){1910, 1075, 2400, 1500},
                          (DtRect){0, 0, 1920, 1080}, 24, &x, &y);
    EXPECT_TRUE("badge clamped to monitor right", x == 1896);
    EXPECT_TRUE("badge clamped to monitor bottom", y == 1056);
}

static void test_pin_keeps_topmost_window(void) {
    EXPECT_SIZE("topmost window is left alone", DT_PIN_ACTION_KEEP,
                dt_pin_decide(true, true, 10000, 0, 9990));
    EXPECT_SIZE("topmost before confirmation is left alone", DT_PIN_ACTION_KEEP,
                dt_pin_decide(true, false, 10000, 0, 0));
}

static void test_pin_reasserts_lost_topmost(void) {
    EXPECT_SIZE("window reset by its application is pinned again",
                DT_PIN_ACTION_REASSERT,
                dt_pin_decide(false, true, 60000, 0, 59000));
    EXPECT_SIZE("reassert waits for the interval", DT_PIN_ACTION_KEEP,
                dt_pin_decide(false, true, 60000, 0,
                              60000 - DT_PIN_REASSERT_INTERVAL_MS + 1));
    EXPECT_SIZE("confirmed pin is never given up", DT_PIN_ACTION_REASSERT,
                dt_pin_decide(false, true, 600000, 0, 0));
}

static void test_pin_retries_then_gives_up_unconfirmed(void) {
    EXPECT_SIZE("unconfirmed pin is retried", DT_PIN_ACTION_REASSERT,
                dt_pin_decide(false, false, 1000, 900, 900));
    EXPECT_SIZE("unconfirmed pin times out", DT_PIN_ACTION_GIVE_UP,
                dt_pin_decide(false, false, 900 + DT_PIN_CONFIRM_TIMEOUT_MS,
                              900, 900));
}

static void test_pin_decision_survives_tick_wraparound(void) {
    EXPECT_SIZE("wrapped tick still reasserts", DT_PIN_ACTION_REASSERT,
                dt_pin_decide(false, false, 100, UINT32_MAX - 200,
                              UINT32_MAX - 200));
    EXPECT_SIZE("wrapped tick respects interval", DT_PIN_ACTION_KEEP,
                dt_pin_decide(false, true, 10, 0, UINT32_MAX - 10));
}

static void test_pin_rect_usability(void) {
    EXPECT_TRUE("ordinary window", dt_pin_rect_is_usable((DtRect){0, 0, 800, 600}));
    EXPECT_FALSE("zero-size owner", dt_pin_rect_is_usable((DtRect){2880, 520, 2880, 520}));
    EXPECT_FALSE("1x1 helper", dt_pin_rect_is_usable((DtRect){0, 0, 1, 1}));
}

static bool label_is(const wchar_t *title, const wchar_t *fallback, size_t max_chars,
                     size_t capacity, const wchar_t *expected) {
    wchar_t label[128];

    dt_pin_format_menu_label(title, fallback, max_chars, label, capacity);
    return wcscmp(label, expected) == 0;
}

static void test_pin_menu_label(void) {
    EXPECT_TRUE("plain title", label_is(L"build", L"x", 48, 128, L"build"));
    EXPECT_TRUE("trimmed title", label_is(L"  Notes \t", L"x", 48, 128, L"Notes"));
    EXPECT_TRUE("ampersand doubled", label_is(L"R&D", L"x", 48, 128, L"R&&D"));
    EXPECT_TRUE("empty title uses fallback",
                label_is(L"   ", L"WeWorkWindow", 48, 128, L"WeWorkWindow"));
    EXPECT_TRUE("null title uses fallback", label_is(NULL, L"fb", 48, 128, L"fb"));
    EXPECT_TRUE("long title shortened",
                label_is(L"abcdefghij", L"x", 6, 128, L"abcde…"));
    EXPECT_TRUE("title at the limit kept", label_is(L"abcdef", L"x", 6, 128, L"abcdef"));
    EXPECT_TRUE("small buffer truncates safely", label_is(L"abcdef", L"x", 48, 4, L"abc"));
    EXPECT_TRUE("escaped ampersand not split", label_is(L"ab&c", L"x", 48, 4, L"ab"));
}

static void test_pin_icon_shape(void) {
    uint32_t pixels[32 * 32];
    uint32_t head;
    int hotspot_x = -1;
    int hotspot_y = -1;

    dt_pin_icon_render(pixels, 32);
    dt_pin_icon_hotspot(32, &hotspot_x, &hotspot_y);
    head = pixels[12 * 32 + 19];

    EXPECT_SIZE("top-left corner transparent", 0, pixels[0] >> 24);
    EXPECT_SIZE("bottom-right corner transparent", 0, pixels[32 * 32 - 1] >> 24);
    EXPECT_SIZE("head is opaque", 255, head >> 24);
    EXPECT_TRUE("head is red", ((head >> 16) & 0xFFu) > ((head >> 8) & 0xFFu) + 100);
    EXPECT_TRUE("hotspot near bottom-left", hotspot_x < 6 && hotspot_y > 26);
    EXPECT_TRUE("hotspot is on the needle",
                (pixels[hotspot_y * 32 + hotspot_x] >> 24) > 0);
}

static void test_pin_icon_premultiplies_alpha(void) {
    uint32_t pixels[] = {0x80FF4000u, 0xFF123456u, 0x00FFFFFFu};

    dt_pin_icon_premultiply(pixels, 3);
    EXPECT_SIZE("half alpha scales color", 0x80802000u, pixels[0]);
    EXPECT_SIZE("opaque pixel unchanged", 0xFF123456u, pixels[1]);
    EXPECT_SIZE("transparent pixel cleared", 0, pixels[2]);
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
    test_pin_badge_overhangs_window_corner();
    test_pin_badge_stays_on_monitor();
    test_pin_keeps_topmost_window();
    test_pin_reasserts_lost_topmost();
    test_pin_retries_then_gives_up_unconfirmed();
    test_pin_decision_survives_tick_wraparound();
    test_pin_rect_usability();
    test_pin_menu_label();
    test_pin_icon_shape();
    test_pin_icon_premultiplies_alpha();

    if (failures != 0) {
        fprintf(stderr, "%d logic test(s) failed\n", failures);
        return 1;
    }

    puts("All logic tests passed.");
    return 0;
}

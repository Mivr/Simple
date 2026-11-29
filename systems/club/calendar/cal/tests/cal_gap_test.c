#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
cal_event_text_t cfx_text(unsigned n, const char *text);
ev_t cfx_ev(uint16_t type, const void *payload, size_t n);
uint8_t cfx_reason(const ev_t *e);
void cfx_set_event(cal_slice_t *s, const cal_event_core_t *c);
const cal_entry_t *cfx_entry(const cal_slice_t *s, unsigned n);
cal_series_t csx_series(unsigned n, const char *name);
cal_gap_t csx_event_gap(unsigned after, unsigned before, uint8_t bounds);
cal_gap_t csx_series_gap(unsigned after, unsigned before, uint8_t bounds);
unsigned csx_run(cal_slice_t *s, const ev_t *cmd, ev_t *out);
void csx_fold(cal_slice_t *s, uint16_t type, const void *payload, size_t n);
unsigned csx_removed_number(const ev_t *e);

enum { BOTH = CAL_GAP_FROM_LOWEST | CAL_GAP_TO_HIGHEST };

static cal_slice_t g_s;
static ev_t g_out[CAL_GAP_REMOVES_MAX];

static void reset_with_events_and_series(unsigned count) {
    unsigned i;
    memset(&g_s, 0, sizeof g_s);
    memset(g_out, 0, sizeof g_out);
    for (i = 1; i <= count; i++) {
        cal_event_core_t c = cfx_core(i, 1000 + (int64_t)i, 5000, 1);
        cal_series_t x = csx_series(i, "Invented Series");
        cfx_set_event(&g_s, &c);
        csx_fold(&g_s, CAL_SERIES_SET, &x, sizeof x);
    }
}

static unsigned event_gap(cal_gap_t g) {
    ev_t cmd = cfx_ev(CAL_DROP_EVENT_GAP, &g, sizeof g);
    return csx_run(&g_s, &cmd, g_out);
}

static unsigned series_gap(cal_gap_t g) {
    ev_t cmd = cfx_ev(CAL_DROP_SERIES_GAP, &g, sizeof g);
    return csx_run(&g_s, &cmd, g_out);
}

static bool removed_in_order(unsigned emitted, uint16_t type, unsigned first, unsigned count) {
    unsigned i;
    if (emitted != count) return false;
    for (i = 0; i < count; i++) {
        if (g_out[i].h.type != type || csx_removed_number(&g_out[i]) != first + i) return false;
    }
    return true;
}

static void t_event_gap_ends_are_exclusive(ctest_t *t) {
    reset_with_events_and_series(5);
    CHECK(t, removed_in_order(event_gap(csx_event_gap(2, 4, 0)), CAL_EVENT_REMOVED, 3, 1));
    CHECK(t, cfx_entry(&g_s, 2) != NULL);
    CHECK(t, cfx_entry(&g_s, 3) == NULL);
    CHECK(t, cfx_entry(&g_s, 4) != NULL);
    CHECK_EQ_U64(t, g_s.n_events, 4);
    CHECK_EQ_U64(t, g_s.n_series, 5);
}

static void t_from_lowest_ignores_after(ctest_t *t) {
    reset_with_events_and_series(5);
    CHECK(t, removed_in_order(event_gap(csx_event_gap(5, 3, CAL_GAP_FROM_LOWEST)), CAL_EVENT_REMOVED, 1, 2));
    CHECK(t, cfx_entry(&g_s, 3) != NULL);
    CHECK_EQ_U64(t, g_s.n_events, 3);
}

static void t_to_highest_ignores_before(ctest_t *t) {
    reset_with_events_and_series(5);
    CHECK(t, removed_in_order(event_gap(csx_event_gap(3, 1, CAL_GAP_TO_HIGHEST)), CAL_EVENT_REMOVED, 4, 2));
    CHECK(t, cfx_entry(&g_s, 3) != NULL);
    CHECK_EQ_U64(t, g_s.n_events, 3);
}

static void t_both_bounds_name_every_id(ctest_t *t) {
    reset_with_events_and_series(5);
    CHECK(t, removed_in_order(event_gap(csx_event_gap(3, 3, BOTH)), CAL_EVENT_REMOVED, 1, 5));
    CHECK_EQ_U64(t, g_s.n_events, 0);
    CHECK_EQ_U64(t, event_gap(csx_event_gap(0, 0, BOTH)), 0);
}

static void t_empty_and_inverted_intervals_remove_nothing(ctest_t *t) {
    reset_with_events_and_series(5);
    CHECK_EQ_U64(t, event_gap(csx_event_gap(2, 3, 0)), 0);
    CHECK_EQ_U64(t, event_gap(csx_event_gap(3, 3, 0)), 0);
    CHECK_EQ_U64(t, event_gap(csx_event_gap(4, 2, 0)), 0);
    CHECK_EQ_U64(t, series_gap(csx_series_gap(4, 2, 0)), 0);
    CHECK_EQ_U64(t, g_s.n_events, 5);
    CHECK_EQ_U64(t, g_s.n_rejected, 0);
}

static void t_nine_inside_take_two_commands_lowest_first(ctest_t *t) {
    reset_with_events_and_series(11);
    CHECK(t, removed_in_order(event_gap(csx_event_gap(1, 11, 0)), CAL_EVENT_REMOVED, 2, 8));
    CHECK(t, cfx_entry(&g_s, 10) != NULL);
    CHECK(t, removed_in_order(event_gap(csx_event_gap(1, 11, 0)), CAL_EVENT_REMOVED, 10, 1));
    CHECK_EQ_U64(t, event_gap(csx_event_gap(1, 11, 0)), 0);
    CHECK(t, cfx_entry(&g_s, 1) != NULL);
    CHECK(t, cfx_entry(&g_s, 11) != NULL);
    CHECK_EQ_U64(t, g_s.n_events, 2);
}

static void t_event_gap_removes_drafts_too(ctest_t *t) {
    cal_event_text_t nm = cfx_text(3, "Draft Only");
    memset(&g_s, 0, sizeof g_s);
    csx_fold(&g_s, CAL_EVENT_NAMED, &nm, sizeof nm);
    CHECK(t, removed_in_order(event_gap(csx_event_gap(0, 0, BOTH)), CAL_EVENT_REMOVED, 3, 1));
    CHECK_EQ_U64(t, g_s.n_events, 0);
}

static bool gap_rejected(unsigned emitted, const cal_gap_t *g) {
    return emitted == 1 && g_out[0].h.type == CAL_REJECTED && cfx_reason(&g_out[0]) == CAL_REJECT_BAD_TEXT &&
           memcmp(g_out[0].p.b, g->after, 16) == 0;
}

static void t_reserved_bytes_and_unknown_bounds_are_bad_text(ctest_t *t) {
    cal_gap_t r = csx_event_gap(0, 9, 0), b4 = r, b80 = r, s = csx_series_gap(0, 9, 0);
    reset_with_events_and_series(5);
    r.reserved[6] = 1;
    b4.bounds = 4 | CAL_GAP_FROM_LOWEST;
    b80.bounds = 0x80;
    s.reserved[0] = 2;
    CHECK(t, gap_rejected(event_gap(r), &r));
    CHECK(t, gap_rejected(event_gap(b4), &b4));
    CHECK(t, gap_rejected(event_gap(b80), &b80));
    CHECK(t, gap_rejected(series_gap(s), &s));
    s.reserved[0] = 0;
    s.bounds = 8;
    CHECK(t, gap_rejected(series_gap(s), &s));
    CHECK_EQ_U64(t, g_s.n_events, 5);
    CHECK_EQ_U64(t, g_s.n_rejected, 5);
}

static void t_every_removal_copies_corr_and_time(ctest_t *t) {
    cal_gap_t g = csx_event_gap(0, 0, BOTH);
    ev_t cmd = cfx_ev(CAL_DROP_EVENT_GAP, &g, sizeof g);
    unsigned i, n;
    reset_with_events_and_series(3);
    cmd.h.corr = 513;
    cmd.h.mono_ms = 777;
    n = csx_run(&g_s, &cmd, g_out);
    CHECK_EQ_U64(t, n, 3);
    for (i = 0; i < n; i++) {
        CHECK_EQ_U64(t, g_out[i].h.corr, 513);
        CHECK_EQ_U64(t, g_out[i].h.mono_ms, 777);
    }
}

static void t_series_gap_removes_series_only_lowest_first(ctest_t *t) {
    reset_with_events_and_series(10);
    CHECK(t, removed_in_order(series_gap(csx_series_gap(0, 0, BOTH)), CAL_SERIES_REMOVED, 1, 8));
    CHECK_EQ_U64(t, g_s.n_series, 2);
    CHECK_EQ_U64(t, g_s.n_events, 10);
    CHECK(t, removed_in_order(series_gap(csx_series_gap(8, 10, 0)), CAL_SERIES_REMOVED, 9, 1));
    CHECK(t, removed_in_order(series_gap(csx_series_gap(9, 0, CAL_GAP_TO_HIGHEST)), CAL_SERIES_REMOVED, 10, 1));
    CHECK_EQ_U64(t, g_s.n_series, 0);
}

static void t_series_gap_ends_are_exclusive(ctest_t *t) {
    reset_with_events_and_series(5);
    CHECK(t, removed_in_order(series_gap(csx_series_gap(1, 4, 0)), CAL_SERIES_REMOVED, 2, 2));
    CHECK(t, removed_in_order(series_gap(csx_series_gap(0, 2, CAL_GAP_FROM_LOWEST)), CAL_SERIES_REMOVED, 1, 1));
    CHECK_EQ_U64(t, g_s.n_series, 2);
}

static void t_small_emit_buffer_gets_the_overflow_mark(ctest_t *t) {
    cal_gap_t g = csx_event_gap(0, 0, BOTH);
    ev_t cmd = cfx_ev(CAL_DROP_EVENT_GAP, &g, sizeof g);
    const void *slices[1];
    rx_emit_t out = {g_out, 0, 2};
    reset_with_events_and_series(5);
    slices[0] = &g_s;
    cal_import_react(slices, &cmd, &out);
    CHECK_EQ_U64(t, out.n, 3);
    CHECK_EQ_U64(t, csx_removed_number(&g_out[0]), 1);
    CHECK_EQ_U64(t, csx_removed_number(&g_out[1]), 2);
}

CTEST_SUITE("cal_gap",
    {"event_gap_ends_are_exclusive", t_event_gap_ends_are_exclusive},
    {"from_lowest_ignores_after", t_from_lowest_ignores_after},
    {"to_highest_ignores_before", t_to_highest_ignores_before},
    {"both_bounds_name_every_id", t_both_bounds_name_every_id},
    {"empty_and_inverted_intervals_remove_nothing", t_empty_and_inverted_intervals_remove_nothing},
    {"nine_inside_take_two_commands_lowest_first", t_nine_inside_take_two_commands_lowest_first},
    {"event_gap_removes_drafts_too", t_event_gap_removes_drafts_too},
    {"reserved_bytes_and_unknown_bounds_are_bad_text", t_reserved_bytes_and_unknown_bounds_are_bad_text},
    {"every_removal_copies_corr_and_time", t_every_removal_copies_corr_and_time},
    {"series_gap_removes_series_only_lowest_first", t_series_gap_removes_series_only_lowest_first},
    {"series_gap_ends_are_exclusive", t_series_gap_ends_are_exclusive},
    {"small_emit_buffer_gets_the_overflow_mark", t_small_emit_buffer_gets_the_overflow_mark})

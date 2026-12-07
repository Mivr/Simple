#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/cal/tests/cal_bench.h"
#include "systems/venue/calendar/cal/tests/cal_direct.h"

enum { BOTH = CALENDAR_GAP_FROM_LOWEST | CALENDAR_GAP_TO_HIGHEST, TIME_SECONDS = 513 };

static bool reset_with_events_and_series(unsigned count) {
    if (!cal_bench_open()) return false;
    for (unsigned number = 1; number <= count; number++) {
        calendar_put_event core = bench_core(number, 1000 + (int64_t)number, 5000, 1);
        if (!bench_seed_event(&core) || !bench_seed_series(number, "Invented Series")) return false;
    }
    return true;
}

static bool removed_in_order(uint16_t kind, unsigned first, unsigned count) {
    if (bench_outputs() != count) return false;
    for (unsigned index = 0; index < count; index++) {
        if (cal_bench_kind(index) != kind || bench_removed_number(index) != first + index) return false;
    }
    return true;
}

typedef struct removal {
    unsigned first;
    unsigned count;
} removal;

static bool event_gap_removes(unsigned after, unsigned before, uint8_t bounds, removal gone) {
    if (bench_event_gap(after, before, bounds) != EVTEST_OK) return false;
    return removed_in_order(CALENDAR_EVENT_REMOVED, gone.first, gone.count);
}

static bool series_gap_removes(unsigned after, unsigned before, uint8_t bounds, removal gone) {
    if (bench_series_gap(after, before, bounds) != EVTEST_OK) return false;
    return removed_in_order(CALENDAR_SERIES_REMOVED, gone.first, gone.count);
}

static bool one_cause_for_all(void) {
    for (uint32_t index = 0; index < bench_outputs(); index++) {
        if (bench_cause(index) != bench_cause(0)) return false;
    }
    return true;
}

static uint32_t event_gap_count(unsigned after, unsigned before, uint8_t bounds) {
    if (bench_event_gap(after, before, bounds) != EVTEST_OK) return UINT32_MAX;
    return bench_outputs();
}

static uint32_t series_gap_count(unsigned after, unsigned before, uint8_t bounds) {
    if (bench_series_gap(after, before, bounds) != EVTEST_OK) return UINT32_MAX;
    return bench_outputs();
}

static void t_event_gap_ends_are_exclusive(ctest_t *test) {
    CHECK(test, reset_with_events_and_series(5));
    CHECK(test, event_gap_removes(2, 4, 0, (removal){3, 1}));
    CHECK(test, bench_entry(2) != NULL);
    CHECK(test, bench_entry(3) == NULL);
    CHECK(test, bench_entry(4) != NULL);
    CHECK_EQ_U64(test, bench_calendar()->n_events, 4);
    CHECK_EQ_U64(test, bench_calendar()->n_series, 5);
}

static void t_gap_drops_remove_between_ids(ctest_t *test) {
    CHECK(test, reset_with_events_and_series(5));
    CHECK(test, event_gap_removes(1, 5, 0, (removal){2, 3}));
    CHECK(test, one_cause_for_all());
    CHECK(test, bench_entry(1) != NULL && bench_entry(5) != NULL);
    CHECK(test, bench_entry(2) == NULL && bench_entry(3) == NULL && bench_entry(4) == NULL);
    CHECK_EQ_U64(test, bench_calendar()->n_events, 2);
    CHECK_EQ_U64(test, bench_calendar()->n_series, 5);
    CHECK(test, series_gap_removes(1, 5, 0, (removal){2, 3}));
    CHECK_EQ_U64(test, bench_calendar()->n_series, 2);
    CHECK_EQ_U64(test, bench_calendar()->n_events, 2);
}

static void t_from_lowest_ignores_after(ctest_t *test) {
    CHECK(test, reset_with_events_and_series(5));
    CHECK(test, event_gap_removes(5, 3, CALENDAR_GAP_FROM_LOWEST, (removal){1, 2}));
    CHECK(test, bench_entry(3) != NULL);
    CHECK_EQ_U64(test, bench_calendar()->n_events, 3);
}

static void t_to_highest_ignores_before(ctest_t *test) {
    CHECK(test, reset_with_events_and_series(5));
    CHECK(test, event_gap_removes(3, 1, CALENDAR_GAP_TO_HIGHEST, (removal){4, 2}));
    CHECK(test, bench_entry(3) != NULL);
    CHECK_EQ_U64(test, bench_calendar()->n_events, 3);
}

static void t_both_bounds_name_every_id(ctest_t *test) {
    CHECK(test, reset_with_events_and_series(5));
    CHECK(test, event_gap_removes(3, 3, BOTH, (removal){1, 5}));
    CHECK_EQ_U64(test, bench_calendar()->n_events, 0);
    CHECK_EQ_U64(test, event_gap_count(0, 0, BOTH), 0);
}

static void t_empty_and_inverted_intervals_remove_nothing(ctest_t *test) {
    CHECK(test, reset_with_events_and_series(5));
    CHECK_EQ_U64(test, event_gap_count(2, 3, 0), 0);
    CHECK_EQ_U64(test, event_gap_count(3, 3, 0), 0);
    CHECK_EQ_U64(test, event_gap_count(4, 2, 0), 0);
    CHECK_EQ_U64(test, series_gap_count(4, 2, 0), 0);
    CHECK_EQ_U64(test, bench_calendar()->n_events, 5);
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 0);
}

static void t_nine_inside_take_two_commands_lowest_first(ctest_t *test) {
    CHECK(test, reset_with_events_and_series(11));
    CHECK(test, event_gap_removes(1, 11, 0, (removal){2, 8}));
    CHECK(test, bench_entry(10) != NULL);
    CHECK(test, event_gap_removes(1, 11, 0, (removal){10, 1}));
    CHECK_EQ_U64(test, event_gap_count(1, 11, 0), 0);
    CHECK(test, bench_entry(1) != NULL);
    CHECK(test, bench_entry(11) != NULL);
    CHECK_EQ_U64(test, bench_calendar()->n_events, 2);
}

static void t_event_gap_removes_drafts_too(ctest_t *test) {
    CHECK(test, cal_bench_open());
    CHECK(test, bench_seed_text(CALENDAR_EVENT_NAMED, 3, "Draft Only"));
    CHECK(test, event_gap_removes(0, 0, BOTH, (removal){3, 1}));
    CHECK_EQ_U64(test, bench_calendar()->n_events, 0);
}

static bool gap_rejected(const calendar_drop_event_gap *gap, uint16_t kind) {
    if (bench_send_fixed(kind, gap, sizeof *gap) != EVTEST_OK) return false;
    return bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, gap->after);
}

static bool direct_gap_rejects(const calendar_drop_event_gap *gap, uint16_t kind) {
    const direct_sink *sink;
    direct_call call = {.kind = kind, .payload = gap, .payload_bytes = sizeof *gap, .calendar = bench_calendar()};
    sink = cal_direct_run(&call);
    return sink->commits == 1 && sink->kinds[0] == CALENDAR_REJECTED &&
           sink->bytes[0][offsetof(calendar_rejected, reason)] == CALENDAR_REJECTED_BAD_TEXT &&
           memcmp(sink->bytes[0], gap->after, 16) == 0;
}

static void t_reserved_bytes_and_unknown_bounds_are_bad_text(ctest_t *test) {
    calendar_drop_event_gap plain = {.bounds = 0}, four = plain, high = plain, reserved = plain, eight = plain;
    CHECK(test, reset_with_events_and_series(5));
    cal_bench_id(plain.after, 0);
    cal_bench_id(plain.before, 9);
    four = high = reserved = eight = plain;
    four.bounds = 4 | CALENDAR_GAP_FROM_LOWEST;
    high.bounds = 0x80;
    eight.bounds = 8;
    reserved.reserved[6] = 1;
    CHECK(test, direct_gap_rejects(&reserved, CALENDAR_DROP_EVENT_GAP));
    CHECK(test, gap_rejected(&four, CALENDAR_DROP_EVENT_GAP));
    CHECK(test, gap_rejected(&high, CALENDAR_DROP_EVENT_GAP));
    CHECK(test, direct_gap_rejects(&reserved, CALENDAR_DROP_SERIES_GAP));
    CHECK(test, gap_rejected(&eight, CALENDAR_DROP_SERIES_GAP));
    CHECK_EQ_U64(test, bench_calendar()->n_events, 5);
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 3);
}

static void t_every_removal_copies_corr_and_time(ctest_t *test) {
    CHECK(test, reset_with_events_and_series(3));
    cal_bench_set_time(cal_bench_seconds(TIME_SECONDS));
    CHECK(test, event_gap_removes(0, 0, BOTH, (removal){1, 3}));
    for (uint32_t index = 0; index < bench_outputs(); index++) {
        CHECK_EQ_I64(test, cal_bench_time(index), cal_bench_seconds(TIME_SECONDS));
        CHECK(test, bench_cause(index) == bench_cause(0));
    }
}

static void t_series_gap_removes_series_only_lowest_first(ctest_t *test) {
    CHECK(test, reset_with_events_and_series(10));
    CHECK(test, series_gap_removes(0, 0, BOTH, (removal){1, 8}));
    CHECK_EQ_U64(test, bench_calendar()->n_series, 2);
    CHECK_EQ_U64(test, bench_calendar()->n_events, 10);
    CHECK(test, series_gap_removes(8, 10, 0, (removal){9, 1}));
    CHECK(test, series_gap_removes(9, 0, CALENDAR_GAP_TO_HIGHEST, (removal){10, 1}));
    CHECK_EQ_U64(test, bench_calendar()->n_series, 0);
}

static void t_series_gap_ends_are_exclusive(ctest_t *test) {
    CHECK(test, reset_with_events_and_series(5));
    CHECK(test, series_gap_removes(1, 4, 0, (removal){2, 2}));
    CHECK(test, series_gap_removes(0, 2, CALENDAR_GAP_FROM_LOWEST, (removal){1, 1}));
    CHECK_EQ_U64(test, bench_calendar()->n_series, 2);
}

static void t_a_gap_never_emits_more_than_eight_facts(ctest_t *test) {
    CHECK(test, reset_with_events_and_series(12));
    CHECK_EQ_U64(test, event_gap_count(0, 0, BOTH), 8);
    CHECK_EQ_U64(test, series_gap_count(0, 0, BOTH), 8);
}

CTEST_SUITE("cal_gap",
    {"event_gap_ends_are_exclusive", t_event_gap_ends_are_exclusive},
    {"gap_drops_remove_between_ids", t_gap_drops_remove_between_ids},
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
    {"a_gap_never_emits_more_than_eight_facts", t_a_gap_never_emits_more_than_eight_facts})

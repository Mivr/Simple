#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"

static shifts_shift shown[SHIFTS_PER_EVENT];
static shifts_event found[8];

static unsigned place(const shifts_shift *shift) {
    return shift->position * 10u + shift->slot;
}

static void t_view_orders_by_position_then_slot_with_times_and_pay(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_row(1, (shifts_place){BENCH_DJ, 1}, STAFF_ROW_ADDED, 0));
    CHECK(test, bench_row(1, (shifts_place){BENCH_BARMAN, 3}, STAFF_ROW_ADDED, 0));
    CHECK_EQ_U64(test, shifts_bench_view(1, shown, SHIFTS_PER_EVENT), 5);
    CHECK_EQ_U64(test, place(&shown[0]), 11);
    CHECK_EQ_U64(test, place(&shown[1]), 12);
    CHECK_EQ_U64(test, place(&shown[2]), 13);
    CHECK_EQ_U64(test, place(&shown[3]), 21);
    CHECK_EQ_U64(test, place(&shown[4]), 41);
    CHECK_EQ_U64(test, shown[0].source, SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_U64(test, shown[2].source, SHIFTS_ADDED);
    CHECK_EQ_U64(test, shown[2].flags, STAFF_ROW_ADDED);
    CHECK_EQ_I64(test, shown[0].start_utc, shifts_bench_start(1) - 3600);
    CHECK_EQ_I64(test, shown[0].end_utc, shifts_bench_start(1) + 8 * BENCH_HOUR);
    CHECK_EQ_I64(test, shown[3].start_utc, shifts_bench_start(1) - 1800);
    CHECK_EQ_I64(test, shown[0].pay_cents, 7000);
    CHECK_EQ_I64(test, shown[4].pay_cents, SHIFTS_NO_PAY);
    CHECK_EQ_I64(test, shown[4].start_utc, shifts_bench_start(1));
    CHECK_EQ_U64(test, shifts_bench_view(1, shown, 2), 2);
    CHECK_EQ_U64(test, shown[1].slot, 2);
}

static void t_view_cuts_at_16_and_keeps_the_row_backed_shifts(ctest_t *test) {
    shifts_line many[1] = {{BENCH_BARMAN, 12, 0, 0}};
    CHECK(test, shifts_bench_scene());
    for (uint8_t slot = 1; slot <= 5; slot++) CHECK(test, bench_row(1, (shifts_place){BENCH_DOOR, slot}, STAFF_ROW_ADDED, 0));
    CHECK_EQ_U64(test, shifts_bench_view(1, shown, SHIFTS_PER_EVENT), 8);
    CHECK(test, bench_defaults(3, many, 1, BENCH_NOW));
    CHECK_EQ_U64(test, shifts_bench_view(1, shown, SHIFTS_PER_EVENT), SHIFTS_PER_EVENT);
    CHECK_EQ_U64(test, shown[10].position * 100u + shown[10].slot, 111);
    CHECK_EQ_U64(test, shown[11].position * 100u + shown[11].slot, 301);
    CHECK_EQ_U64(test, shown[15].position * 100u + shown[15].slot, 305);
}

static void t_event_tells_planned_started_and_orphan_apart(ctest_t *test) {
    shifts_event event;
    uint8_t series[STAFF_ID_BYTES];
    CHECK_EQ_U64(test, shifts_bench_scene(), 1);
    shifts_bench_series_id(series, 3);
    CHECK_EQ_U64(test, bench_event_of(1, &event), 1);
    CHECK_EQ_U64(test, event.state, SHIFTS_STATE_PLANNED);
    CHECK_EQ_MEM(test, event.series, STAFF_ID_BYTES, series, STAFF_ID_BYTES);
    CHECK_EQ_U64(test, event.calendar != NULL, 1);
    CHECK_EQ_I64(test, event.start_utc, shifts_bench_start(1));
    CHECK_EQ_U64(test, !bench_event_of(9, &event), 1);
    CHECK_EQ_U64(test, shifts_bench_draft(8), 1);
    CHECK_EQ_U64(test, bench_commit_calendar(), 1);
    CHECK_EQ_U64(test, !bench_event_of(8, &event), 1);
    CHECK_EQ_U64(test, bench_row(2, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0), 1);
    CHECK_EQ_U64(test, bench_drop_event(2), 1);
    CHECK_EQ_U64(test, bench_commit_calendar(), 1);
    CHECK_EQ_U64(test, bench_event_of(2, &event), 1);
    CHECK_EQ_U64(test, event.state, SHIFTS_STATE_ORPHAN);
    CHECK_EQ_U64(test, event.calendar == NULL, 1);
    CHECK_EQ_U64(test, event.start_utc == 0, 1);
    CHECK_EQ_U64(test, event.end_utc == 0, 1);
}

static void t_a_started_event_keeps_the_times_it_started_with(ctest_t *test) {
    shifts_event event;
    uint8_t series[STAFF_ID_BYTES];
    CHECK(test, shifts_bench_scene());
    shifts_bench_series_id(series, 3);
    CHECK(test, bench_frozen(1, 3, shifts_bench_start(1), shifts_bench_start(1) + 7 * BENCH_HOUR));
    CHECK(test, bench_event(1, shifts_bench_start(1) + BENCH_HOUR, shifts_bench_start(1) + 9 * BENCH_HOUR));
    CHECK(test, bench_commit_calendar());
    CHECK(test, bench_event_of(1, &event));
    CHECK_EQ_U64(test, event.state, SHIFTS_STATE_STARTED);
    CHECK_EQ_I64(test, event.start_utc, shifts_bench_start(1));
    CHECK_EQ_I64(test, event.end_utc, shifts_bench_start(1) + 7 * BENCH_HOUR);
    CHECK_EQ_MEM(test, event.series, STAFF_ID_BYTES, series, STAFF_ID_BYTES);
}

static size_t between(int64_t from, int64_t until, size_t cap) {
    shifts_reader reader = shifts_bench_reader();
    venue_calendar_span span = {.from_utc = from, .to_utc = until};
    return shifts_events_between(&reader, &span, found, cap);
}

static void t_events_between_orders_by_start_then_id_and_counts_past_cap(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_event(5, shifts_bench_start(1), shifts_bench_start(1) + BENCH_HOUR));
    CHECK(test, bench_event(4, shifts_bench_start(2), shifts_bench_start(2) + BENCH_HOUR));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_U64(test, between(shifts_bench_start(1), shifts_bench_start(3), 8), 4);
    CHECK_EQ_U64(test, found[0].identity[15], 1);
    CHECK_EQ_U64(test, found[1].identity[15], 5);
    CHECK_EQ_U64(test, found[2].identity[15], 2);
    CHECK_EQ_U64(test, found[3].identity[15], 4);
    CHECK_EQ_U64(test, between(shifts_bench_start(1), shifts_bench_start(3), 1), 4);
    CHECK_EQ_U64(test, found[0].identity[15], 1);
    CHECK_EQ_U64(test, between(shifts_bench_start(1) + 1, shifts_bench_start(2), 8), 0);
    CHECK_EQ_U64(test, between(shifts_bench_start(1) + 1, shifts_bench_start(2) + 1, 8), 2);
    CHECK_EQ_U64(test, between(INT64_MIN, INT64_MAX, 8), 4);
    CHECK_EQ_U64(test, between(shifts_bench_start(3), shifts_bench_start(1), 8), 0);
}

static void t_events_between_scans_a_crowded_calendar_in_windows(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    for (unsigned number = 10; number < 50; number++) {
        int64_t begin = shifts_bench_start(3) + (int64_t)number * 600;
        CHECK(test, bench_event(number, begin, begin + 60));
    }
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_U64(test, between(shifts_bench_start(1), shifts_bench_start(10), 8), 42);
    CHECK_EQ_U64(test, found[2].identity[15], 10);
    CHECK_EQ_U64(test, found[7].identity[15], 15);
    CHECK_EQ_U64(test, between(shifts_bench_start(3), shifts_bench_start(10), 8), 40);
}

static void t_a_page_that_comes_back_full_is_halved_down_to_a_day(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    for (unsigned number = 100; number < 160; number++) {
        int64_t begin = shifts_bench_start(10) + (int64_t)(number - 100) * BENCH_DAY;
        CHECK(test, bench_event(number, begin, begin + 60));
    }
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_U64(test, between(shifts_bench_start(10), shifts_bench_start(70), 8), 60);
    CHECK_EQ_U64(test, found[0].identity[15], 100);
    CHECK_EQ_U64(test, found[7].identity[15], 107);
}

static void t_default_series_orders_by_since_then_id(ctest_t *test) {
    shifts_line line[1] = {{BENCH_HOST, 1, 0, 0}};
    const shifts_series *listed[4];
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_defaults(2, line, 1, BENCH_NOW - 10));
    CHECK(test, bench_defaults(1, line, 1, BENCH_NOW));
    CHECK_EQ_U64(test, shifts_default_series(bench_roster(), listed, 4), 3);
    CHECK_EQ_U64(test, listed[0]->series[15], 2);
    CHECK_EQ_U64(test, listed[1]->series[15], 1);
    CHECK_EQ_U64(test, listed[2]->series[15], 3);
    CHECK_EQ_U64(test, shifts_default_series(bench_roster(), listed, 1), 3);
    CHECK_EQ_U64(test, listed[0]->series[15], 2);
    CHECK_EQ_U64(test, shifts_default_series(bench_roster(), NULL, 0), 3);
}

static void t_selectors_answer_null_input_with_nothing(ctest_t *test) {
    shifts_event event = {0};
    shifts_reader reader = shifts_bench_reader();
    shifts_reader empty = {0};
    shifts_query query = {.person = 0, .from_utc = INT64_MIN, .to_utc = INT64_MAX};
    uint8_t identity[STAFF_ID_BYTES] = {0};
    CHECK_EQ_U64(test, shifts_bench_scene(), 1);
    CHECK_EQ_U64(test, shifts_position_of(NULL, 1) == NULL, 1);
    CHECK_EQ_U64(test, shifts_position_of(bench_roster(), 0) == NULL, 1);
    CHECK_EQ_U64(test, shifts_position_of(bench_roster(), 33) == NULL, 1);
    CHECK_EQ_U64(test, shifts_position_of(bench_roster(), 9) == NULL, 1);
    CHECK_EQ_U64(test, shifts_position_by_name(bench_roster(), core_str_from_cstr("DooR")), BENCH_DOOR);
    CHECK_EQ_U64(test, shifts_position_by_name(bench_roster(), core_str_from_cstr("doors")), 0);
    CHECK_EQ_U64(test, shifts_position_by_name(NULL, core_str_from_cstr("door")), 0);
    CHECK_EQ_U64(test, shifts_defaults_of(NULL, identity) == NULL, 1);
    CHECK_EQ_U64(test, shifts_defaults_of(bench_roster(), NULL) == NULL, 1);
    CHECK_EQ_U64(test, !shifts_event_of(&empty, identity, &event), 1);
    CHECK_EQ_U64(test, !shifts_event_of(&reader, NULL, &event), 1);
    CHECK_EQ_U64(test, !shifts_event_of(&reader, identity, NULL), 1);
    CHECK_EQ_U64(test, !shifts_event_of(NULL, identity, &event), 1);
    CHECK_EQ_U64(test, shifts_view(NULL, &event, shown, 4) + shifts_view(bench_roster(), NULL, shown, 4), 0);
    CHECK_EQ_U64(test, shifts_view(bench_roster(), &event, NULL, 4) + shifts_view(bench_roster(), &event, shown, 0), 0);
    CHECK_EQ_U64(test, shifts_orphans(&empty, found, 1) + shifts_of_person(&reader, &query, NULL, 0), 0);
    CHECK_EQ_U64(test, shifts_note_of(NULL, identity, 1, 1).ptr == NULL, 1);
    CHECK_EQ_U64(test, shifts_note_of(bench_roster(), NULL, 1, 1).ptr == NULL, 1);
    CHECK_EQ_U64(test, !shifts_store_full(NULL), 1);
    CHECK_EQ_U64(test, !shifts_store_full(bench_roster()), 1);
}

CTEST_SUITE("shifts_select",
    {"view_orders_by_position_then_slot_with_times_and_pay", t_view_orders_by_position_then_slot_with_times_and_pay},
    {"view_cuts_at_16_and_keeps_the_row_backed_shifts", t_view_cuts_at_16_and_keeps_the_row_backed_shifts},
    {"event_tells_planned_started_and_orphan_apart", t_event_tells_planned_started_and_orphan_apart},
    {"a_started_event_keeps_the_times_it_started_with", t_a_started_event_keeps_the_times_it_started_with},
    {"events_between_orders_by_start_then_id_and_counts_past_cap",
     t_events_between_orders_by_start_then_id_and_counts_past_cap},
    {"events_between_scans_a_crowded_calendar_in_windows", t_events_between_scans_a_crowded_calendar_in_windows},
    {"a_page_that_comes_back_full_is_halved_down_to_a_day", t_a_page_that_comes_back_full_is_halved_down_to_a_day},
    {"default_series_orders_by_since_then_id", t_default_series_orders_by_since_then_id},
    {"selectors_answer_null_input_with_nothing", t_selectors_answer_null_input_with_nothing})

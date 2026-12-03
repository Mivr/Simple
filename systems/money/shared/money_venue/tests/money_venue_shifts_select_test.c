#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

static money_venue_shifts_shift shown[MONEY_VENUE_PER_EVENT];
static money_venue_shifts_event found[8];

static unsigned place(const money_venue_shifts_shift *shift) {
    return shift->position * 10u + shift->slot;
}

static bool add_row(unsigned event, uint8_t position, uint8_t slot, uint32_t person) {
    return money_venue_bench_row(event, (money_venue_bench_place){position, slot}, STAFF_ROW_ADDED, person);
}

static void t_view_orders_by_position_then_slot_with_times_and_pay(ctest_t *test) {
    CHECK(test, money_venue_bench_scene());
    CHECK(test, add_row(1, 4, 1, 0));
    CHECK(test, add_row(1, BENCH_BARMAN, 3, 0));
    CHECK_EQ_U64(test, money_venue_bench_view(1, shown, MONEY_VENUE_PER_EVENT), 5);
    CHECK_EQ_U64(test, place(&shown[0]), 11);
    CHECK_EQ_U64(test, place(&shown[1]), 12);
    CHECK_EQ_U64(test, place(&shown[2]), 13);
    CHECK_EQ_U64(test, place(&shown[3]), 21);
    CHECK_EQ_U64(test, place(&shown[4]), 41);
    CHECK_EQ_U64(test, shown[0].source, MONEY_VENUE_FROM_DEFAULTS);
    CHECK_EQ_U64(test, shown[2].source, MONEY_VENUE_ADDED);
    CHECK_EQ_U64(test, shown[2].flags, STAFF_ROW_ADDED);
    CHECK_EQ_I64(test, shown[0].start_utc, money_venue_bench_start(1) - 3600);
    CHECK_EQ_I64(test, shown[0].end_utc, money_venue_bench_start(1) + 8 * BENCH_HOUR);
    CHECK_EQ_I64(test, shown[3].start_utc, money_venue_bench_start(1) - 1800);
    CHECK_EQ_I64(test, shown[0].pay_cents, 7000);
    CHECK_EQ_I64(test, shown[4].pay_cents, MONEY_VENUE_NO_PAY);
    CHECK_EQ_I64(test, shown[4].start_utc, money_venue_bench_start(1));
    CHECK_EQ_U64(test, money_venue_bench_view(1, shown, 2), 2);
    CHECK_EQ_U64(test, shown[1].slot, 2);
}

static void t_view_cuts_at_16_and_keeps_the_row_backed_shifts(ctest_t *test) {
    money_venue_line many[1] = {{BENCH_BARMAN, 12, 0, 0}};
    CHECK(test, money_venue_bench_scene());
    for (uint8_t slot = 1; slot <= 5; slot++) CHECK(test, add_row(1, BENCH_DOOR, slot, 0));
    CHECK_EQ_U64(test, money_venue_bench_view(1, shown, MONEY_VENUE_PER_EVENT), 8);
    CHECK(test, money_venue_bench_defaults(3, many, 1));
    CHECK_EQ_U64(test, money_venue_bench_view(1, shown, MONEY_VENUE_PER_EVENT), MONEY_VENUE_PER_EVENT);
    CHECK_EQ_U64(test, shown[10].position * 100u + shown[10].slot, 111);
    CHECK_EQ_U64(test, shown[11].position * 100u + shown[11].slot, 301);
    CHECK_EQ_U64(test, shown[15].position * 100u + shown[15].slot, 305);
}

static void t_event_tells_planned_from_unknown(ctest_t *test) {
    money_venue_shifts_event event;
    uint8_t series[MONEY_VENUE_ID_BYTES];
    CHECK(test, money_venue_bench_scene());
    money_venue_bench_series_id(series, 3);
    CHECK(test, money_venue_bench_shifts_event(1, &event));
    CHECK_EQ_U64(test, event.state, MONEY_VENUE_STATE_PLANNED);
    CHECK_EQ_MEM(test, event.series, MONEY_VENUE_ID_BYTES, series, MONEY_VENUE_ID_BYTES);
    CHECK(test, event.calendar != NULL);
    CHECK_EQ_I64(test, event.start_utc, money_venue_bench_start(1));
    CHECK(test, !money_venue_bench_shifts_event(9, &event));
    CHECK(test, money_venue_bench_draft(8));
    CHECK(test, !money_venue_bench_shifts_event(8, &event));
}

static void t_event_tells_an_orphan_when_the_calendar_dropped_it(ctest_t *test) {
    money_venue_shifts_event event;
    CHECK(test, money_venue_bench_scene());
    CHECK(test, add_row(2, BENCH_DOOR, 1, 0));
    CHECK(test, money_venue_bench_remove_event(2));
    CHECK(test, money_venue_bench_shifts_event(2, &event));
    CHECK_EQ_U64(test, event.state, MONEY_VENUE_STATE_ORPHAN);
    CHECK(test, event.calendar == NULL);
    CHECK_EQ_I64(test, event.start_utc, 0);
    CHECK_EQ_I64(test, event.end_utc, 0);
}

static void t_a_started_event_keeps_the_times_it_started_with(ctest_t *test) {
    money_venue_shifts_event event;
    uint8_t series[MONEY_VENUE_ID_BYTES];
    CHECK(test, money_venue_bench_scene());
    money_venue_bench_series_id(series, 3);
    CHECK(test, money_venue_bench_frozen(1, 3, money_venue_bench_start(1), money_venue_bench_start(1) + 7 * BENCH_HOUR));
    CHECK(test, money_venue_bench_event(1, money_venue_bench_start(1) + BENCH_HOUR,
                                        money_venue_bench_start(1) + 9 * BENCH_HOUR));
    CHECK(test, money_venue_bench_shifts_event(1, &event));
    CHECK_EQ_U64(test, event.state, MONEY_VENUE_STATE_STARTED);
    CHECK_EQ_I64(test, event.start_utc, money_venue_bench_start(1));
    CHECK_EQ_I64(test, event.end_utc, money_venue_bench_start(1) + 7 * BENCH_HOUR);
    CHECK_EQ_MEM(test, event.series, MONEY_VENUE_ID_BYTES, series, MONEY_VENUE_ID_BYTES);
}

static size_t between(int64_t from, int64_t until, size_t cap) {
    money_venue_span span = {.from_utc = from, .to_utc = until};
    return money_venue_shifts_events_between(money_venue_bench_state(), &span, found, cap);
}

static void t_events_between_orders_by_start_then_id_and_counts_past_cap(ctest_t *test) {
    CHECK(test, money_venue_bench_scene());
    CHECK(test, money_venue_bench_event(5, money_venue_bench_start(1), money_venue_bench_start(1) + BENCH_HOUR));
    CHECK(test, money_venue_bench_event(4, money_venue_bench_start(2), money_venue_bench_start(2) + BENCH_HOUR));
    CHECK_EQ_U64(test, between(money_venue_bench_start(1), money_venue_bench_start(3), 8), 4);
    CHECK_EQ_U64(test, found[0].identity[15], 1);
    CHECK_EQ_U64(test, found[1].identity[15], 5);
    CHECK_EQ_U64(test, found[2].identity[15], 2);
    CHECK_EQ_U64(test, found[3].identity[15], 4);
    CHECK_EQ_U64(test, between(money_venue_bench_start(1), money_venue_bench_start(3), 1), 4);
    CHECK_EQ_U64(test, found[0].identity[15], 1);
    CHECK_EQ_U64(test, between(money_venue_bench_start(1) + 1, money_venue_bench_start(2), 8), 0);
    CHECK_EQ_U64(test, between(money_venue_bench_start(1) + 1, money_venue_bench_start(2) + 1, 8), 2);
    CHECK_EQ_U64(test, between(INT64_MIN, INT64_MAX, 8), 4);
    CHECK_EQ_U64(test, between(money_venue_bench_start(3), money_venue_bench_start(1), 8), 0);
}

static void t_events_between_scans_a_crowded_calendar_in_windows(ctest_t *test) {
    CHECK(test, money_venue_bench_scene());
    for (unsigned number = 10; number < 50; number++) {
        int64_t begin = money_venue_bench_start(3) + (int64_t)number * 600;
        CHECK(test, money_venue_bench_event(number, begin, begin + 60));
    }
    CHECK_EQ_U64(test, between(money_venue_bench_start(1), money_venue_bench_start(10), 8), 42);
    CHECK_EQ_U64(test, found[2].identity[15], 10);
    CHECK_EQ_U64(test, found[7].identity[15], 15);
    CHECK_EQ_U64(test, between(money_venue_bench_start(3), money_venue_bench_start(10), 8), 40);
}

static void t_a_page_that_comes_back_full_is_halved_down_to_a_day(ctest_t *test) {
    CHECK(test, money_venue_bench_scene());
    for (unsigned number = 100; number < 160; number++) {
        int64_t begin = money_venue_bench_start(10) + (int64_t)(number - 100) * BENCH_DAY;
        CHECK(test, money_venue_bench_event(number, begin, begin + 60));
    }
    CHECK_EQ_U64(test, between(money_venue_bench_start(10), money_venue_bench_start(70), 8), 60);
    CHECK_EQ_U64(test, found[0].identity[15], 100);
    CHECK_EQ_U64(test, found[7].identity[15], 107);
}

static void t_a_started_event_the_calendar_dropped_is_still_between(ctest_t *test) {
    CHECK(test, money_venue_bench_scene());
    CHECK(test, money_venue_bench_frozen(1, 3, money_venue_bench_start(1), money_venue_bench_start(1) + 7 * BENCH_HOUR));
    CHECK(test, money_venue_bench_remove_event(1));
    CHECK_EQ_U64(test, between(money_venue_bench_start(1), money_venue_bench_start(2), 8), 1);
    CHECK_EQ_U64(test, found[0].state, MONEY_VENUE_STATE_STARTED);
    CHECK(test, found[0].calendar == NULL);
}

static void t_position_and_defaults_answer_null_input_with_nothing(ctest_t *test) {
    uint8_t identity[MONEY_VENUE_ID_BYTES] = {0};
    CHECK(test, money_venue_bench_scene());
    CHECK(test, money_venue_position_of(NULL, 1) == NULL);
    CHECK(test, money_venue_position_of(money_venue_bench_state(), 0) == NULL);
    CHECK(test, money_venue_position_of(money_venue_bench_state(), 33) == NULL);
    CHECK(test, money_venue_position_of(money_venue_bench_state(), 9) == NULL);
    CHECK(test, money_venue_position_of(money_venue_bench_state(), BENCH_DOOR) != NULL);
    CHECK(test, money_venue_defaults_of(NULL, identity) == NULL);
    CHECK(test, money_venue_defaults_of(money_venue_bench_state(), NULL) == NULL);
}

static void t_event_and_view_answer_null_input_with_nothing(ctest_t *test) {
    money_venue_shifts_event event = {0};
    uint8_t identity[MONEY_VENUE_ID_BYTES] = {0};
    CHECK(test, money_venue_bench_scene());
    CHECK(test, !money_venue_shifts_event_of(NULL, identity, &event));
    CHECK(test, !money_venue_shifts_event_of(money_venue_bench_state(), NULL, &event));
    CHECK(test, !money_venue_shifts_event_of(money_venue_bench_state(), identity, NULL));
    CHECK_EQ_U64(test, money_venue_shifts_view(NULL, &event, shown, 4), 0);
    CHECK_EQ_U64(test, money_venue_shifts_view(money_venue_bench_state(), NULL, shown, 4), 0);
    CHECK_EQ_U64(test, money_venue_shifts_view(money_venue_bench_state(), &event, NULL, 4), 0);
    CHECK_EQ_U64(test, money_venue_shifts_view(money_venue_bench_state(), &event, shown, 0), 0);
    CHECK_EQ_U64(test, money_venue_shifts_events_between(NULL, &(money_venue_span){0, 9}, found, 4), 0);
}

CTEST_SUITE("money_venue_shifts_select",
    {"view_orders_by_position_then_slot_with_times_and_pay", t_view_orders_by_position_then_slot_with_times_and_pay},
    {"view_cuts_at_16_and_keeps_the_row_backed_shifts", t_view_cuts_at_16_and_keeps_the_row_backed_shifts},
    {"event_tells_planned_from_unknown", t_event_tells_planned_from_unknown},
    {"event_tells_an_orphan_when_the_calendar_dropped_it", t_event_tells_an_orphan_when_the_calendar_dropped_it},
    {"a_started_event_keeps_the_times_it_started_with", t_a_started_event_keeps_the_times_it_started_with},
    {"events_between_orders_by_start_then_id_and_counts_past_cap",
     t_events_between_orders_by_start_then_id_and_counts_past_cap},
    {"events_between_scans_a_crowded_calendar_in_windows", t_events_between_scans_a_crowded_calendar_in_windows},
    {"a_page_that_comes_back_full_is_halved_down_to_a_day", t_a_page_that_comes_back_full_is_halved_down_to_a_day},
    {"a_started_event_the_calendar_dropped_is_still_between", t_a_started_event_the_calendar_dropped_is_still_between},
    {"position_and_defaults_answer_null_input_with_nothing", t_position_and_defaults_answer_null_input_with_nothing},
    {"event_and_view_answer_null_input_with_nothing", t_event_and_view_answer_null_input_with_nothing})

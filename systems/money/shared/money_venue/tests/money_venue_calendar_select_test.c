#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

enum {
    NIGHT_DEC_04 = 20791,
    NIGHT_DEC_05 = 20792,
    NIGHT_MAR_28 = 20540,
    NIGHT_MAR_29 = 20541,
    NIGHT_OCT_24 = 20750,
    NIGHT_OCT_25 = 20751
};

static const int64_t DEC_04_NOON = 1796378400;
static const int64_t DEC_04_2200 = 1796414400;
static const int64_t DEC_05_0600 = 1796443200;
static const int64_t DEC_05_NOON = 1796464800;
static const int64_t DEC_06_NOON = 1796551200;
static const int64_t HOUR = 3600;

static const money_venue_event *listed[MONEY_VENUE_EVENTS_CAP];

static size_t on_night(int32_t night) {
    money_venue_span span = {.from_utc = eutime_night_start_utc(night, MONEY_VENUE_UTC_OFFSET_S),
                             .to_utc = eutime_night_start_utc(night < INT32_MAX ? night + 1 : night, MONEY_VENUE_UTC_OFFSET_S)};
    return money_venue_events_between(money_venue_bench_state(), &span, listed, MONEY_VENUE_EVENTS_CAP);
}

static size_t between(int64_t from, int64_t until) {
    money_venue_span span = {.from_utc = from, .to_utc = until};
    return money_venue_events_between(money_venue_bench_state(), &span, listed, MONEY_VENUE_EVENTS_CAP);
}

static bool open_with(unsigned number, int64_t start, int64_t end) {
    return money_venue_bench_open() && money_venue_bench_event(number, start, end);
}

static void t_event_returns_used_entries_with_or_without_a_core(ctest_t *test) {
    uint8_t identity[MONEY_VENUE_ID_BYTES];
    const money_venue_venue *calendar;
    CHECK(test, open_with(1, DEC_04_2200, DEC_05_0600));
    CHECK(test, money_venue_bench_text(MONEY_FOREIGN_CALENDAR_EVENT_NAMED, 2, "Draft Name"));
    calendar = money_venue_bench_state();
    money_venue_bench_id(identity, 1);
    CHECK(test, money_venue_event_of(calendar, identity) != NULL);
    CHECK_EQ_I64(test, money_venue_event_of(calendar, identity)->core.end_utc, DEC_05_0600);
    money_venue_bench_id(identity, 2);
    CHECK(test, money_venue_event_of(calendar, identity) != NULL);
    CHECK_EQ_U64(test, money_venue_event_of(calendar, identity)->core.brand, 0);
    money_venue_bench_id(identity, 3);
    CHECK(test, money_venue_event_of(calendar, identity) == NULL);
    CHECK(test, money_venue_event_of(NULL, identity) == NULL);
    CHECK(test, money_venue_event_of(calendar, NULL) == NULL);
}

static void t_a_night_event_belongs_to_the_evening_it_starts(ctest_t *test) {
    CHECK(test, open_with(1, DEC_04_2200, DEC_05_0600));
    CHECK(test, money_venue_bench_event(2, DEC_04_2200 + 3 * HOUR, DEC_05_0600 + HOUR));
    CHECK_EQ_I64(test, money_venue_event_night(&money_venue_bench_state()->calendar.events[0]), NIGHT_DEC_04);
    CHECK_EQ_I64(test, money_venue_event_night(&money_venue_bench_state()->calendar.events[1]), NIGHT_DEC_04);
    CHECK_EQ_U64(test, on_night(NIGHT_DEC_04), 2);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[0]), 1);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[1]), 2);
    CHECK_EQ_U64(test, on_night(NIGHT_DEC_05), 0);
}

static void t_a_sale_after_the_event_finds_the_event_of_its_night(ctest_t *test) {
    int64_t sale = DEC_05_0600 + HOUR + 30 * 60;
    CHECK(test, open_with(1, DEC_04_2200, DEC_05_0600));
    CHECK_EQ_U64(test, between(sale, sale + 1), 1);
    CHECK_EQ_U64(test, between(DEC_05_NOON - 1, DEC_05_NOON), 1);
    CHECK_EQ_U64(test, between(DEC_05_NOON, DEC_05_NOON + 1), 0);
    CHECK_EQ_U64(test, between(DEC_04_NOON - 1, DEC_04_NOON), 0);
    CHECK_EQ_U64(test, between(DEC_04_NOON - 1, DEC_04_NOON + 1), 1);
}

static void t_an_end_exactly_at_noon_stays_on_one_night(ctest_t *test) {
    CHECK(test, open_with(1, DEC_04_2200, DEC_05_NOON));
    CHECK(test, money_venue_bench_event(2, DEC_04_2200, DEC_05_NOON + 1));
    CHECK_EQ_U64(test, on_night(NIGHT_DEC_04), 2);
    CHECK_EQ_U64(test, on_night(NIGHT_DEC_05), 1);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[0]), 2);
    CHECK_EQ_I64(test, money_venue_event_night(listed[0]), NIGHT_DEC_04);
}

static void t_a_start_exactly_at_the_end_of_the_range_is_outside(ctest_t *test) {
    CHECK(test, open_with(1, DEC_05_NOON, DEC_05_NOON + 2 * HOUR));
    CHECK_EQ_U64(test, between(DEC_04_NOON, DEC_05_NOON), 0);
    CHECK_EQ_U64(test, between(DEC_04_NOON, DEC_05_NOON + 1), 1);
    CHECK_EQ_U64(test, on_night(NIGHT_DEC_04), 0);
    CHECK_EQ_U64(test, on_night(NIGHT_DEC_05), 1);
}

static void t_a_zero_length_event_has_one_night(ctest_t *test) {
    CHECK(test, open_with(1, DEC_05_NOON - 1, DEC_05_NOON - 1));
    CHECK(test, money_venue_bench_event(2, DEC_05_NOON, DEC_05_NOON));
    CHECK_EQ_U64(test, on_night(NIGHT_DEC_04), 1);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[0]), 1);
    CHECK_EQ_U64(test, on_night(NIGHT_DEC_05), 1);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[0]), 2);
}

static void t_an_event_over_two_nights_is_on_both(ctest_t *test) {
    CHECK(test, open_with(1, DEC_04_2200, DEC_05_NOON + 10 * HOUR));
    CHECK_EQ_U64(test, on_night(NIGHT_DEC_04), 1);
    CHECK_EQ_U64(test, on_night(NIGHT_DEC_05), 1);
    CHECK_EQ_U64(test, on_night(NIGHT_DEC_05 + 1), 0);
    CHECK_EQ_U64(test, between(DEC_06_NOON - 1, DEC_06_NOON + HOUR), 1);
    CHECK_EQ_I64(test, money_venue_event_night(&money_venue_bench_state()->calendar.events[0]), NIGHT_DEC_04);
}

static void t_the_march_night_is_23_hours(ctest_t *test) {
    static const int64_t mar_28_noon = 1774692000, mar_29_noon = 1774774800;
    CHECK(test, open_with(1, mar_29_noon - 1, mar_29_noon - 1));
    CHECK(test, money_venue_bench_event(2, mar_29_noon, mar_29_noon));
    CHECK(test, money_venue_bench_event(3, mar_28_noon, mar_28_noon + 8 * HOUR));
    CHECK_EQ_I64(test, mar_29_noon - mar_28_noon, 23 * HOUR);
    CHECK_EQ_I64(test, money_venue_event_night(&money_venue_bench_state()->calendar.events[0]), NIGHT_MAR_28);
    CHECK_EQ_I64(test, money_venue_event_night(&money_venue_bench_state()->calendar.events[1]), NIGHT_MAR_29);
    CHECK_EQ_U64(test, on_night(NIGHT_MAR_28), 2);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[0]), 3);
    CHECK_EQ_U64(test, on_night(NIGHT_MAR_29), 1);
}

static void t_the_october_night_is_25_hours(ctest_t *test) {
    static const int64_t oct_24_noon = 1792832400, oct_25_noon = 1792922400;
    CHECK(test, open_with(1, oct_25_noon - 1, oct_25_noon - 1));
    CHECK(test, money_venue_bench_event(2, oct_25_noon, oct_25_noon + HOUR));
    CHECK_EQ_I64(test, oct_25_noon - oct_24_noon, 25 * HOUR);
    CHECK_EQ_I64(test, money_venue_event_night(&money_venue_bench_state()->calendar.events[0]), NIGHT_OCT_24);
    CHECK_EQ_I64(test, money_venue_event_night(&money_venue_bench_state()->calendar.events[1]), NIGHT_OCT_25);
    CHECK_EQ_U64(test, on_night(NIGHT_OCT_24), 1);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[0]), 1);
    CHECK_EQ_U64(test, on_night(NIGHT_OCT_25), 1);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[0]), 2);
}

static void t_entries_without_a_core_are_skipped(ctest_t *test) {
    CHECK(test, open_with(1, 50000, 60000));
    CHECK(test, money_venue_bench_text(MONEY_FOREIGN_CALENDAR_EVENT_NAMED, 2, "Draft Name"));
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_events, 2);
    CHECK_EQ_U64(test, between(-1000000, 1000000), 1);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[0]), 1);
    CHECK_EQ_I64(test, money_venue_event_night(&money_venue_bench_state()->calendar.events[1]), INT32_MIN);
    CHECK_EQ_I64(test, money_venue_event_night(NULL), INT32_MIN);
}

static void t_every_status_is_returned(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    for (unsigned index = 0; index < 5; index++) {
        calendar_event_set core = money_venue_bench_core(index + 1, DEC_04_2200, DEC_05_0600, 1);
        core.status = (uint8_t)index;
        CHECK(test, money_venue_bench_event_set(&core));
    }
    CHECK_EQ_U64(test, on_night(NIGHT_DEC_04), 5);
    for (unsigned index = 0; index < 5; index++) CHECK_EQ_U64(test, listed[index]->core.status, index);
}

static void t_order_is_start_then_id_bytes(ctest_t *test) {
    CHECK(test, open_with(3, DEC_04_2200, DEC_05_0600));
    CHECK(test, money_venue_bench_event(1, DEC_04_2200, DEC_05_0600));
    CHECK(test, money_venue_bench_event(4, DEC_04_2200 - HOUR, DEC_05_0600));
    CHECK(test, money_venue_bench_event(2, DEC_04_2200, DEC_05_0600));
    CHECK_EQ_U64(test, on_night(NIGHT_DEC_04), 4);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[0]), 4);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[1]), 1);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[2]), 2);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[3]), 3);
}

static void t_cap_keeps_the_first_in_order(ctest_t *test) {
    money_venue_span span = {.from_utc = DEC_04_NOON, .to_utc = DEC_05_NOON};
    CHECK(test, money_venue_bench_open());
    for (unsigned number = 6; number >= 1; number--) CHECK(test, money_venue_bench_event(number, DEC_04_2200 + number, DEC_05_0600));
    CHECK_EQ_U64(test, money_venue_events_between(money_venue_bench_state(), &span, listed, 2), 2);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[0]), 1);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[1]), 2);
    CHECK_EQ_U64(test, money_venue_events_between(money_venue_bench_state(), &span, listed, 1), 1);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[0]), 1);
}

static void t_bad_arguments_give_nothing(ctest_t *test) {
    money_venue_span span = {.from_utc = DEC_04_NOON, .to_utc = DEC_05_NOON};
    const money_venue_venue *calendar;
    CHECK(test, open_with(1, DEC_04_2200, DEC_05_0600));
    calendar = money_venue_bench_state();
    CHECK_EQ_U64(test, money_venue_events_between(NULL, &span, listed, 4), 0);
    CHECK_EQ_U64(test, money_venue_events_between(calendar, NULL, listed, 4), 0);
    CHECK_EQ_U64(test, money_venue_events_between(calendar, &span, NULL, 4), 0);
    CHECK_EQ_U64(test, money_venue_events_between(calendar, &span, listed, 0), 0);
    CHECK_EQ_U64(test, between(DEC_05_NOON, DEC_05_NOON), 0);
    CHECK_EQ_U64(test, between(DEC_05_NOON, DEC_04_NOON), 0);
    CHECK_EQ_U64(test, on_night(INT32_MAX), 0);
    CHECK_EQ_U64(test, on_night(INT32_MIN), 0);
}

CTEST_SUITE("money_venue_calendar_select",
            {"event_returns_used_entries_with_or_without_a_core", t_event_returns_used_entries_with_or_without_a_core},
            {"a_night_event_belongs_to_the_evening_it_starts", t_a_night_event_belongs_to_the_evening_it_starts},
            {"a_sale_after_the_event_finds_the_event_of_its_night", t_a_sale_after_the_event_finds_the_event_of_its_night},
            {"an_end_exactly_at_noon_stays_on_one_night", t_an_end_exactly_at_noon_stays_on_one_night},
            {"a_start_exactly_at_the_end_of_the_range_is_outside", t_a_start_exactly_at_the_end_of_the_range_is_outside},
            {"a_zero_length_event_has_one_night", t_a_zero_length_event_has_one_night},
            {"an_event_over_two_nights_is_on_both", t_an_event_over_two_nights_is_on_both},
            {"the_march_night_is_23_hours", t_the_march_night_is_23_hours},
            {"the_october_night_is_25_hours", t_the_october_night_is_25_hours},
            {"entries_without_a_core_are_skipped", t_entries_without_a_core_are_skipped},
            {"every_status_is_returned", t_every_status_is_returned},
            {"order_is_start_then_id_bytes", t_order_is_start_then_id_bytes},
            {"cap_keeps_the_first_in_order", t_cap_keeps_the_first_in_order},
            {"bad_arguments_give_nothing", t_bad_arguments_give_nothing})

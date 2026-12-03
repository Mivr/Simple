#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/shared/venue_money/tests/venue_money_bench.h"

enum { NIGHT = 20100, MONTH_FIRST = 20089, MONTH_NEXT = 20120 };

static bool add_device(uint8_t number, int32_t from_day, int32_t to_day, const char *label) {
    venue_money_bench_given_device given = {.device = number, .register_kind = BOOKS_REGISTER_DOOR,
                                      .mirror = BOOKS_MIRROR_NONE, .from_day = from_day, .to_day = to_day, .label = label};
    return venue_money_bench_device(&given) == EVTEST_OK;
}

static void t_the_month_constants_of_these_tests_are_month_firsts(ctest_t *test) {
    CHECK_EQ_I64(test, eutime_month_first(MONTH_FIRST), MONTH_FIRST);
    CHECK_EQ_I64(test, eutime_month_next(MONTH_FIRST), MONTH_NEXT);
    CHECK(test, NIGHT > MONTH_FIRST && NIGHT < MONTH_NEXT);
}

static void t_night_of_an_unknown_night_is_null(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK(test, venue_money_night_of(venue_money_bench_money(), NIGHT) == NULL);
    CHECK_EQ_I64(test, venue_money_bench_night(NIGHT, 1, 1), EVTEST_OK);
    CHECK(test, venue_money_night_of(venue_money_bench_money(), NIGHT) != NULL);
    CHECK(test, venue_money_night_of(venue_money_bench_money(), NIGHT + 1) == NULL);
    CHECK(test, venue_money_night_of(venue_money_bench_money(), NIGHT - 1) == NULL);
    CHECK(test, venue_money_night_of(NULL, NIGHT) == NULL);
}

static void t_night_final_follows_the_final_flag_of_the_fact(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK(test, !venue_money_night_final(venue_money_bench_money(), NIGHT));
    CHECK_EQ_I64(test, venue_money_bench_night(NIGHT, 0, 1), EVTEST_OK);
    CHECK(test, !venue_money_night_final(venue_money_bench_money(), NIGHT));
    CHECK_EQ_I64(test, venue_money_bench_night(NIGHT, 1, 1), EVTEST_OK);
    CHECK(test, venue_money_night_final(venue_money_bench_money(), NIGHT));
    CHECK(test, !venue_money_night_final(NULL, NIGHT));
}

static void t_hour_of_gives_the_door_and_bar_receipts_and_cents(ctest_t *test) {
    const venue_money_night *night;
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_I64(test, venue_money_bench_night(NIGHT, 1, 200), EVTEST_OK);
    night = venue_money_night_of(venue_money_bench_money(), NIGHT);
    CHECK_EQ_U64(test, venue_money_hour_of(night, VENUE_MONEY_LANE_DOOR, 5)->receipts, 205);
    CHECK_EQ_I64(test, venue_money_hour_of(night, VENUE_MONEY_LANE_DOOR, 5)->cents, 20500);
    CHECK_EQ_U64(test, venue_money_hour_of(night, VENUE_MONEY_LANE_BAR, 5)->receipts, 229);
    CHECK_EQ_I64(test, venue_money_hour_of(night, VENUE_MONEY_LANE_BAR, 23)->cents, 24700);
}

static void t_hour_of_past_the_lanes_or_the_hours_is_null(ctest_t *test) {
    const venue_money_night *night;
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_I64(test, venue_money_bench_night(NIGHT, 1, 1), EVTEST_OK);
    night = venue_money_night_of(venue_money_bench_money(), NIGHT);
    CHECK(test, venue_money_hour_of(night, 2, 0) == NULL);
    CHECK(test, venue_money_hour_of(night, 0, 24) == NULL);
    CHECK(test, venue_money_hour_of(night, UINT32_MAX, UINT32_MAX) == NULL);
    CHECK(test, venue_money_hour_of(NULL, 0, 0) == NULL);
}

static void t_device_of_zero_past_the_count_and_null_is_null(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK(test, venue_money_device_of(venue_money_bench_money(), 1) == NULL);
    CHECK(test, add_device(1, 20000, 0, "Door"));
    CHECK(test, venue_money_device_of(venue_money_bench_money(), 1) != NULL);
    CHECK(test, venue_money_device_of(venue_money_bench_money(), 0) == NULL);
    CHECK(test, venue_money_device_of(venue_money_bench_money(), 2) == NULL);
    CHECK(test, venue_money_device_of(venue_money_bench_money(), 255) == NULL);
    CHECK(test, venue_money_device_of(NULL, 1) == NULL);
}

static void t_a_device_is_active_in_the_months_of_its_days(ctest_t *test) {
    const venue_money_money *state;
    CHECK(test, venue_money_bench_open());
    CHECK(test, add_device(1, MONTH_FIRST + 10, MONTH_FIRST + 15, "Door"));
    state = venue_money_bench_money();
    CHECK(test, venue_money_device_active(state, 1, MONTH_FIRST));
    CHECK(test, !venue_money_device_active(state, 1, MONTH_NEXT));
    CHECK(test, !venue_money_device_active(state, 1, MONTH_FIRST - 31));
}

static void t_a_device_with_no_end_day_stays_active(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK(test, add_device(1, MONTH_FIRST, 0, "Door"));
    CHECK(test, venue_money_device_active(venue_money_bench_money(), 1, MONTH_FIRST));
    CHECK(test, venue_money_device_active(venue_money_bench_money(), 1, MONTH_NEXT));
    CHECK(test, venue_money_device_active(venue_money_bench_money(), 1, MONTH_NEXT + 365));
}

static void t_a_device_ending_on_the_first_of_a_month_is_active_in_it(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK(test, add_device(1, MONTH_FIRST - 40, MONTH_FIRST, "Door"));
    CHECK(test, venue_money_device_active(venue_money_bench_money(), 1, MONTH_FIRST));
    CHECK(test, !venue_money_device_active(venue_money_bench_money(), 1, MONTH_NEXT));
}

static void t_a_day_that_is_not_a_month_first_is_not_active(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK(test, add_device(1, MONTH_FIRST - 40, 0, "Door"));
    CHECK(test, !venue_money_device_active(venue_money_bench_money(), 1, MONTH_FIRST + 1));
    CHECK(test, !venue_money_device_active(venue_money_bench_money(), 1, 0));
    CHECK(test, !venue_money_device_active(venue_money_bench_money(), 1, INT32_MIN));
    CHECK(test, !venue_money_device_active(venue_money_bench_money(), 1, INT32_MAX));
    CHECK(test, !venue_money_device_active(venue_money_bench_money(), 2, MONTH_FIRST));
    CHECK(test, !venue_money_device_active(NULL, 1, MONTH_FIRST));
}

static void t_the_label_is_read_up_to_its_length(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK(test, add_device(1, 20000, 0, "Bar till"));
    core_str_t label = venue_money_device_label(venue_money_device_of(venue_money_bench_money(), 1));
    CHECK_EQ_U64(test, label.len, 8);
    CHECK_EQ_MEM(test, label.ptr, 8, "Bar till", 8);
    CHECK_EQ_U64(test, venue_money_device_label(NULL).len, 0);
}

static void t_counts_are_the_stored_counts_up_to_the_arrays(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_U64(test, venue_money_night_count(venue_money_bench_money()), 0);
    CHECK_EQ_U64(test, venue_money_device_count(venue_money_bench_money()), 0);
    CHECK_EQ_I64(test, venue_money_bench_night(NIGHT, 1, 1), EVTEST_OK);
    CHECK(test, add_device(1, 20000, 0, "Door"));
    CHECK_EQ_U64(test, venue_money_night_count(venue_money_bench_money()), 1);
    CHECK_EQ_U64(test, venue_money_device_count(venue_money_bench_money()), 1);
    CHECK_EQ_U64(test, venue_money_night_count(NULL), 0);
    CHECK_EQ_U64(test, venue_money_device_count(NULL), 0);
}

CTEST_SUITE("venue_money_select",
    {"the_month_constants_of_these_tests_are_month_firsts", t_the_month_constants_of_these_tests_are_month_firsts},
    {"night_of_an_unknown_night_is_null", t_night_of_an_unknown_night_is_null},
    {"night_final_follows_the_final_flag_of_the_fact", t_night_final_follows_the_final_flag_of_the_fact},
    {"hour_of_gives_the_door_and_bar_receipts_and_cents", t_hour_of_gives_the_door_and_bar_receipts_and_cents},
    {"hour_of_past_the_lanes_or_the_hours_is_null", t_hour_of_past_the_lanes_or_the_hours_is_null},
    {"device_of_zero_past_the_count_and_null_is_null", t_device_of_zero_past_the_count_and_null_is_null},
    {"a_device_is_active_in_the_months_of_its_days", t_a_device_is_active_in_the_months_of_its_days},
    {"a_device_with_no_end_day_stays_active", t_a_device_with_no_end_day_stays_active},
    {"a_device_ending_on_the_first_of_a_month_is_active_in_it", t_a_device_ending_on_the_first_of_a_month_is_active_in_it},
    {"a_day_that_is_not_a_month_first_is_not_active", t_a_day_that_is_not_a_month_first_is_not_active},
    {"the_label_is_read_up_to_its_length", t_the_label_is_read_up_to_its_length},
    {"counts_are_the_stored_counts_up_to_the_arrays", t_counts_are_the_stored_counts_up_to_the_arrays})

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/shared/venue_money/tests/venue_money_bench.h"

enum { NIGHT = 20100 };

static venue_money_money before;

static void start_with_a_night_and_a_device(void) {
    venue_money_bench_given_device till = {.device = 1, .register_kind = BOOKS_REGISTER_DOOR, .mirror = BOOKS_MIRROR_POS,
                                     .from_day = 20000, .to_day = 0, .label = "Door"};
    venue_money_bench_open();
    venue_money_bench_night(NIGHT, 1, 10);
    venue_money_bench_device(&till);
    before = *venue_money_bench_money();
}

static bool unchanged_but_rejected(uint32_t rejected) {
    static venue_money_money expected;
    memcpy(&expected, &before, sizeof expected);
    expected.n_rejected = before.n_rejected + rejected;
    return memcmp(venue_money_bench_money(), &expected, sizeof expected) == 0;
}

static evtest_rc fold_night_of(int32_t night) {
    venue_money_bench_given_figures figures = {.night = night, .source = MONEY_SOURCE_RECEIPTS, .final = 1, .seed = 1};
    return venue_money_bench_figures(&figures);
}

static void t_a_night_outside_the_range_is_counted_and_changes_nothing(ctest_t *test) {
    static const int32_t nights[] = {VENUE_MONEY_NIGHT_MIN - 1, VENUE_MONEY_NIGHT_MAX + 1, 0, -1, INT32_MIN, INT32_MAX};
    start_with_a_night_and_a_device();
    for (uint32_t index = 0; index < sizeof nights / sizeof nights[0]; index++) {
        CHECK_EQ_I64(test, fold_night_of(nights[index]), EVTEST_OK);
    }
    CHECK(test, unchanged_but_rejected(6));
}

static void t_the_first_and_the_last_night_of_the_range_are_stored(ctest_t *test) {
    start_with_a_night_and_a_device();
    CHECK_EQ_I64(test, fold_night_of(VENUE_MONEY_NIGHT_MIN), EVTEST_OK);
    CHECK_EQ_I64(test, fold_night_of(VENUE_MONEY_NIGHT_MAX), EVTEST_OK);
    CHECK(test, venue_money_night_of(venue_money_bench_money(), VENUE_MONEY_NIGHT_MIN) != NULL);
    CHECK(test, venue_money_night_of(venue_money_bench_money(), VENUE_MONEY_NIGHT_MAX) != NULL);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_nights, 3);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_rejected, 0);
}

static void t_an_hour_count_that_is_not_48_is_counted_and_changes_nothing(ctest_t *test) {
    venue_money_hour hours[MONEY_FIGURE_HOURS + 1] = {{0}};
    money_sales_night_figures few = {.night = NIGHT + 1, .source = 1, .final = 1, .hours = MONEY_FIGURE_HOURS - 1};
    money_sales_night_figures many = {.night = NIGHT + 1, .source = 1, .final = 1, .hours = MONEY_FIGURE_HOURS + 1};
    money_sales_night_figures none = {.night = NIGHT + 1, .source = 1, .final = 1, .hours = 0};
    start_with_a_night_and_a_device();
    CHECK_EQ_I64(test, venue_money_bench_figures_raw(&few, hours, 47 * sizeof hours[0], true), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_figures_raw(&many, hours, 49 * sizeof hours[0], true), EVTEST_INVALID);
    CHECK_EQ_I64(test, venue_money_bench_figures_raw(&none, hours, 0, true), EVTEST_OK);
    CHECK(test, unchanged_but_rejected(2));
}

static void t_a_tail_that_does_not_hold_the_hours_is_not_a_record(ctest_t *test) {
    venue_money_hour hours[MONEY_FIGURE_HOURS] = {{0}};
    money_sales_night_figures claimed = {.night = NIGHT + 1, .source = 1, .final = 1, .hours = MONEY_FIGURE_HOURS};
    start_with_a_night_and_a_device();
    CHECK_EQ_I64(test, venue_money_bench_figures_raw(&claimed, hours, 47 * sizeof hours[0], true), EVTEST_INVALID);
    CHECK_EQ_I64(test, venue_money_bench_figures_raw(&claimed, hours, 47 * sizeof hours[0] + 3, true), EVTEST_INVALID);
    CHECK(test, unchanged_but_rejected(0));
}

static void t_extreme_stored_amounts_and_flags_are_kept_as_stored(ctest_t *test) {
    venue_money_hour hours[MONEY_FIGURE_HOURS];
    money_sales_night_figures fixed = {.night = NIGHT + 2, .source = 255, .final = 255, .hours = MONEY_FIGURE_HOURS};
    const venue_money_night *night;
    for (uint32_t index = 0; index < MONEY_FIGURE_HOURS; index++) {
        hours[index] = (venue_money_hour){.receipts = UINT16_MAX, .reserved = 0, .cents = index % 2u ? INT32_MIN : INT32_MAX};
    }
    start_with_a_night_and_a_device();
    CHECK_EQ_I64(test, venue_money_bench_figures_raw(&fixed, hours, sizeof hours, true), EVTEST_OK);
    night = venue_money_night_of(venue_money_bench_money(), NIGHT + 2);
    CHECK(test, night != NULL);
    CHECK_EQ_U64(test, night->source, 255);
    CHECK(test, venue_money_night_final(venue_money_bench_money(), NIGHT + 2));
    CHECK_EQ_I64(test, night->hours[0][0].cents, INT32_MAX);
    CHECK_EQ_I64(test, night->hours[0][1].cents, INT32_MIN);
    CHECK_EQ_U64(test, night->hours[1][23].receipts, UINT16_MAX);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_rejected, 0);
}

static void t_a_device_number_outside_its_range_is_counted_and_changes_nothing(ctest_t *test) {
    books_fiscal_device_set zero = {.device = 0, .serial_len = 1, .label_len = 1};
    books_fiscal_device_set high = {.device = 9, .serial_len = 1, .label_len = 1};
    books_fiscal_device_set far = {.device = 255, .serial_len = 1, .label_len = 1};
    books_fiscal_device_set gap = {.device = 3, .serial_len = 1, .label_len = 1};
    start_with_a_night_and_a_device();
    CHECK_EQ_I64(test, venue_money_bench_device_raw(&zero, true), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_device_raw(&high, true), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_device_raw(&far, true), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_device_raw(&gap, true), EVTEST_OK);
    CHECK(test, unchanged_but_rejected(4));
}

static void t_a_device_text_past_its_array_is_counted_and_changes_nothing(ctest_t *test) {
    books_fiscal_device_set serial = {.device = 1, .serial_len = 17, .label_len = 1};
    books_fiscal_device_set memory = {.device = 1, .serial_len = 1, .memory_len = 17, .label_len = 1};
    books_fiscal_device_set label = {.device = 1, .serial_len = 1, .label_len = 255};
    start_with_a_night_and_a_device();
    CHECK_EQ_I64(test, venue_money_bench_device_raw(&serial, true), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_device_raw(&memory, true), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_device_raw(&label, true), EVTEST_OK);
    CHECK(test, unchanged_but_rejected(3));
}

static void t_a_stored_label_length_is_read_up_to_the_array(ctest_t *test) {
    const venue_money_device *device;
    start_with_a_night_and_a_device();
    venue_money_bench_money_to_change()->device[0].label_len = 255;
    device = venue_money_device_of(venue_money_bench_money(), 1);
    CHECK_EQ_U64(test, venue_money_device_label(device).len, VENUE_MONEY_LABEL_MAX);
}

CTEST_SUITE("venue_money_range",
    {"a_night_outside_the_range_is_counted_and_changes_nothing", t_a_night_outside_the_range_is_counted_and_changes_nothing},
    {"the_first_and_the_last_night_of_the_range_are_stored", t_the_first_and_the_last_night_of_the_range_are_stored},
    {"an_hour_count_that_is_not_48_is_counted_and_changes_nothing",
     t_an_hour_count_that_is_not_48_is_counted_and_changes_nothing},
    {"a_tail_that_does_not_hold_the_hours_is_not_a_record", t_a_tail_that_does_not_hold_the_hours_is_not_a_record},
    {"extreme_stored_amounts_and_flags_are_kept_as_stored", t_extreme_stored_amounts_and_flags_are_kept_as_stored},
    {"a_device_number_outside_its_range_is_counted_and_changes_nothing",
     t_a_device_number_outside_its_range_is_counted_and_changes_nothing},
    {"a_device_text_past_its_array_is_counted_and_changes_nothing",
     t_a_device_text_past_its_array_is_counted_and_changes_nothing},
    {"a_stored_label_length_is_read_up_to_the_array", t_a_stored_label_length_is_read_up_to_the_array})

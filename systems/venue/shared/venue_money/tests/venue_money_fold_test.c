#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/venue/shared/venue_money/tests/venue_money_bench.h"

enum { NIGHT = 20100, OTHER_NIGHT = 20101 };

static venue_money_money before;

static bool unchanged(void) {
    return memcmp(&before, venue_money_bench_money(), sizeof before) == 0;
}

static void start_with_one_night(void) {
    venue_money_bench_open();
    venue_money_bench_night(NIGHT, 1, 10);
    before = *venue_money_bench_money();
}

static void t_a_night_figures_fact_stores_the_night(ctest_t *test) {
    const venue_money_night *night;
    venue_money_bench_given_figures figures = {.night = NIGHT, .source = MONEY_SOURCE_TOTALS, .final = 1, .seed = 7};
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_I64(test, venue_money_bench_figures(&figures), EVTEST_OK);
    night = venue_money_night_of(venue_money_bench_money(), NIGHT);
    CHECK(test, night != NULL);
    CHECK_EQ_I64(test, night->night, NIGHT);
    CHECK_EQ_U64(test, night->source, MONEY_SOURCE_TOTALS);
    CHECK_EQ_U64(test, night->final, 1);
    CHECK_EQ_U64(test, night->reserved[0] | night->reserved[1], 0);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_nights, 1);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_rejected, 0);
}

static void t_a_night_figures_fact_keeps_the_door_hours_before_the_bar_hours(ctest_t *test) {
    const venue_money_night *night;
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_I64(test, venue_money_bench_night(NIGHT, 0, 100), EVTEST_OK);
    night = venue_money_night_of(venue_money_bench_money(), NIGHT);
    CHECK_EQ_U64(test, night->hours[VENUE_MONEY_LANE_DOOR][0].receipts, 100);
    CHECK_EQ_I64(test, night->hours[VENUE_MONEY_LANE_DOOR][0].cents, 10000);
    CHECK_EQ_U64(test, night->hours[VENUE_MONEY_LANE_DOOR][23].receipts, 123);
    CHECK_EQ_U64(test, night->hours[VENUE_MONEY_LANE_BAR][0].receipts, 124);
    CHECK_EQ_I64(test, night->hours[VENUE_MONEY_LANE_BAR][23].cents, 14700);
}

static void t_night_figures_replace_the_night(ctest_t *test) {
    const venue_money_night *night;
    venue_money_bench_given_figures second = {.night = NIGHT, .source = MONEY_SOURCE_TOTALS, .final = 0, .seed = 500};
    start_with_one_night();
    CHECK_EQ_I64(test, venue_money_bench_night(OTHER_NIGHT, 0, 20), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_figures(&second), EVTEST_OK);
    night = venue_money_night_of(venue_money_bench_money(), NIGHT);
    CHECK_EQ_U64(test, night->source, MONEY_SOURCE_TOTALS);
    CHECK_EQ_U64(test, night->final, 0);
    CHECK_EQ_U64(test, night->hours[0][0].receipts, 500);
    CHECK_EQ_U64(test, night->hours[1][23].receipts, 547);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_nights, 2);
    CHECK_EQ_U64(test, venue_money_night_of(venue_money_bench_money(), OTHER_NIGHT)->hours[0][0].receipts, 20);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_rejected, 0);
}

static void t_nights_are_kept_in_order_of_the_night(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_I64(test, venue_money_bench_night(NIGHT + 2, 1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_night(NIGHT, 1, 2), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_night(NIGHT + 1, 1, 3), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_night_at(venue_money_bench_money(), 0)->night, NIGHT);
    CHECK_EQ_I64(test, venue_money_night_at(venue_money_bench_money(), 1)->night, NIGHT + 1);
    CHECK_EQ_I64(test, venue_money_night_at(venue_money_bench_money(), 2)->night, NIGHT + 2);
    CHECK_EQ_U64(test, venue_money_night_at(venue_money_bench_money(), 1)->hours[0][0].receipts, 3);
}

static void t_a_device_set_fact_stores_the_device(ctest_t *test) {
    const venue_money_device *device;
    venue_money_bench_given_device given = {.device = 1, .register_kind = BOOKS_REGISTER_BAR, .mirror = BOOKS_MIRROR_NONE,
                                      .from_day = 20000, .to_day = 0, .label = "Bar till"};
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_I64(test, venue_money_bench_device(&given), EVTEST_OK);
    device = venue_money_device_of(venue_money_bench_money(), 1);
    CHECK(test, device != NULL);
    CHECK_EQ_U64(test, device->device, 1);
    CHECK_EQ_U64(test, device->register_kind, BOOKS_REGISTER_BAR);
    CHECK_EQ_U64(test, device->mirror, BOOKS_MIRROR_NONE);
    CHECK_EQ_I64(test, device->from_day, 20000);
    CHECK_EQ_I64(test, device->to_day, 0);
    CHECK_EQ_U64(test, device->serial_len, 6);
    CHECK_EQ_MEM(test, device->serial, 6, "SN0001", 6);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_devices, 1);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_rejected, 0);
}

static void t_a_device_set_fact_replaces_the_device_and_the_next_one_is_added(ctest_t *test) {
    venue_money_bench_given_device first = {.device = 1, .register_kind = BOOKS_REGISTER_DOOR, .mirror = BOOKS_MIRROR_POS,
                                      .from_day = 20000, .to_day = 0, .label = "Door till"};
    venue_money_bench_given_device again = {.device = 1, .register_kind = BOOKS_REGISTER_BAR, .mirror = BOOKS_MIRROR_NONE,
                                      .from_day = 20010, .to_day = 20200, .label = "Bar till"};
    venue_money_bench_given_device second = {.device = 2, .register_kind = BOOKS_REGISTER_DOOR, .mirror = BOOKS_MIRROR_NONE,
                                       .from_day = 20300, .to_day = 0, .label = "Spare"};
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_I64(test, venue_money_bench_device(&first), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_device(&again), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_device(&second), EVTEST_OK);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_devices, 2);
    CHECK_EQ_U64(test, venue_money_device_of(venue_money_bench_money(), 1)->register_kind, BOOKS_REGISTER_BAR);
    CHECK_EQ_I64(test, venue_money_device_of(venue_money_bench_money(), 1)->to_day, 20200);
    CHECK_EQ_U64(test, venue_money_device_of(venue_money_bench_money(), 2)->label_len, 5);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_rejected, 0);
}

static void t_a_fact_the_module_does_not_fold_changes_nothing(ctest_t *test) {
    notify_opened opened = {.kind = 1};
    start_with_one_night();
    CHECK_EQ_I64(test, venue_money_bench_fold(VENUE_FOREIGN_NOTIFY_OPENED, &opened, sizeof opened, true), EVTEST_OK);
    CHECK(test, unchanged());
}

CTEST_SUITE("venue_money_fold",
    {"a_night_figures_fact_stores_the_night", t_a_night_figures_fact_stores_the_night},
    {"a_night_figures_fact_keeps_the_door_hours_before_the_bar_hours",
     t_a_night_figures_fact_keeps_the_door_hours_before_the_bar_hours},
    {"night_figures_replace_the_night", t_night_figures_replace_the_night},
    {"nights_are_kept_in_order_of_the_night", t_nights_are_kept_in_order_of_the_night},
    {"a_device_set_fact_stores_the_device", t_a_device_set_fact_stores_the_device},
    {"a_device_set_fact_replaces_the_device_and_the_next_one_is_added",
     t_a_device_set_fact_replaces_the_device_and_the_next_one_is_added},
    {"a_fact_the_module_does_not_fold_changes_nothing", t_a_fact_the_module_does_not_fold_changes_nothing})

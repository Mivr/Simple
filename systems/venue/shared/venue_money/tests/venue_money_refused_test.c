#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/shared/venue_money/tests/venue_money_bench.h"

enum { NIGHT = 20100 };

static const venue_money_bench_given_device till = {.device = 1, .register_kind = BOOKS_REGISTER_BAR,
                                              .mirror = BOOKS_MIRROR_NONE, .from_day = 20000, .to_day = 0,
                                              .label = "Bar till"};

static void t_a_refused_step_still_copies_the_fact(ctest_t *test) {
    venue_money_bench_given_figures figures = {.night = NIGHT, .source = MONEY_SOURCE_RECEIPTS, .final = 1, .seed = 9};
    CHECK(test, venue_money_bench_open());
    venue_money_bench_refusing(true);
    CHECK_EQ_I64(test, venue_money_bench_figures_step(&figures), EVTEST_REFUSED);
    CHECK(test, venue_money_night_of(venue_money_bench_money(), NIGHT) != NULL);
    CHECK(test, venue_money_night_final(venue_money_bench_money(), NIGHT));
    CHECK_EQ_U64(test, venue_money_night_of(venue_money_bench_money(), NIGHT)->hours[1][23].receipts, 56);
    CHECK_EQ_I64(test, venue_money_bench_device_step(&till), EVTEST_REFUSED);
    CHECK(test, venue_money_device_of(venue_money_bench_money(), 1) != NULL);
    CHECK_EQ_U64(test, venue_money_device_of(venue_money_bench_money(), 1)->register_kind, BOOKS_REGISTER_BAR);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_nights, 1);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_devices, 1);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_rejected, 0);
}

static void t_a_refused_step_changes_only_what_the_fact_carries(ctest_t *test) {
    static venue_money_money expected;
    venue_money_bench_given_figures figures = {.night = NIGHT, .source = MONEY_SOURCE_RECEIPTS, .final = 0, .seed = 3};
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_I64(test, venue_money_bench_night(NIGHT, 1, 4), EVTEST_OK);
    venue_money_bench_refusing(true);
    CHECK_EQ_I64(test, venue_money_bench_figures_step(&figures), EVTEST_REFUSED);
    venue_money_bench_refusing(false);
    memcpy(&expected, venue_money_bench_money(), sizeof expected);
    CHECK_EQ_I64(test, venue_money_bench_figures_step(&figures), EVTEST_OK);
    CHECK_EQ_MEM(test, venue_money_bench_money(), sizeof expected, &expected, sizeof expected);
}

static void t_a_step_that_is_not_refused_copies_the_fact(ctest_t *test) {
    venue_money_bench_given_figures figures = {.night = NIGHT, .source = MONEY_SOURCE_TOTALS, .final = 1, .seed = 1};
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_I64(test, venue_money_bench_figures_step(&figures), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_device_step(&till), EVTEST_OK);
    CHECK(test, venue_money_night_final(venue_money_bench_money(), NIGHT));
    CHECK(test, venue_money_device_of(venue_money_bench_money(), 1) != NULL);
}

static void t_a_refused_step_leaves_a_state_that_refolds_the_same(ctest_t *test) {
    static venue_money_money kept;
    venue_money_bench_given_figures figures = {.night = NIGHT, .source = MONEY_SOURCE_RECEIPTS, .final = 1, .seed = 9};
    CHECK(test, venue_money_bench_open());
    venue_money_bench_refusing(true);
    CHECK_EQ_I64(test, venue_money_bench_figures_step(&figures), EVTEST_REFUSED);
    memcpy(&kept, venue_money_bench_money(), sizeof kept);
    CHECK_EQ_I64(test, evtest_kit_refold(venue_money_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, venue_money_bench_money(), sizeof kept, &kept, sizeof kept);
}

CTEST_SUITE("venue_money_refused",
    {"a_refused_step_still_copies_the_fact", t_a_refused_step_still_copies_the_fact},
    {"a_refused_step_changes_only_what_the_fact_carries", t_a_refused_step_changes_only_what_the_fact_carries},
    {"a_step_that_is_not_refused_copies_the_fact", t_a_step_that_is_not_refused_copies_the_fact},
    {"a_refused_step_leaves_a_state_that_refolds_the_same", t_a_refused_step_leaves_a_state_that_refolds_the_same})

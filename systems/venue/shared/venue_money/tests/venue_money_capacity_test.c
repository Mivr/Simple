#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/shared/venue_money/tests/venue_money_bench.h"

enum { FIRST = 20000 };

static venue_money_money copy;
static venue_money_money again;

static void play_a_mixed_script(void) {
    venue_money_bench_given_device till = {.device = 1, .register_kind = BOOKS_REGISTER_DOOR, .mirror = BOOKS_MIRROR_NONE,
                                     .from_day = 20000, .to_day = 0, .label = "Door"};
    venue_money_bench_given_device bar = {.device = 2, .register_kind = BOOKS_REGISTER_BAR, .mirror = BOOKS_MIRROR_POS,
                                    .from_day = 20010, .to_day = 20400, .label = "Bar"};
    venue_money_bench_night(FIRST + 3, 0, 3);
    venue_money_bench_device(&till);
    venue_money_bench_night(FIRST + 1, 1, 1);
    venue_money_bench_night(FIRST + 3, 1, 33);
    venue_money_bench_device(&bar);
    venue_money_bench_night(0, 1, 9);
    venue_money_bench_night(FIRST + 2, 1, 2);
    till.to_day = 20500;
    venue_money_bench_device(&till);
}

static void t_a_full_year_of_nights_fits(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_I64(test, venue_money_bench_fill_nights(VENUE_MONEY_NIGHTS_CAP), EVTEST_OK);
    CHECK_EQ_U64(test, venue_money_night_count(venue_money_bench_money()), VENUE_MONEY_NIGHTS_CAP);
    CHECK(test, venue_money_night_final(venue_money_bench_money(), FIRST));
    CHECK(test, venue_money_night_final(venue_money_bench_money(), FIRST + VENUE_MONEY_NIGHTS_CAP - 1));
    CHECK_EQ_U64(test, venue_money_bench_money()->n_rejected, 0);
}

static void t_the_next_night_of_a_full_state_is_counted_not_applied(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_I64(test, venue_money_bench_fill_nights(VENUE_MONEY_NIGHTS_CAP), EVTEST_OK);
    copy = *venue_money_bench_money();
    CHECK_EQ_I64(test, venue_money_bench_night(FIRST + VENUE_MONEY_NIGHTS_CAP, 1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_night(FIRST - 1, 1, 1), EVTEST_OK);
    copy.n_rejected += 2;
    CHECK_EQ_MEM(test, venue_money_bench_money(), sizeof copy, &copy, sizeof copy);
}

static void t_a_night_already_held_is_replaced_in_a_full_state(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_I64(test, venue_money_bench_fill_nights(VENUE_MONEY_NIGHTS_CAP), EVTEST_OK);
    CHECK_EQ_I64(test, venue_money_bench_night(FIRST + 500, 0, 4000), EVTEST_OK);
    CHECK_EQ_U64(test, venue_money_night_of(venue_money_bench_money(), FIRST + 500)->hours[0][0].receipts, 4000);
    CHECK(test, !venue_money_night_final(venue_money_bench_money(), FIRST + 500));
    CHECK_EQ_U64(test, venue_money_night_count(venue_money_bench_money()), VENUE_MONEY_NIGHTS_CAP);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_rejected, 0);
}

static void t_nights_arriving_from_the_newest_stay_in_order(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    for (int32_t index = 299; index >= 0; index--) {
        CHECK_EQ_I64(test, venue_money_bench_night(FIRST + index, 1, 1), EVTEST_OK);
    }
    for (uint32_t index = 0; index < 300; index++) {
        CHECK_EQ_I64(test, venue_money_night_at(venue_money_bench_money(), index)->night, FIRST + (int32_t)index);
    }
}

static void t_eight_devices_fit_and_the_ninth_is_counted_not_applied(ctest_t *test) {
    venue_money_bench_given_device till = {.device = 1, .register_kind = BOOKS_REGISTER_DOOR, .mirror = BOOKS_MIRROR_POS,
                                     .from_day = 20000, .to_day = 0, .label = "Till"};
    CHECK(test, venue_money_bench_open());
    for (uint8_t number = 1; number <= VENUE_MONEY_DEVICES_CAP; number++) {
        till.device = number;
        CHECK_EQ_I64(test, venue_money_bench_device(&till), EVTEST_OK);
    }
    CHECK_EQ_U64(test, venue_money_device_count(venue_money_bench_money()), VENUE_MONEY_DEVICES_CAP);
    till.device = 9;
    copy = *venue_money_bench_money();
    CHECK_EQ_I64(test, venue_money_bench_device(&till), EVTEST_OK);
    copy.n_rejected++;
    CHECK_EQ_MEM(test, venue_money_bench_money(), sizeof copy, &copy, sizeof copy);
}

static void t_the_rejected_count_saturates(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    venue_money_bench_money_to_change()->n_rejected = UINT32_MAX - 1u;
    CHECK_EQ_I64(test, venue_money_bench_night(0, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_rejected, UINT32_MAX);
    CHECK_EQ_I64(test, venue_money_bench_night(0, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_rejected, UINT32_MAX);
}

static void t_a_stored_count_past_the_arrays_changes_no_other_record(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK_EQ_I64(test, venue_money_bench_night(FIRST, 1, 1), EVTEST_OK);
    venue_money_bench_money_to_change()->n_nights = UINT32_MAX;
    venue_money_bench_money_to_change()->n_devices = UINT32_MAX;
    CHECK_EQ_I64(test, venue_money_bench_night(FIRST + 1, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, venue_money_bench_money()->n_rejected, 1);
    CHECK_EQ_U64(test, venue_money_night_count(venue_money_bench_money()), VENUE_MONEY_NIGHTS_CAP);
    CHECK_EQ_U64(test, venue_money_device_count(venue_money_bench_money()), VENUE_MONEY_DEVICES_CAP);
    CHECK(test, venue_money_night_at(venue_money_bench_money(), VENUE_MONEY_NIGHTS_CAP) == NULL);
    CHECK(test, venue_money_device_of(venue_money_bench_money(), VENUE_MONEY_DEVICES_CAP + 1) == NULL);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    play_a_mixed_script();
    copy = *venue_money_bench_money();
    CHECK_EQ_I64(test, evtest_kit_refold(venue_money_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, venue_money_bench_money(), sizeof copy, &copy, sizeof copy);
}

static void t_facts_applied_twice_give_the_same_state(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    play_a_mixed_script();
    copy = *venue_money_bench_money();
    CHECK_EQ_U64(test, copy.n_nights, 3);
    CHECK_EQ_U64(test, copy.n_devices, 2);
    CHECK_EQ_U64(test, copy.n_rejected, 1);
    play_a_mixed_script();
    again = *venue_money_bench_money();
    copy.n_rejected++;
    CHECK_EQ_MEM(test, &again, sizeof copy, &copy, sizeof copy);
}

CTEST_SUITE("venue_money_capacity",
    {"a_full_year_of_nights_fits", t_a_full_year_of_nights_fits},
    {"the_next_night_of_a_full_state_is_counted_not_applied", t_the_next_night_of_a_full_state_is_counted_not_applied},
    {"a_night_already_held_is_replaced_in_a_full_state", t_a_night_already_held_is_replaced_in_a_full_state},
    {"nights_arriving_from_the_newest_stay_in_order", t_nights_arriving_from_the_newest_stay_in_order},
    {"eight_devices_fit_and_the_ninth_is_counted_not_applied",
     t_eight_devices_fit_and_the_ninth_is_counted_not_applied},
    {"the_rejected_count_saturates", t_the_rejected_count_saturates},
    {"a_stored_count_past_the_arrays_changes_no_other_record", t_a_stored_count_past_the_arrays_changes_no_other_record},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state},
    {"facts_applied_twice_give_the_same_state", t_facts_applied_twice_give_the_same_state})

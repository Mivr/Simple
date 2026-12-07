#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/assign/tests/assign_bench.h"

static uint8_t refused_reason(evtest_rc result) {
    return result == EVTEST_OK ? assign_bench_reason() : 0xFE;
}

static void fill_entries(unsigned count) {
    for (unsigned index = 0; index < count; index++) {
        (void)assign_bench_row(BENCH_FAR_EVENT + index, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0);
    }
}

static void t_the_704th_entry_fits_and_then_every_new_row_is_refused(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK(test, assign_bench_link(2, 3) && assign_bench_commit_calendar());
    fill_entries(SHIFTS_EVENTS_CAP - 1);
    CHECK(test, !shifts_store_full(assign_bench_roster()));
    CHECK_EQ_U64(test, refused_reason(bench_assign(1, BENCH_BARMAN, 1, BENCH_ALEX)), 0);
    CHECK(test, shifts_store_full(assign_bench_roster()));
    CHECK_EQ_U64(test, refused_reason(bench_assign(2, BENCH_BARMAN, 1, BENCH_ALEX)), STAFF_SHIFT_REASON_FULL_EVENTS);
    CHECK_EQ_U64(test, refused_reason(assign_bench_add(2, BENCH_DOOR, 0)), STAFF_SHIFT_REASON_FULL_EVENTS);
    CHECK_EQ_U64(test, refused_reason(assign_bench_remove(2, BENCH_BARMAN, 1)), STAFF_SHIFT_REASON_FULL_EVENTS);
    CHECK_EQ_U64(test, refused_reason(bench_assign(1, BENCH_BARMAN, 2, BENCH_SAM)), 0);
    CHECK_EQ_U64(test, assign_bench_roster()->n_events, SHIFTS_EVENTS_CAP);
}

static void t_the_16th_shift_fits_and_the_17th_is_refused(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    for (unsigned index = 0; index < SHIFTS_PER_EVENT; index++) {
        CHECK_EQ_U64(test, refused_reason(assign_bench_add(2, BENCH_DOOR, 0)), 0);
    }
    CHECK_EQ_U64(test, assign_bench_entry(2)->n_rows, SHIFTS_PER_EVENT);
    CHECK_EQ_U64(test, refused_reason(assign_bench_add(2, BENCH_HOST, 0)), STAFF_SHIFT_REASON_FULL_EVENT);
}

static void sixteen_rows_with_one_open_default(void) {
    shifts_line twelve[1] = {{BENCH_BARMAN, 12, 0, 0}};
    shifts_line host[1] = {{BENCH_HOST, 1, 0, 0}};
    (void)assign_bench_defaults(3, twelve, 1, BENCH_NOW);
    for (uint8_t slot = 1; slot <= 12; slot++) (void)assign_bench_remove(1, BENCH_BARMAN, slot);
    for (unsigned count = 0; count < 4; count++) (void)assign_bench_add(1, BENCH_DOOR, 0);
    (void)assign_bench_defaults(3, host, 1, BENCH_NOW);
}

static void t_sixteen_rows_refuse_a_new_row_for_an_open_default(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    sixteen_rows_with_one_open_default();
    CHECK_EQ_U64(test, assign_bench_entry(1)->n_rows, SHIFTS_PER_EVENT);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_HOST, 1), 0);
    CHECK_EQ_U64(test, refused_reason(bench_assign(1, BENCH_HOST, 1, BENCH_ALEX)), STAFF_SHIFT_REASON_FULL_EVENT);
    CHECK_EQ_U64(test, refused_reason(assign_bench_remove(1, BENCH_HOST, 1)), STAFF_SHIFT_REASON_FULL_EVENT);
    CHECK_EQ_U64(test, refused_reason(assign_bench_add(1, BENCH_DOOR, 0)), STAFF_SHIFT_REASON_FULL_EVENT);
    CHECK_EQ_U64(test, refused_reason(bench_assign(1, BENCH_DOOR, 1, BENCH_ALEX)), 0);
}

static void t_a_new_slot_above_255_is_refused(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK(test, assign_bench_row(2, (shifts_place){BENCH_DOOR, 254}, STAFF_ROW_ADDED, 0));
    CHECK_EQ_U64(test, refused_reason(assign_bench_add(2, BENCH_DOOR, 0)), 0);
    CHECK_EQ_U64(test, bench_row_at(0).slot, 255);
    CHECK_EQ_U64(test, refused_reason(assign_bench_add(2, BENCH_DOOR, 0)), STAFF_SHIFT_REASON_FULL_EVENT);
    CHECK_EQ_U64(test, refused_reason(assign_bench_add(2, BENCH_HOST, 0)), 0);
}

CTEST_SUITE("assign_capacity",
    {"the_704th_entry_fits_and_then_every_new_row_is_refused", t_the_704th_entry_fits_and_then_every_new_row_is_refused},
    {"the_16th_shift_fits_and_the_17th_is_refused", t_the_16th_shift_fits_and_the_17th_is_refused},
    {"sixteen_rows_refuse_a_new_row_for_an_open_default", t_sixteen_rows_refuse_a_new_row_for_an_open_default},
    {"a_new_slot_above_255_is_refused", t_a_new_slot_above_255_is_refused})

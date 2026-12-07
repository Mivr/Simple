#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"

enum { FAR_EVENT = 1000 };

static shifts_shift shown[SHIFTS_PER_EVENT];

static bool fill_entries(unsigned count) {
    for (unsigned index = 0; index < count; index++) {
        if (!bench_row(FAR_EVENT + index, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0)) return false;
    }
    return true;
}

static bool answered_reason(uint8_t outcome, uint8_t reason, unsigned series) {
    bench_answer answer = {.tool = STAFF_TOOL_SET_DEFAULT_SHIFTS, .outcome = outcome, .reason = reason,
                           .series = series};
    return bench_is_answered(shifts_bench_count() - 1u, &answer);
}

static void t_the_32nd_position_fits_and_the_33rd_is_refused(ctest_t *test) {
    char name[16];
    CHECK(test, shifts_bench_scene());
    for (unsigned number = 5; number <= SHIFTS_POSITIONS_CAP; number++) {
        (void)snprintf(name, sizeof name, "position %u", number);
        CHECK_EQ_I64(test, bench_put_position(0, name, 100, true), EVTEST_OK);
        CHECK_EQ_U64(test, shifts_bench_kind(0), STAFF_SHIFTS_POSITION_SET);
    }
    CHECK(test, shifts_position_of(bench_roster(), 32) != NULL);
    CHECK_EQ_I64(test, bench_put_position(0, "one too many", 100, true), EVTEST_OK);
    CHECK(test, bench_is_rejected(0, STAFF_SHIFT_COMMAND_PUT_POSITION, STAFF_SHIFT_REASON_FULL_POSITIONS));
    CHECK_EQ_I64(test, bench_put_position(32, "renamed", 100, true), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_kind(0), STAFF_SHIFTS_POSITION_SET);
}

static void t_the_64th_series_fits_and_the_65th_is_refused(ctest_t *test) {
    shifts_line line[1] = {{BENCH_HOST, 1, 0, 0}};
    CHECK(test, shifts_bench_scene());
    for (unsigned series = 4; series <= 66; series++) CHECK(test, bench_defaults(series, line, 1, BENCH_NOW));
    CHECK_EQ_U64(test, bench_roster()->n_series, SHIFTS_SERIES_CAP);
    CHECK(test, bench_series(67));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, bench_put_defaults(67, line, 1, true), EVTEST_OK);
    CHECK(test, bench_is_rejected(0, STAFF_SHIFT_COMMAND_PUT_DEFAULTS, STAFF_SHIFT_REASON_FULL_SERIES));
    CHECK(test, answered_reason(STAFF_OUTCOME_REFUSED, STAFF_SHIFT_REASON_FULL_SERIES, 67));
    CHECK_EQ_I64(test, bench_put_defaults(3, line, 1, true), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_kind(0), STAFF_SHIFTS_DEFAULTS_SET);
    CHECK_EQ_U64(test, bench_roster()->n_series, SHIFTS_SERIES_CAP);
}

static void t_a_tick_freezes_nothing_while_the_store_is_full(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    CHECK(test, fill_entries(SHIFTS_EVENTS_CAP));
    CHECK(test, shifts_store_full(bench_roster()));
    CHECK_EQ_I64(test, shifts_bench_tick(shifts_bench_start(1) + 60), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 0);
    CHECK_EQ_U64(test, bench_roster()->n_rejected, 0);
    CHECK(test, bench_drop_row(FAR_EVENT, BENCH_DOOR, 1));
    CHECK(test, !shifts_store_full(bench_roster()));
    CHECK_EQ_I64(test, shifts_bench_tick(shifts_bench_start(1) + 60), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 1);
    CHECK_EQ_U64(test, shifts_bench_kind(0), STAFF_SHIFTS_EVENT_FROZEN);
}

static void t_a_set_of_12_shifts_fits_and_13_are_refused(ctest_t *test) {
    shifts_line lines[2] = {{BENCH_BARMAN, 12, 0, 0}, {BENCH_HOST, 1, 0, 0}};
    CHECK(test, shifts_bench_scene());
    CHECK_EQ_I64(test, bench_put_defaults(3, lines, 1, true), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_kind(0), STAFF_SHIFTS_DEFAULTS_SET);
    CHECK_EQ_U64(test, shifts_bench_view(1, shown, SHIFTS_PER_EVENT), 12);
    CHECK_EQ_I64(test, bench_put_defaults(3, lines, 2, true), EVTEST_OK);
    CHECK(test, bench_is_rejected(0, STAFF_SHIFT_COMMAND_PUT_DEFAULTS, STAFF_SHIFT_REASON_BAD_DEFAULTS));
    lines[0].count = 13;
    CHECK_EQ_I64(test, bench_put_defaults(3, lines, 1, true), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_kind(0), STAFF_SHIFTS_REJECTED);
    CHECK_EQ_U64(test, bench_roster()->series[0].n_heads, 12);
}

CTEST_SUITE("shifts_capacity",
    {"the_32nd_position_fits_and_the_33rd_is_refused", t_the_32nd_position_fits_and_the_33rd_is_refused},
    {"the_64th_series_fits_and_the_65th_is_refused", t_the_64th_series_fits_and_the_65th_is_refused},
    {"a_tick_freezes_nothing_while_the_store_is_full", t_a_tick_freezes_nothing_while_the_store_is_full},
    {"a_set_of_12_shifts_fits_and_13_are_refused", t_a_set_of_12_shifts_fits_and_13_are_refused})

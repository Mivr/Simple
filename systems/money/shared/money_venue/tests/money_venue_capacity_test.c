#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

enum { FAR_EVENT = 1000 };

static money_venue_shifts_shift shown[MONEY_VENUE_PER_EVENT];

static bool fill_entries(unsigned count) {
    for (unsigned index = 0; index < count; index++) {
        if (!money_venue_bench_row(FAR_EVENT + index, (money_venue_bench_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0)) return false;
    }
    return true;
}

static void t_the_32nd_position_fits_and_the_33rd_is_not_stored(ctest_t *test) {
    char name[16];
    CHECK(test, money_venue_bench_open());
    for (unsigned number = 1; number <= MONEY_VENUE_POSITIONS_CAP; number++) {
        (void)snprintf(name, sizeof name, "position %u", number);
        CHECK(test, money_venue_bench_position((uint8_t)number, name, 100));
    }
    CHECK(test, money_venue_position_of(money_venue_bench_state(), 32) != NULL);
    CHECK(test, money_venue_bench_position(33, "one too many", 100));
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_unapplied, 1);
}

static void t_the_64th_series_fits_and_the_65th_is_not_stored(ctest_t *test) {
    money_venue_line line[1] = {{BENCH_HOST, 1, 0, 0}};
    CHECK(test, money_venue_bench_open());
    for (unsigned series = 1; series <= MONEY_VENUE_SERIES_CAP; series++) CHECK(test, money_venue_bench_defaults(series, line, 1));
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_series, MONEY_VENUE_SERIES_CAP);
    CHECK(test, money_venue_bench_defaults(MONEY_VENUE_SERIES_CAP + 1u, line, 1));
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_unapplied, 1);
    CHECK(test, money_venue_bench_defaults(3, line, 0));
    CHECK(test, money_venue_bench_defaults(MONEY_VENUE_SERIES_CAP + 1u, line, 1));
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_series, MONEY_VENUE_SERIES_CAP);
}

static void t_the_704th_entry_fits_and_the_705th_is_not_stored(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, fill_entries(MONEY_VENUE_ROSTER_EVENTS_CAP));
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_events, MONEY_VENUE_ROSTER_EVENTS_CAP);
    CHECK(test, money_venue_bench_frozen(5000, 0, 1, 2));
    CHECK(test, money_venue_bench_held(5000) == NULL);
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_unapplied, 1);
    CHECK(test, money_venue_bench_drop_row(FAR_EVENT, (money_venue_bench_place){BENCH_DOOR, 1}));
    CHECK(test, money_venue_bench_frozen(5000, 0, 1, 2));
    CHECK(test, money_venue_bench_held(5000) != NULL);
}

static void t_a_set_of_12_shifts_fits_and_13_are_not_stored(ctest_t *test) {
    money_venue_line lines[2] = {{BENCH_BARMAN, 12, 0, 0}, {BENCH_HOST, 1, 0, 0}};
    CHECK(test, money_venue_bench_scene());
    CHECK(test, money_venue_bench_defaults(3, lines, 1));
    CHECK_EQ_U64(test, money_venue_bench_view(1, shown, MONEY_VENUE_PER_EVENT), 12);
    CHECK(test, money_venue_bench_defaults(3, lines, 2));
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_unapplied, 1);
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.series[0].n_heads, 12);
}

static void t_a_full_calendar_and_a_full_people_list_fit(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_fill_events(MONEY_VENUE_EVENTS_CAP));
    CHECK_EQ_I64(test, money_venue_bench_fill_people(PEOPLE_CAP), EVTEST_OK);
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_events, MONEY_VENUE_EVENTS_CAP);
    CHECK_EQ_U64(test, money_venue_person_count(money_venue_bench_state()), PEOPLE_CAP);
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_rejected, 0);
    CHECK_EQ_U64(test, money_venue_bench_state()->people.n_rejected, 0);
}

CTEST_SUITE("money_venue_capacity",
    {"the_32nd_position_fits_and_the_33rd_is_not_stored", t_the_32nd_position_fits_and_the_33rd_is_not_stored},
    {"the_64th_series_fits_and_the_65th_is_not_stored", t_the_64th_series_fits_and_the_65th_is_not_stored},
    {"the_704th_entry_fits_and_the_705th_is_not_stored", t_the_704th_entry_fits_and_the_705th_is_not_stored},
    {"a_set_of_12_shifts_fits_and_13_are_not_stored", t_a_set_of_12_shifts_fits_and_13_are_not_stored},
    {"a_full_calendar_and_a_full_people_list_fit", t_a_full_calendar_and_a_full_people_list_fit})

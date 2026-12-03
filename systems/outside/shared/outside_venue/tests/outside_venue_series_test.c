#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_venue/tests/outside_venue_bench.h"

static const outside_venue_series *listed[OUTSIDE_VENUE_SERIES_CAP + 1];

static const outside_venue_calendar *calendar(void) {
    return &outside_venue_bench_state()->calendar;
}

static const outside_venue_series *series_of(unsigned number) {
    uint8_t identity[OUTSIDE_VENUE_ID_BYTES];
    outside_venue_bench_series_id(identity, number);
    return outside_venue_series_of(outside_venue_bench_state(), identity);
}

static unsigned number_of(const outside_venue_series *entry) {
    return ((unsigned)entry->series_id[14] << 8) | entry->series_id[15];
}

static void t_series_set_stores_id_and_name(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_series(3, "Velvet Fridays"));
    CHECK_EQ_U64(test, calendar()->n_series, 1);
    CHECK(test, series_of(3) != NULL);
    if (series_of(3) == NULL) return;
    CHECK_EQ_STR(test, series_of(3)->name, "Velvet Fridays");
    CHECK(test, outside_venue_bench_series(3, "Velvet"));
    CHECK_EQ_U64(test, calendar()->n_series, 1);
    CHECK_EQ_STR(test, series_of(3)->name, "Velvet");
}

static void fold_long_series(unsigned number, const char *name) {
    unsigned char payload[128] = {0};
    calendar_put_series head = {.name_bytes = (uint16_t)strlen(name)};
    outside_venue_bench_series_id(head.series_id, number);
    memcpy(payload, &head, sizeof head);
    memcpy(payload + sizeof head, name, head.name_bytes);
    outside_venue_bench_fold_direct_at(OUTSIDE_FOREIGN_CALENDAR_SERIES_SET, payload, (uint32_t)sizeof head + head.name_bytes,
                                       BENCH_NOW * 1000000);
}

static void t_series_set_with_a_zero_id_or_a_long_name_is_counted(ctest_t *test) {
    char name[58];
    memset(name, 's', 57);
    name[57] = '\0';
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_series(0, "Nobody"));
    fold_long_series(2, name);
    CHECK_EQ_U64(test, calendar()->n_rejected, 2);
    CHECK_EQ_U64(test, calendar()->n_series, 0);
    CHECK(test, series_of(2) == NULL);
}

static void t_series_removed_clears_the_record_and_floors_the_count(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_series(3, "Three"));
    CHECK(test, outside_venue_bench_drop_series(4));
    CHECK_EQ_U64(test, calendar()->n_series, 1);
    CHECK(test, outside_venue_bench_drop_series(3));
    CHECK_EQ_U64(test, calendar()->n_series, 0);
    CHECK(test, series_of(3) == NULL);
    CHECK(test, outside_venue_bench_drop_series(0));
    CHECK_EQ_U64(test, calendar()->n_series, 0);
}

static void t_a_65th_series_is_counted_not_applied(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    for (unsigned number = 1; number <= OUTSIDE_VENUE_SERIES_CAP; number++) {
        CHECK(test, outside_venue_bench_series(number, "Series"));
    }
    CHECK(test, outside_venue_bench_series(OUTSIDE_VENUE_SERIES_CAP + 1u, "Series"));
    CHECK_EQ_U64(test, calendar()->n_series, OUTSIDE_VENUE_SERIES_CAP);
    CHECK_EQ_U64(test, calendar()->n_rejected, 1);
    CHECK(test, outside_venue_bench_series(1, "Renamed"));
    CHECK_EQ_STR(test, series_of(1)->name, "Renamed");
}

static void t_series_list_orders_by_name_then_id(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_series(5, "Quiet Mondays"));
    CHECK(test, outside_venue_bench_series(2, "Velvet Fridays"));
    CHECK(test, outside_venue_bench_series(7, "Quiet Mondays"));
    CHECK(test, outside_venue_bench_series(1, "Brass Sundays"));
    CHECK_EQ_U64(test, outside_venue_series_list(outside_venue_bench_state(), listed, 8), 4);
    CHECK_EQ_U64(test, number_of(listed[0]), 1);
    CHECK_EQ_U64(test, number_of(listed[1]), 5);
    CHECK_EQ_U64(test, number_of(listed[2]), 7);
    CHECK_EQ_U64(test, number_of(listed[3]), 2);
    CHECK_EQ_U64(test, outside_venue_series_list(outside_venue_bench_state(), listed, 1), 1);
    CHECK_EQ_U64(test, number_of(listed[0]), 1);
}

static void t_an_empty_series_list_answers_none(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK_EQ_U64(test, outside_venue_series_list(outside_venue_bench_state(), listed, 1), 0);
    CHECK(test, outside_venue_bench_series(1, "One"));
    CHECK_EQ_U64(test, outside_venue_series_list(NULL, listed, 1), 0);
    CHECK_EQ_U64(test, outside_venue_series_list(outside_venue_bench_state(), NULL, 1), 0);
    CHECK_EQ_U64(test, outside_venue_series_list(outside_venue_bench_state(), listed, 0), 0);
    CHECK(test, outside_venue_series_of(NULL, outside_venue_series_at(outside_venue_bench_state(), 0)->series_id) == NULL);
    CHECK(test, outside_venue_series_of(outside_venue_bench_state(), NULL) == NULL);
    CHECK(test, series_of(0) == NULL);
    CHECK(test, outside_venue_series_at(NULL, 0) == NULL);
    CHECK(test, outside_venue_series_at(outside_venue_bench_state(), OUTSIDE_VENUE_SERIES_CAP) == NULL);
    CHECK(test, outside_venue_series_at(outside_venue_bench_state(), 0) != NULL);
    CHECK(test, outside_venue_series_at(outside_venue_bench_state(), 1) == NULL);
}

CTEST_SUITE("outside_venue_series",
    {"series_set_stores_id_and_name", t_series_set_stores_id_and_name},
    {"series_set_with_a_zero_id_or_a_long_name_is_counted", t_series_set_with_a_zero_id_or_a_long_name_is_counted},
    {"series_removed_clears_the_record_and_floors_the_count", t_series_removed_clears_the_record_and_floors_the_count},
    {"a_65th_series_is_counted_not_applied", t_a_65th_series_is_counted_not_applied},
    {"series_list_orders_by_name_then_id", t_series_list_orders_by_name_then_id},
    {"an_empty_series_list_answers_none", t_an_empty_series_list_answers_none})

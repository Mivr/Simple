#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_venue/tests/outside_venue_bench.h"

static outside_venue_tally tally;

static const outside_venue_venue *state(void) {
    return outside_venue_bench_state();
}

static bool ask(unsigned resv, uint32_t change, uint8_t kind) {
    uint8_t fields = kind == RESERVATIONS_KIND_UPDATE ? RESERVATIONS_CHANGE_PARTY : RESERVATIONS_CHANGE_STATUS;
    reservations_requested request = outside_venue_bench_request(resv, change, kind, fields);
    if (kind == RESERVATIONS_KIND_BOOK) request.party = 2;
    return outside_venue_bench_requested(&request, NULL);
}

static void t_ids_and_counts_as_before(ctest_t *test) {
    uint8_t ids[4][16];
    uint8_t expected[16];
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_seed(300, "booth-1") && outside_venue_bench_seed(2, "booth-2"));
    CHECK_EQ_U64(test, ask(9, 1, RESERVATIONS_KIND_BOOK) && ask(2, 2, RESERVATIONS_KIND_UPDATE) && ask(300, 3, RESERVATIONS_KIND_CANCEL), 1);
    CHECK_EQ_U64(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_FAILED, 3, 0, "website: busy"), 1);
    outside_venue_counts(state(), &tally);
    CHECK_EQ_U64(test, tally.records, 2);
    CHECK_EQ_U64(test, tally.waiting, 2);
    CHECK_EQ_U64(test, tally.failed, 1);
    CHECK_EQ_U64(test, tally.bookings_waiting, 1);
    CHECK_EQ_U64(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, 1, 1, ""), 1);
    CHECK_EQ_U64(test, outside_venue_record_ids(state(), NULL, ids, 4), 3);
    outside_venue_bench_resv_id(expected, 2);
    CHECK_EQ_MEM(test, ids[0], 16, expected, 16);
    outside_venue_bench_resv_id(expected, 9);
    CHECK_EQ_MEM(test, ids[1], 16, expected, 16);
    outside_venue_bench_resv_id(expected, 300);
    CHECK_EQ_MEM(test, ids[2], 16, expected, 16);
    outside_venue_counts(state(), &tally);
    CHECK_EQ_U64(test, tally.records, 3);
    CHECK_EQ_U64(test, tally.waiting, 1);
    CHECK_EQ_U64(test, tally.bookings_waiting, 0);
}

static void t_counts_report_waiting_failed_and_bookings(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_seed(1, "booth-1") && outside_venue_bench_seed(2, "booth-2"));
    CHECK_EQ_U64(test, ask(3, 1, RESERVATIONS_KIND_BOOK) && ask(1, 2, RESERVATIONS_KIND_CANCEL) && ask(2, 3, RESERVATIONS_KIND_CANCEL), 1);
    CHECK_EQ_U64(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_FAILED, 3, 0, "website: busy"), 1);
    outside_venue_counts(state(), &tally);
    CHECK_EQ_U64(test, tally.records, 2);
    CHECK_EQ_U64(test, tally.waiting, 2);
    CHECK_EQ_U64(test, tally.failed, 1);
    CHECK_EQ_U64(test, tally.bookings_waiting, 1);
    outside_venue_counts(NULL, &tally);
    CHECK_EQ_U64(test, tally.records + tally.waiting + tally.failed + tally.bookings_waiting, 0);
    outside_venue_counts(state(), NULL);
}

static void t_a_failed_mark_ends_with_a_newer_change(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_seed(1, "booth-1"));
    CHECK_EQ_U64(test, ask(1, 1, RESERVATIONS_KIND_UPDATE), 1);
    CHECK_EQ_U64(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_FAILED, 1, 0, "website: busy"), 1);
    outside_venue_counts(state(), &tally);
    CHECK_EQ_U64(test, tally.failed, 1);
    CHECK_EQ_U64(test, ask(1, 2, RESERVATIONS_KIND_UPDATE), 1);
    outside_venue_counts(state(), &tally);
    CHECK_EQ_U64(test, tally.failed, 0);
    CHECK_EQ_U64(test, tally.waiting, 1);
}

static void t_record_ids_walk_the_mirror_in_byte_order(ctest_t *test) {
    uint8_t ids[2][16];
    uint8_t after[16];
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_seed(300, "booth-1") && outside_venue_bench_seed(2, "booth-2"));
    CHECK(test, outside_venue_bench_seed(40, "booth-3") && ask(1, 1, RESERVATIONS_KIND_BOOK));
    CHECK_EQ_U64(test, outside_venue_record_ids(state(), NULL, ids, 2), 2);
    outside_venue_bench_resv_id(after, 2);
    CHECK_EQ_MEM(test, ids[0], 16, after, 16);
    outside_venue_bench_resv_id(after, 40);
    CHECK_EQ_MEM(test, ids[1], 16, after, 16);
    CHECK_EQ_U64(test, outside_venue_record_ids(state(), after, ids, 2), 1);
    outside_venue_bench_resv_id(after, 300);
    CHECK_EQ_MEM(test, ids[0], 16, after, 16);
    CHECK_EQ_U64(test, outside_venue_record_ids(state(), after, ids, 2), 0);
    CHECK_EQ_U64(test, outside_venue_record_ids(state(), NULL, ids, 0), 0);
    CHECK_EQ_U64(test, outside_venue_record_ids(NULL, NULL, ids, 2), 0);
    CHECK_EQ_U64(test, outside_venue_record_ids(state(), NULL, NULL, 2), 0);
}

static void t_record_selectors_take_null_arguments(ctest_t *test) {
    uint8_t identity[16];
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_seed(1, "booth-1"));
    outside_venue_bench_resv_id(identity, 1);
    CHECK(test, outside_venue_record_of(NULL, identity) == NULL);
    CHECK(test, outside_venue_record_of(state(), NULL) == NULL);
    CHECK(test, outside_venue_record_of(state(), identity) != NULL);
    CHECK(test, outside_venue_record_at(NULL, 0) == NULL);
    CHECK(test, outside_venue_record_at(state(), OUTSIDE_VENUE_RECORDS_CAP) == NULL);
    CHECK(test, outside_venue_record_at(state(), 0) != NULL);
}

static void t_entry_selectors_take_null_arguments(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK_EQ_U64(test, ask(1, 1, RESERVATIONS_KIND_UPDATE), 1);
    CHECK(test, outside_venue_entry_of(NULL, 1) == NULL);
    CHECK(test, outside_venue_entry_of(state(), 0) == NULL);
    CHECK(test, outside_venue_entry_of(state(), 2) == NULL);
    CHECK(test, outside_venue_entry_of(state(), 1) != NULL);
}

CTEST_SUITE("outside_venue_counts",
    {"ids_and_counts_as_before", t_ids_and_counts_as_before},
    {"counts_report_waiting_failed_and_bookings", t_counts_report_waiting_failed_and_bookings},
    {"a_failed_mark_ends_with_a_newer_change", t_a_failed_mark_ends_with_a_newer_change},
    {"record_ids_walk_the_mirror_in_byte_order", t_record_ids_walk_the_mirror_in_byte_order},
    {"record_selectors_take_null_arguments", t_record_selectors_take_null_arguments},
    {"entry_selectors_take_null_arguments", t_entry_selectors_take_null_arguments})

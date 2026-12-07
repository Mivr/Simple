#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv_change/tests/resv_change_bench.h"

enum { SPREAD = 16 };

static resv_book preset;

static uint8_t booking_reason(unsigned number) {
    char table[RESERVATIONS_TABLE_BYTES + 1];
    bench_booking booking = {.event = 1, .party = 2, .name = "Mira Example"};
    (void)snprintf(table, sizeof table, "terrace-%u", number);
    booking.table = table;
    if (bench_book_request(&booking) != EVTEST_OK) return BENCH_NO_OUTPUT;
    return resv_change_bench_reason();
}

static uint8_t party_on(unsigned reservation) {
    bench_update update = {.reservation = reservation, .fields = RESERVATIONS_CHANGE_PARTY, .party = 5};
    if (bench_update_request(&update) != EVTEST_OK) return BENCH_NO_OUTPUT;
    return resv_change_bench_reason();
}

static uint8_t party_reason(unsigned index) {
    return party_on(1 + index % SPREAD);
}

static uint32_t forgotten_by(unsigned index) {
    if (party_reason(index) != 0 || resv_change_bench_outputs() != 3) return 0;
    return bench_forgotten(0);
}

static bool open_with_rows(unsigned rows) {
    return resv_change_bench_open() && bench_add_event(1, BENCH_EVENT_START, BENCH_EVENT_END) && bench_seed_many(1, rows);
}

static bool fill_changes(void) {
    for (unsigned index = 1; index <= RESV_ENTRIES_CAP; index++) {
        if (party_reason(index) != 0) return false;
    }
    return true;
}

static bool preset_book(void) {
    return evtest_kit_preset(resv_change_bench_kit(), "reservations.book", &preset, sizeof preset) == EVTEST_OK;
}

static void t_a_booking_is_full_when_records_and_waiting_bookings_fill_it(ctest_t *test) {
    CHECK(test, open_with_rows(RESV_RECORDS_CAP - 2));
    CHECK_EQ_U64(test, booking_reason(1), 0);
    CHECK_EQ_U64(test, booking_reason(2), 0);
    CHECK_EQ_U64(test, booking_reason(3), RESERVATIONS_REJECT_FULL);
    CHECK_EQ_U64(test, resv_change_bench_kind(0), RESERVATIONS_REJECTED);
    CHECK_EQ_I64(test, resv_change_bench_fail(1, "website: busy"), EVTEST_OK);
    CHECK_EQ_U64(test, booking_reason(4), 0);
}

static void t_booking_count_at_the_cap_from_a_stored_state_is_refused_full(ctest_t *test) {
    CHECK(test, bench_open_night());
    memcpy(&preset, resv_change_bench_book(), sizeof preset);
    preset.n_records = RESV_RECORDS_CAP;
    CHECK(test, preset_book());
    CHECK_EQ_U64(test, booking_reason(1), RESERVATIONS_REJECT_FULL);
    preset.n_records = UINT32_MAX;
    CHECK(test, preset_book());
    CHECK_EQ_U64(test, booking_reason(1), RESERVATIONS_REJECT_FULL);
    preset.n_records = RESV_RECORDS_CAP - 1;
    CHECK(test, preset_book());
    CHECK_EQ_U64(test, booking_reason(1), 0);
    CHECK_EQ_U64(test, booking_reason(2), RESERVATIONS_REJECT_FULL);
}

static void t_a_full_change_list_forgets_the_oldest_closed_change(ctest_t *test) {
    CHECK(test, open_with_rows(SPREAD));
    CHECK(test, fill_changes());
    CHECK_EQ_U64(test, resv_change_bench_book()->last_change, RESV_ENTRIES_CAP);
    CHECK_EQ_U64(test, party_reason(RESV_ENTRIES_CAP + 1), RESERVATIONS_REJECT_CHANGES_FULL);
    CHECK_EQ_I64(test, resv_change_bench_apply(5), EVTEST_OK);
    CHECK_EQ_I64(test, resv_change_bench_apply(3), EVTEST_OK);
    CHECK_EQ_I64(test, resv_change_bench_fail(7, "website: busy"), EVTEST_OK);
    CHECK_EQ_I64(test, resv_change_bench_fail(2, "website: busy"), EVTEST_OK);
    CHECK_EQ_U64(test, forgotten_by(RESV_ENTRIES_CAP + 2), 3);
    CHECK_EQ_U64(test, forgotten_by(RESV_ENTRIES_CAP + 3), 5);
    CHECK_EQ_U64(test, forgotten_by(RESV_ENTRIES_CAP + 4), 2);
    CHECK_EQ_U64(test, forgotten_by(RESV_ENTRIES_CAP + 5), 7);
    CHECK_EQ_U64(test, party_reason(RESV_ENTRIES_CAP + 6), RESERVATIONS_REJECT_CHANGES_FULL);
    CHECK_EQ_U64(test, resv_change_bench_book()->last_change, RESV_ENTRIES_CAP + 4);
    CHECK(test, resv_entry_of(resv_change_bench_book(), 3) == NULL);
}

static void t_the_forgotten_change_leaves_before_the_new_one_arrives(ctest_t *test) {
    CHECK(test, open_with_rows(SPREAD));
    CHECK(test, fill_changes());
    CHECK_EQ_I64(test, resv_change_bench_apply(9), EVTEST_OK);
    CHECK_EQ_U64(test, party_reason(1), 0);
    CHECK_EQ_U64(test, resv_change_bench_outputs(), 3);
    CHECK_EQ_U64(test, resv_change_bench_kind(0), RESERVATIONS_CHANGE_FORGOTTEN);
    CHECK_EQ_U64(test, resv_change_bench_kind(1), RESERVATIONS_REQUESTED);
    CHECK_EQ_U64(test, resv_change_bench_kind(2), RESERVATIONS_ANSWERED);
    CHECK_EQ_U64(test, bench_requested(1).change, RESV_ENTRIES_CAP + 1);
    CHECK(test, resv_entry_of(resv_change_bench_book(), 9) == NULL);
    CHECK(test, resv_entry_of(resv_change_bench_book(), RESV_ENTRIES_CAP + 1) != NULL);
}

static void t_a_forgotten_failed_change_takes_its_mark_along(ctest_t *test) {
    resv_view_row row;
    uint8_t identity[16];
    CHECK(test, open_with_rows(SPREAD + 1));
    resv_change_bench_id(identity, 1);
    CHECK_EQ_U64(test, party_reason(0), 0);
    CHECK_EQ_I64(test, resv_change_bench_fail(1, "website: busy"), EVTEST_OK);
    CHECK(test, resv_view(resv_change_bench_book(), identity, &row));
    CHECK_EQ_U64(test, row.mark, RESV_MARK_FAILED);
    for (unsigned index = 2; index <= RESV_ENTRIES_CAP; index++) CHECK_EQ_U64(test, party_on(2 + index % SPREAD), 0);
    CHECK(test, resv_view(resv_change_bench_book(), identity, &row));
    CHECK_EQ_U64(test, row.mark, RESV_MARK_FAILED);
    CHECK_EQ_U64(test, forgotten_by(1), 1);
    CHECK(test, resv_view(resv_change_bench_book(), identity, &row));
    CHECK_EQ_U64(test, row.mark, RESV_IN_SYNC);
    CHECK_EQ_U64(test, row.last_change, 0);
}

static void t_a_change_number_past_the_limit_is_refused_changes_full(ctest_t *test) {
    CHECK(test, bench_open_night());
    memcpy(&preset, resv_change_bench_book(), sizeof preset);
    preset.last_change = UINT32_MAX - 1u;
    CHECK(test, preset_book());
    CHECK_EQ_U64(test, party_reason(0), 0);
    CHECK_EQ_U64(test, bench_requested(0).change, UINT32_MAX);
    CHECK_EQ_U64(test, party_reason(0), RESERVATIONS_REJECT_CHANGES_FULL);
    CHECK_EQ_U64(test, resv_change_bench_book()->last_change, UINT32_MAX);
}

static void t_stored_changes_without_a_number_are_never_forgotten(ctest_t *test) {
    CHECK(test, bench_open_night());
    memcpy(&preset, resv_change_bench_book(), sizeof preset);
    for (size_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        preset.entries[index].state = RESV_ENTRY_APPLIED;
        preset.entries[index].request.change = 0;
    }
    CHECK(test, preset_book());
    CHECK_EQ_U64(test, party_reason(0), RESERVATIONS_REJECT_CHANGES_FULL);
    CHECK_EQ_U64(test, resv_change_bench_outputs(), 2);
}

static void t_stored_closed_changes_with_odd_numbers_go_oldest_first(ctest_t *test) {
    CHECK(test, bench_open_night());
    memcpy(&preset, resv_change_bench_book(), sizeof preset);
    for (size_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        preset.entries[index].state = index % 2 == 0 ? RESV_ENTRY_FAILED : RESV_ENTRY_APPLIED;
        preset.entries[index].request.change = (uint32_t)(5000 - index);
    }
    preset.last_change = 6000;
    CHECK(test, preset_book());
    CHECK_EQ_U64(test, forgotten_by(0), 5000 - 255);
    CHECK_EQ_U64(test, bench_requested(1).change, 6001);
}

CTEST_SUITE("resv_change_capacity",
            {"a_booking_is_full_when_records_and_waiting_bookings_fill_it",
             t_a_booking_is_full_when_records_and_waiting_bookings_fill_it},
            {"booking_count_at_the_cap_from_a_stored_state_is_refused_full",
             t_booking_count_at_the_cap_from_a_stored_state_is_refused_full},
            {"a_full_change_list_forgets_the_oldest_closed_change", t_a_full_change_list_forgets_the_oldest_closed_change},
            {"the_forgotten_change_leaves_before_the_new_one_arrives", t_the_forgotten_change_leaves_before_the_new_one_arrives},
            {"a_forgotten_failed_change_takes_its_mark_along", t_a_forgotten_failed_change_takes_its_mark_along},
            {"a_change_number_past_the_limit_is_refused_changes_full", t_a_change_number_past_the_limit_is_refused_changes_full},
            {"stored_changes_without_a_number_are_never_forgotten", t_stored_changes_without_a_number_are_never_forgotten},
            {"stored_closed_changes_with_odd_numbers_go_oldest_first",
             t_stored_closed_changes_with_odd_numbers_go_oldest_first})

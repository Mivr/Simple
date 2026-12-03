#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_venue/tests/outside_venue_bench.h"

static outside_venue_venue image;
static outside_venue_reservations snapshot;

static const outside_venue_reservations *book(void) {
    return &outside_venue_bench_state()->reservations;
}

static const outside_venue_entry *entry_of(uint32_t change) {
    return outside_venue_entry_of(outside_venue_bench_state(), change);
}

static bool ask_update(uint32_t change, uint8_t party, const char *notes) {
    outside_venue_bench_texts texts = {{NULL, NULL, NULL, notes, NULL}};
    uint8_t fields = RESERVATIONS_CHANGE_PARTY | (notes != NULL ? RESERVATIONS_CHANGE_NOTES : 0);
    reservations_requested request = outside_venue_bench_request(1, change, RESERVATIONS_KIND_UPDATE, fields);
    request.party = party;
    request.texts = notes != NULL ? RESERVATIONS_TEXT_BIT_NOTES : 0;
    return outside_venue_bench_requested(&request, &texts);
}

static void t_set_stores_the_core_and_marks_a_first_sight(ctest_t *test) {
    reservations_core core = outside_venue_bench_record(1, 2, "booth-7");
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_set(&core));
    CHECK(test, outside_venue_bench_mirror(1) != NULL);
    if (outside_venue_bench_mirror(1) == NULL) return;
    CHECK_EQ_STR(test, outside_venue_bench_mirror(1)->core.table, "booth-7");
    CHECK_EQ_U64(test, outside_venue_bench_mirror(1)->core.party, 4);
    CHECK_EQ_U64(test, outside_venue_bench_mirror(1)->flags, 7);
    CHECK_EQ_U64(test, book()->n_records, 1);
    CHECK(test, outside_venue_bench_set(&core));
    CHECK_EQ_U64(test, outside_venue_bench_mirror(1)->flags, 7);
    core.party = 6;
    CHECK(test, outside_venue_bench_set(&core));
    CHECK_EQ_U64(test, outside_venue_bench_mirror(1)->flags, 3);
    CHECK_EQ_U64(test, outside_venue_bench_mirror(1)->core.party, 6);
    CHECK_EQ_U64(test, book()->n_records, 1);
}

static void t_set_with_a_zero_id_changes_nothing(ctest_t *test) {
    reservations_core core = outside_venue_bench_record(1, 2, "booth-7");
    memset(core.reservation, 0, sizeof core.reservation);
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_set(&core));
    CHECK_EQ_U64(test, book()->n_records, 0);
    CHECK(test, outside_venue_record_at(outside_venue_bench_state(), 0) == NULL);
}

static void t_a_set_with_every_record_taken_is_dropped_and_counted(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    memset(&image, 0, sizeof image);
    for (unsigned slot = 0; slot < OUTSIDE_VENUE_RECORDS_CAP; slot++) {
        image.reservations.records[slot].flags = OUTSIDE_VENUE_RECORD_USED;
        outside_venue_bench_resv_id(image.reservations.records[slot].core.reservation, 5000u + slot);
    }
    image.reservations.n_records = OUTSIDE_VENUE_RECORDS_CAP;
    CHECK_EQ_I64(test, outside_venue_bench_preset_state(&image), EVTEST_OK);
    CHECK(test, outside_venue_bench_seed(1, "booth-1"));
    CHECK_EQ_U64(test, book()->n_dropped, 1);
    CHECK_EQ_U64(test, book()->n_records, OUTSIDE_VENUE_RECORDS_CAP);
    CHECK(test, outside_venue_bench_mirror(1) == NULL);
}

static void t_removed_clears_the_record_and_floors_the_count(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_seed(1, "booth-1"));
    CHECK(test, outside_venue_bench_removed(2));
    CHECK_EQ_U64(test, book()->n_records, 1);
    CHECK(test, outside_venue_bench_removed(1));
    CHECK_EQ_U64(test, book()->n_records, 0);
    CHECK(test, outside_venue_bench_mirror(1) == NULL);
    CHECK(test, outside_venue_bench_removed(1));
    CHECK_EQ_U64(test, book()->n_records, 0);
}

static void t_requested_waits_with_the_head_time_in_seconds(ctest_t *test) {
    reservations_requested request = outside_venue_bench_request(1, 7, RESERVATIONS_KIND_REINSTATE, RESERVATIONS_CHANGE_STATUS);
    CHECK(test, outside_venue_bench_open());
    CHECK_EQ_I64(test, outside_venue_bench_fold_at(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, &request, sizeof request,
                                                   BENCH_NOW * 1000000 + 999999), EVTEST_OK);
    CHECK(test, entry_of(7) != NULL);
    if (entry_of(7) == NULL) return;
    CHECK_EQ_U64(test, entry_of(7)->state, OUTSIDE_VENUE_ENTRY_WAITING);
    CHECK_EQ_I64(test, entry_of(7)->request.at_utc, BENCH_NOW);
    CHECK_EQ_U64(test, entry_of(7)->request.kind, RESERVATIONS_KIND_REINSTATE);
    CHECK_EQ_U64(test, book()->last_change, 7);
    request.change = 3;
    CHECK_EQ_I64(test, outside_venue_bench_fold_at(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, &request, sizeof request, INT64_MIN),
                 EVTEST_OK);
    CHECK_EQ_I64(test, entry_of(3)->request.at_utc, 0);
    CHECK_EQ_U64(test, book()->last_change, 7);
}

static void t_requested_with_change_zero_changes_nothing(ctest_t *test) {
    reservations_requested request = outside_venue_bench_request(1, 0, RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS);
    CHECK(test, outside_venue_bench_open());
    memcpy(&snapshot, book(), sizeof snapshot);
    CHECK(test, outside_venue_bench_requested(&request, NULL));
    CHECK_EQ_MEM(test, book(), sizeof snapshot, &snapshot, sizeof snapshot);
}

static void t_a_257th_waiting_change_is_dropped_and_counted(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    for (uint32_t change = 1; change <= OUTSIDE_VENUE_ENTRIES_CAP; change++) CHECK(test, ask_update(change, 5, NULL));
    CHECK(test, ask_update(OUTSIDE_VENUE_ENTRIES_CAP + 1u, 5, NULL));
    CHECK_EQ_U64(test, book()->n_dropped, 1);
    CHECK(test, entry_of(OUTSIDE_VENUE_ENTRIES_CAP + 1u) == NULL);
    CHECK(test, ask_update(OUTSIDE_VENUE_ENTRIES_CAP, 6, NULL));
    CHECK_EQ_U64(test, entry_of(OUTSIDE_VENUE_ENTRIES_CAP)->request.party, 6);
    CHECK_EQ_U64(test, book()->n_dropped, 1);
}

static void t_a_repeated_request_replaces_its_texts(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, ask_update(1, 5, "Window seat"));
    CHECK_EQ_U64(test, book()->used, OUTSIDE_VENUE_BLOB_HEADER + 11u);
    CHECK(test, ask_update(1, 5, "Near the bar"));
    CHECK_EQ_U64(test, book()->used, OUTSIDE_VENUE_BLOB_HEADER + 12u);
    CHECK_EQ_U64(test, book()->n_blobs, 1);
    CHECK(test, ask_update(1, 5, NULL));
    CHECK_EQ_U64(test, book()->used, 0);
    CHECK_EQ_U64(test, book()->n_blobs, 0);
}

static void t_applied_moves_the_change_into_the_mirror(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_seed(1, "booth-1"));
    CHECK(test, ask_update(1, 5, "Window seat"));
    CHECK(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, 1, 1, ""));
    CHECK_EQ_U64(test, entry_of(1)->state, OUTSIDE_VENUE_ENTRY_APPLIED);
    CHECK_EQ_U64(test, outside_venue_bench_mirror(1)->core.party, 5);
    CHECK_EQ_U64(test, outside_venue_bench_mirror(1)->core.texts, RESERVATIONS_TEXT_BIT_NOTES);
    CHECK_EQ_U64(test, book()->used, 0);
    CHECK(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_FAILED, 1, 0, "late"));
    CHECK_EQ_U64(test, entry_of(1)->state, OUTSIDE_VENUE_ENTRY_APPLIED);
}

static void t_applied_without_applies_leaves_the_mirror(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_seed(1, "booth-1"));
    CHECK(test, ask_update(1, 5, "Window seat"));
    CHECK(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, 1, 0, ""));
    CHECK_EQ_U64(test, entry_of(1)->state, OUTSIDE_VENUE_ENTRY_APPLIED);
    CHECK_EQ_U64(test, outside_venue_bench_mirror(1)->core.party, 4);
    CHECK_EQ_U64(test, book()->used, 0);
}

static void t_an_applied_booking_makes_its_record(ctest_t *test) {
    reservations_requested request = outside_venue_bench_request(9, 1, RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL);
    outside_venue_bench_texts guest = {{"Ben Sample", NULL, NULL, NULL, NULL}};
    request.party = 2;
    request.texts = RESERVATIONS_TEXT_BIT_NAME;
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_requested(&request, &guest));
    CHECK(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, 1, 1, ""));
    CHECK(test, outside_venue_bench_mirror(9) != NULL);
    if (outside_venue_bench_mirror(9) == NULL) return;
    CHECK_EQ_U64(test, outside_venue_bench_mirror(9)->core.status, RESERVATIONS_STATUS_ACTIVE);
    CHECK_EQ_U64(test, outside_venue_bench_mirror(9)->core.party, 2);
    CHECK_EQ_I64(test, outside_venue_bench_mirror(9)->core.created_utc, BENCH_NOW);
    CHECK_EQ_U64(test, outside_venue_bench_mirror(9)->flags, OUTSIDE_VENUE_RECORD_USED);
    CHECK_EQ_U64(test, book()->n_records, 1);
}

static void t_applied_cancel_and_reinstate_set_the_status(ctest_t *test) {
    reservations_requested cancel = outside_venue_bench_request(1, 1, RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS);
    reservations_requested back = outside_venue_bench_request(1, 2, RESERVATIONS_KIND_REINSTATE, RESERVATIONS_CHANGE_STATUS);
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_seed(1, "booth-1"));
    CHECK(test, outside_venue_bench_requested(&cancel, NULL));
    CHECK(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, 1, 1, ""));
    CHECK_EQ_U64(test, outside_venue_bench_mirror(1)->core.status, RESERVATIONS_STATUS_CANCELLED);
    CHECK_EQ_U64(test, outside_venue_bench_mirror(1)->core.texts, RESERVATIONS_TEXT_BIT_REASON);
    CHECK(test, outside_venue_bench_requested(&back, NULL));
    CHECK(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, 2, 1, ""));
    CHECK_EQ_U64(test, outside_venue_bench_mirror(1)->core.status, RESERVATIONS_STATUS_ACTIVE);
    CHECK_EQ_U64(test, outside_venue_bench_mirror(1)->core.texts, 0);
}

static void t_failed_keeps_the_reason_and_the_texts(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, ask_update(1, 5, "Window seat"));
    CHECK(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_FAILED, 1, 0, "website: table taken"));
    CHECK_EQ_U64(test, entry_of(1)->state, OUTSIDE_VENUE_ENTRY_FAILED);
    CHECK_EQ_STR(test, entry_of(1)->reason, "website: table taken");
    CHECK_EQ_U64(test, book()->used, OUTSIDE_VENUE_BLOB_HEADER + 11u);
    CHECK(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, 1, 1, ""));
    CHECK_EQ_U64(test, entry_of(1)->state, OUTSIDE_VENUE_ENTRY_FAILED);
    CHECK(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_FAILED, 9, 0, "unknown"));
    CHECK(test, entry_of(9) == NULL);
}

static void t_change_forgotten_frees_only_a_closed_entry(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, ask_update(1, 5, "Window seat"));
    CHECK(test, outside_venue_bench_forgotten(1));
    CHECK(test, entry_of(1) != NULL);
    CHECK(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_FAILED, 1, 0, "busy"));
    CHECK(test, outside_venue_bench_forgotten(1));
    CHECK(test, entry_of(1) == NULL);
    CHECK_EQ_U64(test, book()->used, 0);
    CHECK(test, outside_venue_bench_forgotten(1));
}

CTEST_SUITE("outside_venue_book_fold",
    {"set_stores_the_core_and_marks_a_first_sight", t_set_stores_the_core_and_marks_a_first_sight},
    {"set_with_a_zero_id_changes_nothing", t_set_with_a_zero_id_changes_nothing},
    {"a_set_with_every_record_taken_is_dropped_and_counted", t_a_set_with_every_record_taken_is_dropped_and_counted},
    {"removed_clears_the_record_and_floors_the_count", t_removed_clears_the_record_and_floors_the_count},
    {"requested_waits_with_the_head_time_in_seconds", t_requested_waits_with_the_head_time_in_seconds},
    {"requested_with_change_zero_changes_nothing", t_requested_with_change_zero_changes_nothing},
    {"a_257th_waiting_change_is_dropped_and_counted", t_a_257th_waiting_change_is_dropped_and_counted},
    {"a_repeated_request_replaces_its_texts", t_a_repeated_request_replaces_its_texts},
    {"applied_moves_the_change_into_the_mirror", t_applied_moves_the_change_into_the_mirror},
    {"applied_without_applies_leaves_the_mirror", t_applied_without_applies_leaves_the_mirror},
    {"an_applied_booking_makes_its_record", t_an_applied_booking_makes_its_record},
    {"applied_cancel_and_reinstate_set_the_status", t_applied_cancel_and_reinstate_set_the_status},
    {"failed_keeps_the_reason_and_the_texts", t_failed_keeps_the_reason_and_the_texts},
    {"change_forgotten_frees_only_a_closed_entry", t_change_forgotten_frees_only_a_closed_entry})

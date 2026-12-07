#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv/tests/resv_bench.h"

static resv_book before;

static void fold_set(unsigned resv, uint8_t bits, const bench_texts *texts) {
    reservations_core core = resv_bench_core(resv, 1, "booth-1", 4);
    core.texts = bits;
    (void)bench_fold_set(&core, texts);
}

static void fold_requested(const resv_request *request, uint32_t change, const bench_texts *texts) {
    resv_request made = *request;
    made.change = change;
    if (made.kind != RESERVATIONS_KIND_BOOK) bench_event_id(made.event, 1);
    if (made.kind == RESERVATIONS_KIND_BOOK) bench_id(made.resv, 90);
    (void)bench_fold_requested(&made, texts, false);
}

static void fold_outcome(uint16_t kind, uint32_t change, uint8_t applies) {
    const resv_entry *entry = resv_entry_of(resv_bench_book(), change);
    reservations_outcome outcome = resv_bench_result(change, kind == RESERVATIONS_FAILED ? "website: no such row" : NULL);
    if (entry != NULL) {
        outcome.kind = entry->request.kind;
        outcome.fields = entry->request.fields;
        outcome.texts = entry->request.texts;
        memcpy(outcome.resv, entry->request.resv, 16);
    }
    outcome.applies = applies;
    (void)bench_fold_stored(kind, &outcome, sizeof outcome);
}

static void t_applied_writes_an_update_into_the_mirror_once(ctest_t *test) {
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_PARTY | RESERVATIONS_CHANGE_NOTES, NULL, 6);
    bench_texts texts = {{NULL, NULL, NULL, "Window seat", NULL}};
    request.texts = RESERVATIONS_TEXT_BIT_NOTES;
    CHECK(test, resv_bench_open());
    fold_set(1, 0, NULL);
    fold_requested(&request, 1, &texts);
    fold_outcome(RESERVATIONS_APPLIED, 1, 1);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 1)->state, RESV_ENTRY_APPLIED);
    CHECK_EQ_U64(test, bench_mirror(1)->core.party, 6);
    CHECK_EQ_U64(test, bench_mirror(1)->core.texts, RESERVATIONS_TEXT_BIT_NOTES);
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_NOTES), "Window seat"));
    CHECK_EQ_U64(test, resv_bench_book()->n_blobs, 1);
    memcpy(&before, resv_bench_book(), sizeof before);
    fold_outcome(RESERVATIONS_APPLIED, 1, 1);
    CHECK_EQ_MEM(test, resv_bench_book(), sizeof before, &before, sizeof before);
}

static void t_applied_without_applies_only_settles_and_drops_the_texts(ctest_t *test) {
    resv_request request = bench_cancel(1);
    bench_texts texts = {{NULL, NULL, NULL, NULL, "Guest called to cancel"}};
    CHECK(test, resv_bench_open());
    fold_set(1, 0, NULL);
    fold_requested(&request, 1, &texts);
    fold_outcome(RESERVATIONS_APPLIED, 1, 0);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 1)->state, RESV_ENTRY_APPLIED);
    CHECK_EQ_U64(test, bench_mirror(1)->core.status, RESERVATIONS_STATUS_ACTIVE);
    CHECK_EQ_U64(test, resv_bench_book()->used, 0);
}

static void t_applied_cancel_and_reinstate_move_status_and_reason(ctest_t *test) {
    resv_request cancel = bench_cancel(1);
    resv_request back = bench_reinstate(1);
    bench_texts texts = {{"Mira Example", NULL, NULL, NULL, "Guest called to cancel"}};
    CHECK(test, resv_bench_open());
    fold_set(1, RESERVATIONS_TEXT_BIT_NAME, NULL);
    fold_requested(&cancel, 1, &texts);
    fold_outcome(RESERVATIONS_APPLIED, 1, 1);
    CHECK_EQ_U64(test, bench_mirror(1)->core.status, RESERVATIONS_STATUS_CANCELLED);
    CHECK_EQ_I64(test, bench_mirror(1)->cancelled_utc, BENCH_NOW);
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_REASON), "Guest called to cancel"));
    fold_requested(&back, 2, NULL);
    fold_outcome(RESERVATIONS_APPLIED, 2, 1);
    CHECK_EQ_U64(test, bench_mirror(1)->core.status, RESERVATIONS_STATUS_ACTIVE);
    CHECK_EQ_U64(test, bench_mirror(1)->core.texts, RESERVATIONS_TEXT_BIT_NAME);
    CHECK_EQ_I64(test, bench_mirror(1)->cancelled_utc, 0);
    CHECK_EQ_U64(test, resv_bench_book()->used, 0);
}

static void t_applied_book_creates_a_record_with_used_only(ctest_t *test) {
    resv_request request = resv_bench_book_request(1, "terrace-3", 2, RESERVATIONS_TEXT_BIT_NAME);
    bench_texts texts = {{"Ben Sample", NULL, NULL, NULL, NULL}};
    request.arrival_min = 1320;
    CHECK(test, resv_bench_open());
    fold_requested(&request, 1, &texts);
    fold_outcome(RESERVATIONS_APPLIED, 1, 1);
    CHECK_EQ_U64(test, resv_bench_book()->n_records, 1);
    CHECK_EQ_U64(test, bench_mirror(90)->flags, RESV_RECORD_USED);
    CHECK_EQ_U64(test, bench_mirror(90)->core.party, 2);
    CHECK_EQ_I64(test, bench_mirror(90)->core.created_utc, BENCH_NOW);
    CHECK(test, bench_str_is(bench_text(90, RESERVATIONS_FIELD_NAME), "Ben Sample"));
    CHECK_EQ_U64(test, resv_bench_book()->pool[16], RESV_OWNER_RECORD);
}

static void t_failed_copies_the_reason_and_forgotten_frees_the_entry(ctest_t *test) {
    resv_request request = bench_cancel(1);
    reservations_forgotten forgotten = {1, 0};
    bench_texts texts = {{NULL, NULL, NULL, NULL, "Guest called to cancel"}};
    CHECK(test, resv_bench_open());
    fold_requested(&request, 1, &texts);
    fold_outcome(RESERVATIONS_FAILED, 1, 0);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 1)->state, RESV_ENTRY_FAILED);
    CHECK_EQ_STR(test, resv_entry_of(resv_bench_book(), 1)->reason, "website: no such row");
    CHECK_EQ_U64(test, resv_bench_book()->n_blobs, 1);
    (void)bench_fold_stored(RESERVATIONS_CHANGE_FORGOTTEN, &forgotten, sizeof forgotten);
    CHECK(test, resv_entry_of(resv_bench_book(), 1) == NULL);
    CHECK_EQ_U64(test, resv_bench_book()->used, 0);
    CHECK_EQ_U64(test, resv_bench_book()->last_change, 1);
}

static void t_a_forgotten_change_was_closed_before(ctest_t *test) {
    resv_request request = bench_cancel(1);
    reservations_forgotten forgotten = {1, 0};
    CHECK(test, resv_bench_open());
    fold_requested(&request, 1, NULL);
    fold_requested(&request, 2, NULL);
    CHECK(test, resv_forgettable(resv_bench_book()) == NULL);
    memcpy(&before, resv_bench_book(), sizeof before);
    (void)bench_fold_stored(RESERVATIONS_CHANGE_FORGOTTEN, &forgotten, sizeof forgotten);
    CHECK_EQ_MEM(test, resv_bench_book(), sizeof before, &before, sizeof before);
    fold_outcome(RESERVATIONS_FAILED, 2, 0);
    CHECK_EQ_U64(test, resv_forgettable(resv_bench_book())->request.change, 2);
    fold_outcome(RESERVATIONS_APPLIED, 1, 0);
    CHECK_EQ_U64(test, resv_forgettable(resv_bench_book())->request.change, 1);
}

static void t_rejected_counts_and_saturates(ctest_t *test) {
    reservations_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.reason = RESERVATIONS_REJECT_FULL;
    CHECK(test, resv_bench_open());
    (void)bench_fold_stored(RESERVATIONS_REJECTED, &rejected, sizeof rejected);
    CHECK_EQ_U64(test, resv_bench_book()->n_rejected, 1);
    memcpy(&before, resv_bench_book(), sizeof before);
    before.n_rejected = UINT32_MAX;
    CHECK_EQ_I64(test, evtest_kit_preset(resv_bench_kit(), "reservations.book", &before, sizeof before), EVTEST_OK);
    (void)bench_fold_stored(RESERVATIONS_REJECTED, &rejected, sizeof rejected);
    CHECK_EQ_U64(test, resv_bench_book()->n_rejected, UINT32_MAX);
}

static void t_a_set_or_request_with_no_room_is_dropped_and_counted(ctest_t *test) {
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_PARTY, NULL, 5);
    CHECK(test, resv_bench_open());
    for (unsigned number = 1; number <= RESV_RECORDS_CAP; number++) fold_set(number, 0, NULL);
    CHECK_EQ_U64(test, resv_bench_book()->n_records, RESV_RECORDS_CAP);
    fold_set(RESV_RECORDS_CAP + 1, 0, NULL);
    CHECK_EQ_U64(test, resv_bench_book()->n_dropped, 1);
    for (uint32_t change = 1; change <= RESV_ENTRIES_CAP; change++) fold_requested(&request, change, NULL);
    fold_requested(&request, RESV_ENTRIES_CAP + 1, NULL);
    CHECK_EQ_U64(test, resv_bench_book()->n_dropped, 2);
    CHECK_EQ_U64(test, resv_bench_book()->last_change, RESV_ENTRIES_CAP);
}

static void t_a_commit_with_no_room_is_refused_and_counted(ctest_t *test) {
    bench_texts texts = {{NULL, NULL, NULL, resv_bench_fill(RESERVATIONS_NOTES_MAX, 'n'), NULL}};
    unsigned blobs = RESV_POOL_BYTES / (RESV_BLOB_HEADER + RESERVATIONS_NOTES_MAX);
    CHECK(test, resv_bench_open());
    for (unsigned number = 1; number <= blobs; number++) fold_set(number, RESERVATIONS_TEXT_BIT_NOTES, &texts);
    CHECK_EQ_U64(test, resv_bench_book()->used, blobs * (RESV_BLOB_HEADER + RESERVATIONS_NOTES_MAX));
    texts.text[3] = NULL;
    texts.text[0] = resv_bench_fill(RESV_POOL_BYTES - resv_bench_book()->used - 27, 'x');
    fold_set(blobs + 1, RESERVATIONS_TEXT_BIT_NAME, &texts);
    CHECK_EQ_U64(test, resv_bench_book()->n_refused, 1);
    CHECK_EQ_U64(test, resv_bench_book()->n_blobs, blobs);
}

static void t_a_fold_of_an_input_kind_changes_nothing(ctest_t *test) {
    reservations_core core = resv_bench_core(1, 1, "booth-1", 4);
    reservations_outcome outcome = resv_bench_result(1, NULL);
    CHECK(test, resv_bench_open());
    memcpy(&before, resv_bench_book(), sizeof before);
    CHECK_EQ_I64(test, bench_fold_stored(RESERVATIONS_PUT, &core, sizeof core), EVTEST_OK);
    CHECK_EQ_I64(test, bench_fold_stored(RESERVATIONS_APPLY, &outcome, sizeof outcome), EVTEST_OK);
    CHECK_EQ_MEM(test, resv_bench_book(), sizeof before, &before, sizeof before);
}

static void t_an_applied_after_a_failed_changes_nothing(ctest_t *test) {
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_PARTY, NULL, 6);
    CHECK(test, resv_bench_open());
    fold_set(1, 0, NULL);
    fold_requested(&request, 1, NULL);
    fold_outcome(RESERVATIONS_FAILED, 1, 0);
    memcpy(&before, resv_bench_book(), sizeof before);
    fold_outcome(RESERVATIONS_APPLIED, 1, 1);
    fold_outcome(RESERVATIONS_FAILED, 1, 0);
    CHECK_EQ_MEM(test, resv_bench_book(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, bench_mirror(1)->core.party, 4);
}

CTEST_SUITE("resv_fold_change",
            {"an_applied_after_a_failed_changes_nothing", t_an_applied_after_a_failed_changes_nothing},
            {"applied_writes_an_update_into_the_mirror_once", t_applied_writes_an_update_into_the_mirror_once},
            {"applied_without_applies_only_settles_and_drops_the_texts",
             t_applied_without_applies_only_settles_and_drops_the_texts},
            {"applied_cancel_and_reinstate_move_status_and_reason",
             t_applied_cancel_and_reinstate_move_status_and_reason},
            {"applied_book_creates_a_record_with_used_only", t_applied_book_creates_a_record_with_used_only},
            {"failed_copies_the_reason_and_forgotten_frees_the_entry",
             t_failed_copies_the_reason_and_forgotten_frees_the_entry},
            {"a_forgotten_change_was_closed_before", t_a_forgotten_change_was_closed_before},
            {"rejected_counts_and_saturates", t_rejected_counts_and_saturates},
            {"a_set_or_request_with_no_room_is_dropped_and_counted",
             t_a_set_or_request_with_no_room_is_dropped_and_counted},
            {"a_commit_with_no_room_is_refused_and_counted", t_a_commit_with_no_room_is_refused_and_counted},
            {"a_fold_of_an_input_kind_changes_nothing", t_a_fold_of_an_input_kind_changes_nothing})

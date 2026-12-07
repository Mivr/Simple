#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv/tests/resv_bench.h"

static resv_book before;

static void fold_set(unsigned resv, uint8_t party, uint8_t bits, const bench_texts *texts) {
    reservations_core core = resv_bench_core(resv, 1, "booth-1", party);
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

static void fold_text_set(unsigned resv, uint8_t field, const char *text) {
    static unsigned char payload[RESERVATIONS_TEXT_SET_BYTES + 1100];
    reservations_text_set event;
    memset(&event, 0, sizeof event);
    bench_id(event.reservation, resv);
    event.field = field;
    event.text_bytes = (uint16_t)strlen(text);
    memcpy(payload, &event, sizeof event);
    memcpy(payload + sizeof event, text, event.text_bytes);
    (void)bench_fold_stored(RESERVATIONS_TEXT_SET, payload, (uint32_t)sizeof event + event.text_bytes);
}

static void t_set_claims_a_record_seen_and_fresh_and_twice_equals_once(ctest_t *test) {
    CHECK(test, resv_bench_open());
    fold_set(1, 4, 0, NULL);
    memcpy(&before, resv_bench_book(), sizeof before);
    fold_set(1, 4, 0, NULL);
    CHECK_EQ_MEM(test, resv_bench_book(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, resv_bench_book()->n_records, 1);
    CHECK_EQ_U64(test, bench_mirror(1)->flags, RESV_RECORD_USED | RESV_RECORD_SEEN | RESV_RECORD_FRESH);
    fold_set(1, 5, 0, NULL);
    CHECK_EQ_U64(test, bench_mirror(1)->flags, RESV_RECORD_USED | RESV_RECORD_SEEN);
    CHECK_EQ_U64(test, bench_mirror(1)->core.party, 5);
}

static void t_cancelled_at_is_stored_and_an_active_set_clears_it(ctest_t *test) {
    reservations_cancelled cancelled = {{0}, BENCH_NOW - 60};
    CHECK(test, resv_bench_open());
    fold_set(1, 4, 0, NULL);
    bench_id(cancelled.reservation, 1);
    (void)bench_fold_stored(RESERVATIONS_CANCELLED_AT, &cancelled, sizeof cancelled);
    CHECK_EQ_I64(test, bench_mirror(1)->cancelled_utc, BENCH_NOW - 60);
    fold_set(1, 5, 0, NULL);
    CHECK_EQ_I64(test, bench_mirror(1)->cancelled_utc, 0);
    bench_id(cancelled.reservation, 2);
    (void)bench_fold_stored(RESERVATIONS_CANCELLED_AT, &cancelled, sizeof cancelled);
    CHECK_EQ_U64(test, resv_bench_book()->n_records, 1);
}

static void t_text_set_assembles_and_commits_the_text(ctest_t *test) {
    const char *notes = resv_bench_fill(130, 'n');
    CHECK(test, resv_bench_open());
    fold_set(1, 4, RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_NOTES, NULL);
    fold_text_set(1, RESERVATIONS_FIELD_NAME, "Mira Example");
    fold_text_set(1, RESERVATIONS_FIELD_NOTES, notes);
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_NAME), "Mira Example"));
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_NOTES), notes));
    CHECK_EQ_U64(test, resv_bench_book()->n_blobs, 1);
    CHECK_EQ_U64(test, resv_bench_book()->used, RESV_BLOB_HEADER + 12 + 130);
}

static void t_set_carries_its_texts_and_an_empty_one_keeps_the_stored(ctest_t *test) {
    bench_texts texts = {{"Mira Example", NULL, NULL, "Window seat", NULL}};
    uint8_t bits = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_NOTES;
    CHECK(test, resv_bench_open());
    fold_set(1, 4, bits, &texts);
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_NOTES), "Window seat"));
    texts.text[3] = NULL;
    fold_set(1, 5, bits, &texts);
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_NOTES), "Window seat"));
    CHECK_EQ_U64(test, resv_bench_book()->used, RESV_BLOB_HEADER + 12 + 11);
}

static void t_a_text_set_for_a_bad_field_or_record_changes_nothing(ctest_t *test) {
    CHECK(test, resv_bench_open());
    fold_set(1, 4, RESERVATIONS_TEXT_BIT_NAME, NULL);
    fold_text_set(2, RESERVATIONS_FIELD_NAME, "Mira Example");
    CHECK_EQ_U64(test, resv_bench_book()->used, 0);
    fold_text_set(1, 0, "Mira Example");
    fold_text_set(1, 6, "Mira Example");
    CHECK_EQ_U64(test, resv_bench_book()->n_refused, 2);
    CHECK_EQ_U64(test, resv_bench_book()->used, 0);
}

static void t_removed_zeroes_the_record_and_its_texts(ctest_t *test) {
    bench_texts texts = {{"Mira Example", NULL, NULL, NULL, NULL}};
    reservations_removal gone;
    CHECK(test, resv_bench_open());
    fold_set(1, 4, RESERVATIONS_TEXT_BIT_NAME, &texts);
    bench_id(gone.reservation, 1);
    (void)bench_fold_stored(RESERVATIONS_REMOVED, &gone, sizeof gone);
    CHECK_EQ_U64(test, resv_bench_book()->n_records, 0);
    CHECK(test, bench_mirror(1) == NULL);
    CHECK_EQ_U64(test, resv_bench_book()->used, 0);
    CHECK_EQ_U64(test, resv_bench_book()->n_blobs, 0);
}

static void t_set_without_a_text_bit_clears_that_text(ctest_t *test) {
    bench_texts texts = {{"Mira Example", "+000 000 0101", NULL, NULL, NULL}};
    CHECK(test, resv_bench_open());
    fold_set(1, 4, RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_PHONE, &texts);
    fold_set(1, 4, RESERVATIONS_TEXT_BIT_NAME, NULL);
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_NAME), "Mira Example"));
    CHECK_EQ_U64(test, bench_text(1, RESERVATIONS_FIELD_PHONE).len, 0);
    CHECK_EQ_U64(test, resv_bench_book()->used, RESV_BLOB_HEADER + 12);
}

static void t_changed_outside_keeps_the_fields_of_one_outside_update(ctest_t *test) {
    reservations_outside outside;
    CHECK(test, resv_bench_open());
    fold_set(1, 4, 0, NULL);
    memset(&outside, 0, sizeof outside);
    bench_id(outside.reservation, 1);
    outside.updated_utc = BENCH_NOW;
    outside.fields = RESERVATIONS_CHANGE_PARTY;
    (void)bench_fold_stored(RESERVATIONS_CHANGED_OUTSIDE, &outside, sizeof outside);
    outside.fields = RESERVATIONS_CHANGE_NOTES;
    (void)bench_fold_stored(RESERVATIONS_CHANGED_OUTSIDE, &outside, sizeof outside);
    CHECK_EQ_U64(test, bench_mirror(1)->outside_fields, RESERVATIONS_CHANGE_PARTY | RESERVATIONS_CHANGE_NOTES);
    outside.updated_utc = BENCH_NOW + 60;
    (void)bench_fold_stored(RESERVATIONS_CHANGED_OUTSIDE, &outside, sizeof outside);
    CHECK_EQ_U64(test, bench_mirror(1)->outside_fields, RESERVATIONS_CHANGE_NOTES);
    CHECK_EQ_I64(test, bench_mirror(1)->outside_utc, BENCH_NOW + 60);
}

static void t_requested_claims_a_waiting_entry_and_raises_last_change(ctest_t *test) {
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_PARTY, NULL, 5);
    CHECK(test, resv_bench_open());
    fold_requested(&request, 7, NULL);
    fold_requested(&request, 3, NULL);
    CHECK_EQ_U64(test, resv_bench_book()->last_change, 7);
    CHECK_EQ_U64(test, resv_bench_book()->entries[0].state, RESV_ENTRY_WAITING);
    CHECK_EQ_U64(test, resv_bench_book()->entries[1].request.change, 3);
    CHECK_EQ_I64(test, resv_bench_book()->entries[1].request.at_utc, BENCH_NOW);
    memcpy(&before, resv_bench_book(), sizeof before);
    fold_requested(&request, 3, NULL);
    CHECK_EQ_MEM(test, resv_bench_book(), sizeof before, &before, sizeof before);
}

static void t_request_text_set_fills_the_change_blob(ctest_t *test) {
    resv_request request = bench_cancel(1);
    bench_texts texts = {{NULL, NULL, NULL, NULL, "Guest called to cancel"}};
    CHECK(test, resv_bench_open());
    fold_requested(&request, 1, &texts);
    CHECK_EQ_U64(test, resv_bench_book()->n_blobs, 1);
    CHECK_EQ_U64(test, resv_bench_book()->pool[16], RESV_OWNER_CHANGE);
    CHECK_EQ_U64(test, resv_bench_book()->used, RESV_BLOB_HEADER + 22);
}

static void t_a_set_of_the_zero_id_changes_nothing(ctest_t *test) {
    reservations_core core = resv_bench_core(1, 1, "booth-1", 4);
    CHECK(test, resv_bench_open());
    memset(core.reservation, 0, sizeof core.reservation);
    memcpy(&before, resv_bench_book(), sizeof before);
    CHECK_EQ_I64(test, bench_fold_set(&core, NULL), EVTEST_OK);
    CHECK_EQ_MEM(test, resv_bench_book(), sizeof before, &before, sizeof before);
}

CTEST_SUITE("resv_fold",
            {"a_set_of_the_zero_id_changes_nothing", t_a_set_of_the_zero_id_changes_nothing},
            {"set_claims_a_record_seen_and_fresh_and_twice_equals_once",
             t_set_claims_a_record_seen_and_fresh_and_twice_equals_once},
            {"cancelled_at_is_stored_and_an_active_set_clears_it", t_cancelled_at_is_stored_and_an_active_set_clears_it},
            {"text_set_assembles_and_commits_the_text", t_text_set_assembles_and_commits_the_text},
            {"set_carries_its_texts_and_an_empty_one_keeps_the_stored",
             t_set_carries_its_texts_and_an_empty_one_keeps_the_stored},
            {"a_text_set_for_a_bad_field_or_record_changes_nothing",
             t_a_text_set_for_a_bad_field_or_record_changes_nothing},
            {"removed_zeroes_the_record_and_its_texts", t_removed_zeroes_the_record_and_its_texts},
            {"set_without_a_text_bit_clears_that_text", t_set_without_a_text_bit_clears_that_text},
            {"changed_outside_keeps_the_fields_of_one_outside_update",
             t_changed_outside_keeps_the_fields_of_one_outside_update},
            {"requested_claims_a_waiting_entry_and_raises_last_change",
             t_requested_claims_a_waiting_entry_and_raises_last_change},
            {"request_text_set_fills_the_change_blob", t_request_text_set_fills_the_change_blob})

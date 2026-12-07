#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv/tests/resv_bench.h"

enum { SPREAD = 16, FILL_BLOBS = RESV_POOL_BYTES / (RESV_BLOB_HEADER + RESERVATIONS_NOTES_MAX) };

static resv_book preset;

static void fold_rows(unsigned first, unsigned last) {
    for (unsigned resv = first; resv <= last; resv++) {
        reservations_core core = resv_bench_core(resv, 1, "booth-1", 4);
        (void)bench_fold_set(&core, NULL);
    }
}

static uint8_t outcome(uint32_t outputs) {
    if (outputs == 0 || outputs > 100) return BENCH_NO_OUTPUT;
    for (uint32_t index = 0; index < outputs; index++) {
        if (resv_bench_kind(index) == RESERVATIONS_REJECTED) return resv_bench_reason(index);
    }
    return 0;
}

static uint32_t book_at(unsigned number) {
    char table[RESERVATIONS_TABLE_BYTES + 1];
    resv_request request;
    (void)snprintf(table, sizeof table, "terrace-%u", number);
    request = resv_bench_book_request(1, table, 2, RESERVATIONS_TEXT_BIT_NAME);
    return bench_ask(&request, NULL);
}

static void t_the_last_free_record_is_taken_then_a_new_put_is_full(ctest_t *test) {
    reservations_core core = resv_bench_core(RESV_RECORDS_CAP, 1, "booth-1", 4);
    CHECK(test, resv_bench_open());
    fold_rows(1, RESV_RECORDS_CAP - 1);
    CHECK_EQ_U64(test, outcome(resv_bench_put(&core, NULL)), 0);
    CHECK_EQ_U64(test, resv_bench_book()->n_records, RESV_RECORDS_CAP);
    core = resv_bench_core(RESV_RECORDS_CAP + 1, 1, "booth-1", 4);
    CHECK_EQ_U64(test, outcome(resv_bench_put(&core, NULL)), RESERVATIONS_REJECT_FULL);
    core = resv_bench_core(7, 1, "booth-1", 5);
    CHECK_EQ_U64(test, outcome(resv_bench_put(&core, NULL)), 0);
    CHECK_EQ_U64(test, resv_bench_book()->n_dropped, 0);
}

static void t_a_booking_is_full_when_records_and_waiting_bookings_fill_it(ctest_t *test) {
    CHECK(test, resv_bench_open());
    fold_rows(BENCH_BOOKING_BASE * 10, BENCH_BOOKING_BASE * 10 + RESV_RECORDS_CAP - 3);
    CHECK(test, resv_booking_room(resv_bench_book()));
    CHECK_EQ_U64(test, book_at(1), 1);
    CHECK(test, resv_booking_room(resv_bench_book()));
    CHECK_EQ_U64(test, book_at(2), 2);
    CHECK(test, !resv_booking_room(resv_bench_book()));
    CHECK_EQ_U64(test, bench_fail(1, "website: busy"), 1);
    CHECK(test, resv_booking_room(resv_bench_book()));
}

static void t_booking_count_at_the_cap_from_a_stored_state_is_refused_full(ctest_t *test) {
    CHECK(test, resv_bench_open());
    CHECK_EQ_U64(test, book_at(1), 1);
    memcpy(&preset, resv_bench_book(), sizeof preset);
    preset.n_records = RESV_RECORDS_CAP - 1;
    CHECK_EQ_I64(test, evtest_kit_preset(resv_bench_kit(), "reservations.book", &preset, sizeof preset), EVTEST_OK);
    CHECK(test, !resv_booking_room(resv_bench_book()));
    preset.n_records = UINT32_MAX;
    CHECK_EQ_I64(test, evtest_kit_preset(resv_bench_kit(), "reservations.book", &preset, sizeof preset), EVTEST_OK);
    CHECK(test, !resv_booking_room(resv_bench_book()));
    preset.n_records = RESV_RECORDS_CAP - 2;
    CHECK_EQ_I64(test, evtest_kit_preset(resv_bench_kit(), "reservations.book", &preset, sizeof preset), EVTEST_OK);
    CHECK(test, resv_booking_room(resv_bench_book()));
}

static uint32_t ask_party_on(unsigned resv) {
    resv_request request = bench_update(resv, RESERVATIONS_CHANGE_PARTY, NULL, 5);
    const resv_entry *forgettable = resv_forgettable(resv_bench_book());
    bool free_entry = false;
    for (size_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        if (resv_bench_book()->entries[index].state == RESV_ENTRY_FREE) free_entry = true;
    }
    if (!free_entry && forgettable == NULL) return 0;
    if (!free_entry) {
        reservations_forgotten forgotten = {forgettable->request.change, 0};
        (void)bench_fold_at(RESERVATIONS_CHANGE_FORGOTTEN, &forgotten, sizeof forgotten, bench_time_us(BENCH_NOW));
    }
    return bench_ask(&request, NULL);
}

static uint32_t forgotten_by(unsigned number) {
    const resv_entry *forgettable = resv_forgettable(resv_bench_book());
    uint32_t change = forgettable == NULL ? 0 : forgettable->request.change;
    return ask_party_on(1 + number % SPREAD) == 0 ? 0 : change;
}

static void t_a_full_change_table_forgets_applied_then_failed_then_refuses(ctest_t *test) {
    CHECK(test, resv_bench_open());
    fold_rows(1, SPREAD);
    for (unsigned number = 1; number <= RESV_ENTRIES_CAP; number++) {
        CHECK_EQ_U64(test, ask_party_on(1 + number % SPREAD), number);
    }
    CHECK_EQ_U64(test, bench_apply(5), 1);
    CHECK_EQ_U64(test, bench_apply(3), 1);
    CHECK_EQ_U64(test, bench_fail(7, "website: busy"), 1);
    CHECK_EQ_U64(test, bench_fail(2, "website: busy"), 1);
    CHECK_EQ_U64(test, forgotten_by(RESV_ENTRIES_CAP + 1), 3);
    CHECK_EQ_U64(test, forgotten_by(RESV_ENTRIES_CAP + 2), 5);
    CHECK_EQ_U64(test, forgotten_by(RESV_ENTRIES_CAP + 3), 2);
    CHECK_EQ_U64(test, forgotten_by(RESV_ENTRIES_CAP + 4), 7);
    CHECK_EQ_U64(test, ask_party_on(1), 0);
    CHECK_EQ_U64(test, resv_bench_book()->last_change, RESV_ENTRIES_CAP + 4);
    CHECK(test, resv_entry_of(resv_bench_book(), 3) == NULL);
}

static void t_a_forgotten_failed_change_takes_its_mark_along(ctest_t *test) {
    CHECK(test, resv_bench_open());
    fold_rows(1, SPREAD + 1);
    CHECK_EQ_U64(test, ask_party_on(1), 1);
    CHECK_EQ_U64(test, bench_fail(1, "website: busy"), 1);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_MARK_FAILED);
    for (unsigned number = 2; number <= RESV_ENTRIES_CAP; number++) {
        CHECK_EQ_U64(test, ask_party_on(2 + number % SPREAD), number);
    }
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_MARK_FAILED);
    CHECK_EQ_U64(test, ask_party_on(2), RESV_ENTRIES_CAP + 1);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_IN_SYNC);
    CHECK_EQ_U64(test, resv_bench_view(1)->last_change, 0);
}

static void fill_pool_with_notes(void) {
    bench_texts texts = {{NULL, NULL, NULL, resv_bench_fill(RESERVATIONS_NOTES_MAX, 'n'), NULL}};
    for (unsigned number = 1; number <= FILL_BLOBS; number++) {
        reservations_core core = resv_bench_core(1000 + number, 1, "booth-1", 4);
        core.texts = RESERVATIONS_TEXT_BIT_NOTES;
        (void)bench_fold_set(&core, &texts);
    }
}

static uint8_t put_name(unsigned resv, const char *name) {
    reservations_core core = resv_bench_core(resv, 1, "booth-1", 4);
    bench_texts texts = {{name, NULL, NULL, NULL, NULL}};
    core.texts = RESERVATIONS_TEXT_BIT_NAME;
    return outcome(resv_bench_put(&core, &texts));
}

static void t_the_text_pool_fills_exactly_then_refuses(ctest_t *test) {
    size_t left;
    CHECK(test, resv_bench_open());
    fill_pool_with_notes();
    left = RESV_POOL_BYTES - resv_bench_book()->used;
    CHECK_EQ_U64(test, put_name(1, resv_bench_fill(left - RESV_BLOB_HEADER + 1, 'm')), RESERVATIONS_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(test, resv_bench_rejected(1).field, RESERVATIONS_FIELD_NAME);
    CHECK_EQ_U64(test, put_name(1, resv_bench_fill(left - RESV_BLOB_HEADER, 'm')), 0);
    CHECK_EQ_U64(test, resv_bench_book()->used, RESV_POOL_BYTES);
    CHECK_EQ_U64(test, put_name(2, "A"), RESERVATIONS_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(test, put_name(1, resv_bench_fill(left - RESV_BLOB_HEADER - 1, 'q')), 0);
    CHECK_EQ_U64(test, resv_bench_book()->n_refused, 0);
}

static uint8_t put_text_of(uint8_t field, size_t length) {
    reservations_core core = resv_bench_core(1, 1, "booth-1", 4);
    bench_texts texts = {{NULL, NULL, NULL, NULL, NULL}};
    texts.text[field - 1] = resv_bench_fill(length, 'a');
    core.texts = RESERVATIONS_TEXTS_ALL;
    core.status = RESERVATIONS_STATUS_CANCELLED;
    return outcome(resv_bench_put(&core, &texts));
}

static void t_each_text_limit_is_taken_and_one_byte_more_is_refused(ctest_t *test) {
    static const size_t limits[RESV_TEXT_FIELDS] = {
        RESERVATIONS_NAME_MAX, RESERVATIONS_PHONE_MAX, RESERVATIONS_EMAIL_MAX, RESERVATIONS_NOTES_MAX,
        RESERVATIONS_REASON_MAX,
    };
    CHECK(test, resv_bench_open());
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        size_t most = limits[field - 1];
        CHECK_EQ_U64(test, put_text_of(field, most + 1), RESERVATIONS_REJECT_BAD_TEXT);
        CHECK_EQ_U64(test, put_text_of(field, most), 0);
        CHECK_EQ_U64(test, bench_text(1, field).len, most);
    }
}

CTEST_SUITE("resv_capacity",
            {"the_last_free_record_is_taken_then_a_new_put_is_full",
             t_the_last_free_record_is_taken_then_a_new_put_is_full},
            {"a_booking_is_full_when_records_and_waiting_bookings_fill_it",
             t_a_booking_is_full_when_records_and_waiting_bookings_fill_it},
            {"booking_count_at_the_cap_from_a_stored_state_is_refused_full",
             t_booking_count_at_the_cap_from_a_stored_state_is_refused_full},
            {"a_full_change_table_forgets_applied_then_failed_then_refuses",
             t_a_full_change_table_forgets_applied_then_failed_then_refuses},
            {"a_forgotten_failed_change_takes_its_mark_along", t_a_forgotten_failed_change_takes_its_mark_along},
            {"the_text_pool_fills_exactly_then_refuses", t_the_text_pool_fills_exactly_then_refuses},
            {"each_text_limit_is_taken_and_one_byte_more_is_refused",
             t_each_text_limit_is_taken_and_one_byte_more_is_refused})

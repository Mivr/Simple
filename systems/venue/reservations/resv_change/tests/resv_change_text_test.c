#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv_change/tests/resv_change_bench.h"

enum { FILL_BLOBS = RESV_POOL_BYTES / (RESV_BLOB_HEADER + RESERVATIONS_NOTES_MAX), FIELD_NAME = 1, FIELD_NOTES = 4 };

static char letters[BENCH_TEXT_MAX + 1];

static const char *filled(size_t count, char letter) {
    if (count > BENCH_TEXT_MAX) count = BENCH_TEXT_MAX;
    memset(letters, letter, count);
    letters[count] = '\0';
    return letters;
}

static bool fill_pool(void) {
    static unsigned char payload[sizeof(reservations_core) + RESERVATIONS_NOTES_MAX];
    for (unsigned index = 1; index <= FILL_BLOBS; index++) {
        reservations_core core = {.created_utc = BENCH_NOW, .updated_utc = BENCH_NOW, .arrival_min = 1290, .party = 4,
                                  .status = RESERVATIONS_STATUS_ACTIVE, .lang = {'e', 'n'},
                                  .texts = RESERVATIONS_TEXT_BIT_NOTES, .notes_bytes = RESERVATIONS_NOTES_MAX};
        resv_change_bench_id(core.reservation, 1000 + index);
        resv_change_bench_event_id(core.event, 1);
        bench_table(core.table, "terrace");
        memcpy(payload, &core, sizeof core);
        memset(payload + sizeof core, 'n', RESERVATIONS_NOTES_MAX);
        if (!resv_change_bench_fold_stored(RESERVATIONS_SET, payload, sizeof payload)) return false;
    }
    return true;
}

static uint32_t pool_left(void) {
    return RESV_POOL_BYTES - resv_change_bench_book()->used;
}

static uint8_t named_reason(const char *name, const char *notes) {
    bench_booking booking = {.event = 1, .table = "booth-9", .party = 3, .name = name, .notes = notes};
    if (bench_book_request(&booking) != EVTEST_OK) return BENCH_NO_OUTPUT;
    return resv_change_bench_reason();
}

static void t_the_text_pool_fills_exactly_then_refuses(ctest_t *test) {
    uint32_t left;
    CHECK(test, bench_open_night());
    CHECK(test, fill_pool());
    left = pool_left();
    CHECK(test, left > RESV_BLOB_HEADER);
    CHECK_EQ_U64(test, named_reason(filled(left - RESV_BLOB_HEADER + 1, 'm'), NULL), RESERVATIONS_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).field, FIELD_NAME);
    CHECK_EQ_U64(test, bench_answered(1).field, FIELD_NAME);
    CHECK_EQ_U64(test, bench_answered(1).reason, RESERVATIONS_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(test, named_reason(filled(left - RESV_BLOB_HEADER, 'm'), NULL), 0);
    CHECK_EQ_U64(test, resv_change_bench_book()->used, RESV_POOL_BYTES);
}

static void t_the_first_text_that_does_not_fit_names_its_field(ctest_t *test) {
    uint32_t left;
    CHECK(test, bench_open_night());
    CHECK(test, fill_pool());
    left = pool_left();
    CHECK_EQ_U64(test, named_reason("Mira", filled(left, 'q')), RESERVATIONS_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).field, FIELD_NOTES);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).reason, RESERVATIONS_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).change, 0);
    CHECK_EQ_U64(test, bench_last_change(), 0);
}

static void t_a_refused_text_leaves_no_change_waiting(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK(test, fill_pool());
    CHECK_EQ_U64(test, named_reason(filled(pool_left(), 'm'), NULL), RESERVATIONS_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(test, resv_change_bench_book()->last_change, 0);
    CHECK(test, resv_entry_of(resv_change_bench_book(), 1) == NULL);
    CHECK_EQ_U64(test, resv_change_bench_book()->n_rejected, 1);
}

static void t_a_forgotten_change_frees_its_texts_for_the_new_request(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK(test, fill_pool());
    CHECK_EQ_U64(test, named_reason(filled(pool_left() - RESV_BLOB_HEADER, 'm'), NULL), 0);
    CHECK_EQ_U64(test, resv_change_bench_book()->used, RESV_POOL_BYTES);
    CHECK_EQ_I64(test, resv_change_bench_fail(1, "website: busy"), EVTEST_OK);
    CHECK(test, bench_seed_many(2, 17));
    for (unsigned index = 2; index <= RESV_ENTRIES_CAP; index++) {
        bench_update update = {.reservation = 2 + index % 16, .fields = RESERVATIONS_CHANGE_PARTY, .party = 5};
        CHECK_EQ_I64(test, bench_update_request(&update), EVTEST_OK);
    }
    CHECK_EQ_I64(test, bench_update_request(&(bench_update){.reservation = 2, .fields = RESERVATIONS_CHANGE_NOTES, .notes = "abcd"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
    CHECK_EQ_U64(test, bench_forgotten(0), 1);
    CHECK_EQ_U64(test, bench_requested(1).notes_bytes, 4);
}

static void t_a_full_pool_refuses_the_same_notes_when_nothing_is_freed(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK(test, fill_pool());
    CHECK_EQ_U64(test, named_reason(filled(pool_left() - RESV_BLOB_HEADER, 'm'), NULL), 0);
    CHECK_EQ_I64(test, bench_update_request(&(bench_update){.reservation = 1, .fields = RESERVATIONS_CHANGE_NOTES, .notes = "abcd"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).field, FIELD_NOTES);
}

static void t_each_text_limit_is_taken_and_one_byte_more_is_bad_text(ctest_t *test) {
    reservations_book book = {.call = resv_change_bench_call(RESERVATIONS_TOOL_BOOK), .party = 3, .arrival_min = 1290};
    CHECK(test, bench_open_night());
    resv_change_bench_event_id(book.event, 1);
    bench_table(book.table, "booth-9");
    memcpy(book.lang, "en", 2);
    book.name_bytes = RESERVATIONS_NAME_MAX;
    CHECK_EQ_I64(test, bench_send_payload(RESERVATIONS_BOOK, &book, sizeof book, filled(RESERVATIONS_NAME_MAX, 'a')), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
    book.name_bytes = RESERVATIONS_NAME_MAX + 1;
    bench_table(book.table, "booth-8");
    CHECK_EQ_I64(test, bench_send_payload(RESERVATIONS_BOOK, &book, sizeof book, filled(RESERVATIONS_NAME_MAX + 1, 'a')), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).field, FIELD_NAME);
}

static void t_a_phone_email_and_notes_over_their_limits_are_bad_text(ctest_t *test) {
    reservations_book book = {.call = resv_change_bench_call(RESERVATIONS_TOOL_BOOK), .party = 3, .arrival_min = 1290, .name_bytes = 1};
    CHECK(test, bench_open_night());
    resv_change_bench_event_id(book.event, 1);
    bench_table(book.table, "booth-9");
    memcpy(book.lang, "en", 2);
    book.phone_bytes = RESERVATIONS_PHONE_MAX + 1;
    CHECK_EQ_I64(test, bench_send_payload(RESERVATIONS_BOOK, &book, sizeof book, filled(1 + book.phone_bytes, 'a')), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).field, 2);
    book.phone_bytes = 0;
    book.email_bytes = RESERVATIONS_EMAIL_MAX + 1;
    CHECK_EQ_I64(test, bench_send_payload(RESERVATIONS_BOOK, &book, sizeof book, filled(1 + book.email_bytes, 'a')), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).field, 3);
    book.email_bytes = 0;
    book.notes_bytes = RESERVATIONS_NOTES_MAX + 1;
    CHECK_EQ_I64(test, bench_send_payload(RESERVATIONS_BOOK, &book, sizeof book, filled(1 + book.notes_bytes, 'a')), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).field, FIELD_NOTES);
}

static void t_a_reason_or_notes_over_the_tail_limit_is_stopped_by_the_layout(ctest_t *test) {
    reservations_update update = {.call = resv_change_bench_call(RESERVATIONS_TOOL_UPDATE), .fields = RESERVATIONS_CHANGE_NOTES};
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_cancel_request(1, filled(RESERVATIONS_REASON_MAX, 'r')), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
    CHECK_EQ_I64(test, bench_cancel_request(1, filled(RESERVATIONS_REASON_MAX + 1, 'r')), EVTEST_INVALID);
    resv_change_bench_id(update.reservation, 1);
    update.notes_bytes = RESERVATIONS_NOTES_MAX + 1;
    CHECK_EQ_I64(test, bench_send_payload(RESERVATIONS_UPDATE, &update, sizeof update, filled(RESERVATIONS_NOTES_MAX + 1, 'n')),
                 EVTEST_INVALID);
}

static void t_a_text_that_is_not_utf8_is_bad_text_with_its_field(ctest_t *test) {
    bench_booking booking = {.event = 1, .table = "booth-9", .party = 3, .name = "Mira", .phone = "\xFF\xFE", .email = "\xC3"};
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).field, 2);
    booking.phone = "0101";
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).field, 3);
    booking.email = "\xC3\xA9@example.com";
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
}

static void t_a_bad_text_is_judged_before_the_pool(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK(test, fill_pool());
    CHECK_EQ_U64(test, named_reason("\xFF", filled(pool_left(), 'q')), RESERVATIONS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).field, FIELD_NAME);
}

CTEST_SUITE("resv_change_text",
            {"the_text_pool_fills_exactly_then_refuses", t_the_text_pool_fills_exactly_then_refuses},
            {"the_first_text_that_does_not_fit_names_its_field", t_the_first_text_that_does_not_fit_names_its_field},
            {"a_refused_text_leaves_no_change_waiting", t_a_refused_text_leaves_no_change_waiting},
            {"a_forgotten_change_frees_its_texts_for_the_new_request", t_a_forgotten_change_frees_its_texts_for_the_new_request},
            {"a_full_pool_refuses_the_same_notes_when_nothing_is_freed", t_a_full_pool_refuses_the_same_notes_when_nothing_is_freed},
            {"each_text_limit_is_taken_and_one_byte_more_is_bad_text", t_each_text_limit_is_taken_and_one_byte_more_is_bad_text},
            {"a_phone_email_and_notes_over_their_limits_are_bad_text", t_a_phone_email_and_notes_over_their_limits_are_bad_text},
            {"a_reason_or_notes_over_the_tail_limit_is_stopped_by_the_layout",
             t_a_reason_or_notes_over_the_tail_limit_is_stopped_by_the_layout},
            {"a_text_that_is_not_utf8_is_bad_text_with_its_field", t_a_text_that_is_not_utf8_is_bad_text_with_its_field},
            {"a_bad_text_is_judged_before_the_pool", t_a_bad_text_is_judged_before_the_pool})

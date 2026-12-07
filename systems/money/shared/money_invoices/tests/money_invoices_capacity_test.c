#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"

enum { IBAN_BYTES = 22, FIRST_FILLED = 100000 };

static const char long_note[] = "a note of thirty bytes exactly!";

static void leave_pool_bytes(uint32_t free_bytes) {
    bench_slice_to_change()->text_used = MONEY_INVOICES_POOL_BYTES - free_bytes;
}

static void iban_of_number(uint32_t number, char text[IBAN_BYTES]) {
    memcpy(text, "BG00XMPL", 8);
    for (uint32_t position = 0; position < 14; position++) {
        text[21 - position] = (char)('0' + number % 10u);
        number /= 10u;
    }
}

static void fill_ibans(uint32_t count) {
    money_invoices_slice *state = bench_slice_to_change();
    for (uint32_t entry = 0; entry < count; entry++) {
        iban_of_number(FIRST_FILLED + entry, state->ibans[entry].iban);
        state->ibans[entry].length = IBAN_BYTES;
    }
    state->n_ibans = count;
}

static void t_the_last_record_is_accepted_and_one_more_is_full(ctest_t *test) {
    money_invoices_space space;
    CHECK(test, money_invoices_bench_open());
    bench_direct_files(MONEY_INVOICES_CAP - 1u);
    CHECK_EQ_U64(test, bench_slice()->n_records, MONEY_INVOICES_CAP - 1u);
    bench_slice_to_change()->text_used = 0;
    CHECK_EQ_I64(test, bench_add_file(MONEY_INVOICES_CAP, MONEY_INVOICES_CAP), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_records, MONEY_INVOICES_CAP);
    CHECK(test, money_invoices_exists(bench_slice(), MONEY_INVOICES_CAP));
    CHECK_EQ_I64(test, bench_add_file(MONEY_INVOICES_CAP + 1u, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_records, MONEY_INVOICES_CAP);
    CHECK_EQ_U64(test, bench_slice()->n_rejected, 1);
    CHECK(test, money_invoices_space_of(bench_slice(), &space));
    CHECK_EQ_U64(test, space.records_free, 0);
    CHECK(test, !money_invoices_exists(bench_slice(), MONEY_INVOICES_CAP + 1u));
}

static void t_the_last_pool_bytes_take_a_file_and_one_less_does_not(ctest_t *test) {
    uint32_t needed = (uint32_t)strlen(bench_path) + (uint32_t)strlen(bench_drive_id);
    money_invoices_space space;
    CHECK(test, money_invoices_bench_open());
    leave_pool_bytes(needed - 1u);
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_refused, 1);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->text_missing, MONEY_INVOICES_MISSING_DRIVE_ID);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_PATH), bench_path));
    CHECK_EQ_U64(test, money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_DRIVE_ID).len, 0);
    leave_pool_bytes(needed);
    CHECK_EQ_I64(test, bench_add_file(2, 2), EVTEST_OK);
    CHECK(test, money_invoices_space_of(bench_slice(), &space));
    CHECK_EQ_U64(test, space.text_free, 0);
    CHECK_EQ_U64(test, bench_slice()->n_refused, 1);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 2)->text_missing, 0);
}

static void t_every_text_fact_needs_its_pool_bytes(ctest_t *test) {
    invoices_reading_set reading = bench_reading(1, bench_today(), 0);
    bench_words words = {"Twenty Char Supplier", "0123456789", "BG123456789", "nine note", NULL, NULL, NULL};
    bench_words number = {NULL, "0123456789AB", NULL, NULL, NULL, NULL, NULL};
    invoices_corrected correction = bench_correction(1, bench_bit(INVOICES_FIELD_NUMBER));
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    leave_pool_bytes(20 + 10 + 11 + 9 - 1);
    CHECK_EQ_I64(test, bench_read(&reading, &words), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_refused, 1);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->text_missing, MONEY_INVOICES_MISSING_READER_NOTE);
    leave_pool_bytes(20 + 10 + 11 + 9);
    CHECK_EQ_I64(test, bench_read(&reading, &words), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_refused, 1);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_READER_NOTE), "nine note"));
    leave_pool_bytes(11);
    CHECK_EQ_I64(test, bench_correct(&correction, &number), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_refused, 2);
    leave_pool_bytes(12);
    CHECK_EQ_I64(test, bench_correct(&correction, &number), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_refused, 2);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_NUMBER), "0123456789AB"));
}

static void t_a_mark_and_an_elsewhere_payment_need_their_pool_bytes(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    leave_pool_bytes(sizeof long_note - 2u);
    CHECK_EQ_I64(test, money_invoices_bench_mark(1, long_note), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_refused, 1);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->text_missing, MONEY_INVOICES_MISSING_PERSON_NOTE);
    leave_pool_bytes(sizeof long_note - 1u);
    CHECK_EQ_I64(test, bench_pay(1, INVOICES_PAID_ELSEWHERE, 0, long_note), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_refused, 1);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->text_missing, 0);
    CHECK_EQ_I64(test, bench_pay(1, INVOICES_PAID_BY_REQUEST, 3, NULL), EVTEST_OK);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_PERSON_NOTE), long_note));
}

static void t_a_longer_text_takes_new_room_and_a_shorter_one_none(ctest_t *test) {
    uint32_t used;
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, money_invoices_bench_text(1, INVOICES_FIELD_READER_NOTE, "twelve bytes"), EVTEST_OK);
    used = bench_slice()->text_used;
    CHECK_EQ_I64(test, money_invoices_bench_text(1, INVOICES_FIELD_READER_NOTE, "short"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->text_used, used);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_READER_NOTE), "short"));
    CHECK_EQ_I64(test, money_invoices_bench_text(1, INVOICES_FIELD_READER_NOTE, "a note of fifteen"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->text_used, used + 17u);
    CHECK_EQ_I64(test, money_invoices_bench_text(1, INVOICES_FIELD_READER_NOTE, "twelve bytes"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->text_used, used + 17u);
}

static void t_a_text_the_pool_cannot_hold_leaves_the_slot_empty(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, money_invoices_bench_text(1, INVOICES_FIELD_READER_NOTE, "kept"), EVTEST_OK);
    leave_pool_bytes(5);
    CHECK_EQ_I64(test, money_invoices_bench_text(1, INVOICES_FIELD_READER_NOTE, "a longer note than that"), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_READER_NOTE).len, 0);
    CHECK_EQ_U64(test, bench_slice()->n_refused, 1);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->text_missing, MONEY_INVOICES_MISSING_READER_NOTE);
    CHECK_EQ_I64(test, money_invoices_bench_text(1, INVOICES_FIELD_READER_NOTE, "four"), EVTEST_OK);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_READER_NOTE), "four"));
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->text_missing, 0);
}

static void t_the_last_iban_entry_is_taken_and_one_more_is_full(ctest_t *test) {
    char fresh[IBAN_BYTES + 1] = {0};
    bench_words words = bench_words_all();
    invoices_reading_set reading = bench_reading(1, bench_today(), 0);
    CHECK(test, money_invoices_bench_open());
    fill_ibans(MONEY_INVOICES_IBANS_CAP - 1u);
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    iban_of_number(7001, fresh);
    words.iban = fresh;
    CHECK_EQ_I64(test, bench_read(&reading, &words), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_ibans, MONEY_INVOICES_IBANS_CAP);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->iban, MONEY_INVOICES_IBANS_CAP);
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_IBAN), fresh));
}

static void t_a_new_iban_while_the_table_is_full_is_refused(ctest_t *test) {
    char fresh[IBAN_BYTES + 1] = {0};
    char known[IBAN_BYTES + 1] = {0};
    invoices_corrected correction = bench_correction(1, bench_bit(INVOICES_FIELD_IBAN));
    bench_words given = {NULL, NULL, NULL, NULL, NULL, NULL, fresh};
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    fill_ibans(MONEY_INVOICES_IBANS_CAP);
    iban_of_number(7001, fresh);
    iban_of_number(FIRST_FILLED + 5u, known);
    CHECK_EQ_I64(test, bench_correct(&correction, &given), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->iban, 0);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->text_missing, MONEY_INVOICES_MISSING_IBAN);
    CHECK_EQ_U64(test, bench_slice()->n_rejected, 1);
    given.iban = known;
    CHECK_EQ_I64(test, bench_correct(&correction, &given), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->iban, 6);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->text_missing, 0);
    CHECK_EQ_U64(test, bench_slice()->n_ibans, MONEY_INVOICES_IBANS_CAP);
}

CTEST_SUITE("money_invoices_capacity",
    {"the_last_record_is_accepted_and_one_more_is_full", t_the_last_record_is_accepted_and_one_more_is_full},
    {"the_last_pool_bytes_take_a_file_and_one_less_does_not",
     t_the_last_pool_bytes_take_a_file_and_one_less_does_not},
    {"every_text_fact_needs_its_pool_bytes", t_every_text_fact_needs_its_pool_bytes},
    {"a_mark_and_an_elsewhere_payment_need_their_pool_bytes", t_a_mark_and_an_elsewhere_payment_need_their_pool_bytes},
    {"a_longer_text_takes_new_room_and_a_shorter_one_none", t_a_longer_text_takes_new_room_and_a_shorter_one_none},
    {"a_text_the_pool_cannot_hold_leaves_the_slot_empty", t_a_text_the_pool_cannot_hold_leaves_the_slot_empty},
    {"the_last_iban_entry_is_taken_and_one_more_is_full", t_the_last_iban_entry_is_taken_and_one_more_is_full},
    {"a_new_iban_while_the_table_is_full_is_refused", t_a_new_iban_while_the_table_is_full_is_refused})

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"

static bool counted_file(const invoices_file_added *file, const bench_tail *tail) {
    return bench_only_counted(INVOICES_FILE_ADDED, file, sizeof *file, tail);
}

static void t_a_file_with_a_bad_id_is_only_counted(ctest_t *test) {
    invoices_file_added file = bench_file(0, 1);
    bench_tail tail = bench_tail_of(bench_path, bench_drive_id, NULL, NULL);
    CHECK(test, money_invoices_bench_open());
    CHECK(test, counted_file(&file, &tail));
    file.invoice = 2;
    CHECK(test, counted_file(&file, &tail));
    file.invoice = MONEY_INVOICES_CAP + 1u;
    CHECK(test, counted_file(&file, &tail));
    file.invoice = UINT32_MAX;
    CHECK(test, counted_file(&file, &tail));
    CHECK_EQ_U64(test, bench_slice()->n_records, 0);
}

static void t_a_file_whose_texts_do_not_fit_its_tail_is_only_counted(ctest_t *test) {
    invoices_file_added file = bench_file(1, 1);
    bench_tail whole = bench_tail_of(bench_path, bench_drive_id, NULL, NULL);
    bench_tail shorter = bench_tail_of(bench_path, NULL, NULL, NULL);
    bench_tail longer = bench_tail_of(bench_path, bench_drive_id, "x", NULL);
    CHECK(test, money_invoices_bench_open());
    CHECK(test, counted_file(&file, &shorter));
    CHECK(test, counted_file(&file, &longer));
    file.path_len = INVOICES_PATH_MAX + 1;
    CHECK(test, counted_file(&file, &whole));
    file = bench_file(1, 1);
    file.drive_id_len = INVOICES_DRIVE_ID_MAX + 1;
    CHECK(test, counted_file(&file, &whole));
    CHECK_EQ_U64(test, bench_slice()->n_records, 0);
}

static bool counted_reading(const invoices_reading_set *reading, const bench_tail *tail) {
    return bench_only_counted(INVOICES_READING_SET, reading, sizeof *reading, tail);
}

static void t_a_reading_whose_texts_do_not_fit_its_tail_is_only_counted(ctest_t *test) {
    invoices_reading_set reading = bench_reading(1, bench_today(), 0);
    bench_words words = bench_words_all();
    bench_tail tail = bench_reading_tail(&words);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    bench_fill_reading(&reading, &words);
    reading.supplier_len++;
    CHECK(test, counted_reading(&reading, &tail));
    bench_fill_reading(&reading, &words);
    reading.note_len = 1;
    CHECK(test, counted_reading(&reading, &tail));
    bench_fill_reading(&reading, &words);
    reading.supplier_len = INVOICES_SUPPLIER_MAX + 1;
    CHECK(test, counted_reading(&reading, &tail));
    bench_fill_reading(&reading, &words);
    reading.vat_no_len = INVOICES_VAT_NO_MAX + 1;
    CHECK(test, counted_reading(&reading, &tail));
    bench_fill_reading(&reading, &words);
    reading.number_len = INVOICES_NUMBER_MAX + 1;
    CHECK(test, counted_reading(&reading, &tail));
}

static void t_a_reading_with_a_code_length_past_its_array_is_only_counted(ctest_t *test) {
    invoices_reading_set reading = bench_reading(1, bench_today(), 0);
    bench_tail none = bench_tail_of(NULL, NULL, NULL, NULL);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    reading.eik_len = INVOICES_EIK_MAX + 1;
    CHECK(test, counted_reading(&reading, &none));
    reading = bench_reading(1, bench_today(), 0);
    reading.bic_len = INVOICES_BIC_MAX + 1;
    CHECK(test, counted_reading(&reading, &none));
    reading = bench_reading(1, bench_today(), 0);
    reading.iban_len = INVOICES_IBAN_MAX + 1;
    CHECK(test, counted_reading(&reading, &none));
    reading = bench_reading(1, bench_today(), 0);
    reading.iban_len = UINT8_MAX;
    CHECK(test, counted_reading(&reading, &none));
}

static bool counted_correction(const invoices_corrected *correction, const bench_tail *tail) {
    return bench_only_counted(INVOICES_CORRECTED, correction, sizeof *correction, tail);
}

static void t_a_correction_that_does_not_fit_its_tail_is_only_counted(ctest_t *test) {
    invoices_corrected correction = bench_correction(1, bench_bit(INVOICES_FIELD_SUPPLIER));
    bench_words words = {bench_supplier, NULL, NULL, NULL, NULL, NULL, NULL};
    bench_tail tail = bench_correction_tail(&words);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    bench_fill_correction(&correction, &words);
    correction.supplier_len++;
    CHECK(test, counted_correction(&correction, &tail));
    bench_fill_correction(&correction, &words);
    correction.number_len = 1;
    CHECK(test, counted_correction(&correction, &tail));
    correction.number_len = 0;
    correction.iban_len = INVOICES_IBAN_MAX + 1;
    CHECK(test, counted_correction(&correction, &tail));
    correction.iban_len = 0;
    correction.eik_len = INVOICES_EIK_MAX + 1;
    CHECK(test, counted_correction(&correction, &tail));
    correction.eik_len = 0;
    correction.bic_len = INVOICES_BIC_MAX + 1;
    CHECK(test, counted_correction(&correction, &tail));
}

static void t_a_mark_and_a_payment_that_do_not_fit_their_tail_are_only_counted(ctest_t *test) {
    invoices_marked marked = bench_marked(1, "note");
    invoices_payment_set payment = bench_payment(1, INVOICES_PAID_ELSEWHERE, 0);
    bench_tail note = bench_tail_of("note", NULL, NULL, NULL);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    marked.note_len = 5;
    CHECK(test, bench_only_counted(INVOICES_MARKED, &marked, sizeof marked, &note));
    marked.note_len = INVOICES_NOTE_MAX + 1;
    CHECK(test, bench_only_counted(INVOICES_MARKED, &marked, sizeof marked, &note));
    payment.note_len = 3;
    CHECK(test, bench_only_counted(INVOICES_PAYMENT_SET, &payment, sizeof payment, &note));
    payment.note_len = INVOICES_NOTE_MAX + 1;
    CHECK(test, bench_only_counted(INVOICES_PAYMENT_SET, &payment, sizeof payment, &note));
}

static void t_a_text_set_with_no_slot_or_a_bad_length_or_owner_is_only_counted(ctest_t *test) {
    invoices_text_set made = bench_text_set(1, INVOICES_FIELD_EIK, "x");
    bench_tail one = bench_tail_of("x", NULL, NULL, NULL);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    CHECK(test, bench_only_counted(INVOICES_TEXT_SET, &made, sizeof made, &one));
    made = bench_text_set(1, INVOICES_FIELD_NUMBER, "x");
    made.text_bytes = 2;
    CHECK(test, bench_only_counted(INVOICES_TEXT_SET, &made, sizeof made, &one));
    made.text_bytes = 0;
    CHECK(test, bench_only_counted(INVOICES_TEXT_SET, &made, sizeof made, &(bench_tail){.bytes = NULL, .length = 0}));
    made = bench_text_set(2, INVOICES_FIELD_NUMBER, "x");
    CHECK(test, bench_only_counted(INVOICES_TEXT_SET, &made, sizeof made, &one));
    made = bench_text_set(0, INVOICES_FIELD_NUMBER, "x");
    CHECK(test, bench_only_counted(INVOICES_TEXT_SET, &made, sizeof made, &one));
}

static void t_a_text_set_longer_than_its_field_allows_is_only_counted(ctest_t *test) {
    char text[INVOICES_PATH_MAX + 1];
    invoices_text_set made;
    bench_tail tail;
    memset(text, 'a', sizeof text - 1u);
    text[sizeof text - 1u] = 0;
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    made = bench_text_set(1, INVOICES_FIELD_NUMBER, text);
    tail = bench_tail_of(text, NULL, NULL, NULL);
    CHECK(test, bench_only_counted(INVOICES_TEXT_SET, &made, sizeof made, &tail));
    made.field = INVOICES_FIELD_VAT_NO;
    CHECK(test, bench_only_counted(INVOICES_TEXT_SET, &made, sizeof made, &tail));
    made.field = INVOICES_FIELD_DRIVE_ID;
    CHECK(test, bench_only_counted(INVOICES_TEXT_SET, &made, sizeof made, &tail));
    made.field = INVOICES_FIELD_READER_NOTE;
    CHECK(test, bench_only_counted(INVOICES_TEXT_SET, &made, sizeof made, &tail));
    made.field = INVOICES_FIELD_PATH;
    CHECK_EQ_I64(test, bench_fold_tail(INVOICES_TEXT_SET, &made, sizeof made, &tail), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_PATH).len, INVOICES_PATH_MAX);
}

static void t_the_facts_of_an_unknown_invoice_are_only_counted(ctest_t *test) {
    invoices_reading_set reading = bench_reading(7, bench_today(), 0);
    invoices_corrected correction = bench_correction(7, bench_bit(MONEY_INVOICES_FIELD_NET));
    invoices_marked marked = bench_marked(7, NULL);
    invoices_payment_set payment = bench_payment(7, INVOICES_PAID_BY_REQUEST, 1);
    bench_tail none = bench_tail_of(NULL, NULL, NULL, NULL);
    CHECK(test, money_invoices_bench_open());
    CHECK(test, counted_reading(&reading, &none));
    CHECK(test, counted_correction(&correction, &none));
    CHECK(test, bench_only_counted(INVOICES_MARKED, &marked, sizeof marked, &none));
    CHECK(test, bench_only_counted(INVOICES_PAYMENT_SET, &payment, sizeof payment, &none));
    reading.invoice = 0;
    CHECK(test, counted_reading(&reading, &none));
    reading.invoice = UINT32_MAX;
    CHECK(test, counted_reading(&reading, &none));
}

CTEST_SUITE("money_invoices_range",
    {"a_file_with_a_bad_id_is_only_counted", t_a_file_with_a_bad_id_is_only_counted},
    {"a_file_whose_texts_do_not_fit_its_tail_is_only_counted",
     t_a_file_whose_texts_do_not_fit_its_tail_is_only_counted},
    {"a_reading_whose_texts_do_not_fit_its_tail_is_only_counted",
     t_a_reading_whose_texts_do_not_fit_its_tail_is_only_counted},
    {"a_reading_with_a_code_length_past_its_array_is_only_counted",
     t_a_reading_with_a_code_length_past_its_array_is_only_counted},
    {"a_correction_that_does_not_fit_its_tail_is_only_counted",
     t_a_correction_that_does_not_fit_its_tail_is_only_counted},
    {"a_mark_and_a_payment_that_do_not_fit_their_tail_are_only_counted",
     t_a_mark_and_a_payment_that_do_not_fit_their_tail_are_only_counted},
    {"a_text_set_with_no_slot_or_a_bad_length_or_owner_is_only_counted",
     t_a_text_set_with_no_slot_or_a_bad_length_or_owner_is_only_counted},
    {"a_text_set_longer_than_its_field_allows_is_only_counted",
     t_a_text_set_longer_than_its_field_allows_is_only_counted},
    {"the_facts_of_an_unknown_invoice_are_only_counted", t_the_facts_of_an_unknown_invoice_are_only_counted})

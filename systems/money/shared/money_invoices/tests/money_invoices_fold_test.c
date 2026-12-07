#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"

static money_invoices_slice kept;

static void t_file_added_appends_in_order_and_counts_a_gap(ctest_t *test) {
    invoices_file_added first = bench_file(1, 1);
    invoices_file_added gap = bench_file(3, 3);
    bench_tail tail = bench_tail_of(bench_path, bench_drive_id, NULL, NULL);
    const money_invoices_record *record;
    CHECK(test, money_invoices_bench_open());
    CHECK(test, bench_twice_same(INVOICES_FILE_ADDED, &first, sizeof first, &tail));
    CHECK_EQ_U64(test, bench_slice()->n_records, 1);
    record = money_invoices_record_of(bench_slice(), 1);
    CHECK_EQ_U64(test, record->reader_state, INVOICES_NEW);
    CHECK_EQ_U64(test, record->mime, INVOICES_MIME_PDF);
    CHECK_EQ_I64(test, record->modified_utc, BENCH_NOW_S - 20 * BENCH_DAY_S - 3600);
    CHECK_EQ_I64(test, record->seen_utc, BENCH_NOW_S - 20 * BENCH_DAY_S);
    CHECK_EQ_U64(test, record->text[MONEY_INVOICES_SLOT_PATH].length, strlen(bench_path));
    CHECK_EQ_U64(test, bench_slice()->text_used, strlen(bench_path) + strlen(bench_drive_id));
    CHECK_EQ_I64(test, bench_fold_tail(INVOICES_FILE_ADDED, &gap, sizeof gap, &tail), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_records, 1);
    CHECK_EQ_U64(test, bench_slice()->n_rejected, 1);
}

static void t_a_known_file_added_again_changes_nothing(ctest_t *test) {
    invoices_file_added again = bench_file(1, 9);
    bench_tail tail = bench_tail_of(bench_path, bench_drive_id, NULL, NULL);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    memcpy(&kept, bench_slice(), sizeof kept);
    CHECK_EQ_I64(test, bench_fold_tail(INVOICES_FILE_ADDED, &again, sizeof again, &tail), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_slice(), sizeof kept, &kept, sizeof kept);
}

static void t_a_reading_replaces_values_and_its_codes(ctest_t *test) {
    invoices_reading_set reading = bench_reading(1, bench_today(), bench_today() + 9);
    bench_words words = bench_words_all();
    bench_tail tail = bench_reading_tail(&words);
    const money_invoices_record *record;
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    reading.review = 3;
    bench_fill_reading(&reading, &words);
    CHECK(test, bench_twice_same(INVOICES_READING_SET, &reading, sizeof reading, &tail));
    record = money_invoices_record_of(bench_slice(), 1);
    CHECK_EQ_I64(test, record->due_day, bench_today() + 9);
    CHECK_EQ_U64(test, record->review, 3);
    CHECK_EQ_U64(test, record->text_missing, 0);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_SUPPLIER), bench_supplier));
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_NUMBER), bench_number));
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_VAT_NO), bench_vat_no));
    CHECK_EQ_U64(test, money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_READER_NOTE).len, 0);
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_EIK), bench_eik));
    reading.invoice = 2;
    CHECK_EQ_I64(test, bench_fold_tail(INVOICES_READING_SET, &reading, sizeof reading, &tail), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_rejected, 1);
}

static void t_a_reading_without_a_code_clears_the_one_it_had(ctest_t *test) {
    invoices_reading_set reading = bench_reading(1, bench_today(), 0);
    bench_words words = bench_words_all();
    bench_words bare = bench_words_none();
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    CHECK_EQ_I64(test, bench_read(&reading, &bare), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_code(bench_slice(), 1, INVOICES_FIELD_EIK).len, 0);
    CHECK_EQ_U64(test, money_invoices_code(bench_slice(), 1, INVOICES_FIELD_BIC).len, 0);
    CHECK_EQ_U64(test, money_invoices_code(bench_slice(), 1, INVOICES_FIELD_IBAN).len, 0);
    CHECK_EQ_U64(test, money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_SUPPLIER).len, 0);
    CHECK_EQ_I64(test, bench_read(&reading, &words), EVTEST_OK);
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_IBAN), money_invoices_bench_iban));
    CHECK_EQ_U64(test, bench_slice()->n_ibans, 1);
}

static void t_a_correction_applies_the_person_layer(ctest_t *test) {
    invoices_reading_set reading = bench_reading(0, bench_today(), 0);
    invoices_corrected correction = bench_correction(1, (uint16_t)(bench_bit(INVOICES_FIELD_EIK) | bench_bit(INVOICES_FIELD_IBAN) |
                                                                     bench_bit(MONEY_INVOICES_FIELD_NET) |
                                                                     bench_bit(MONEY_INVOICES_FIELD_PRINTED_PAID)));
    bench_words words = bench_words_all();
    bench_words given = {NULL, NULL, NULL, NULL, bench_eik_other, NULL, NULL};
    const money_invoices_record *record;
    CHECK(test, money_invoices_bench_open());
    reading.flags = INVOICES_FLAG_CLAUDE;
    reading.review = (uint16_t)(bench_bit(MONEY_INVOICES_FIELD_NET) | bench_bit(MONEY_INVOICES_FIELD_VAT));
    CHECK_EQ_U64(test, bench_invoice_worded(1, &reading, &words), 1);
    correction.net_cents = 1;
    correction.flags = INVOICES_FLAG_PRINTED_PAID;
    CHECK_EQ_I64(test, bench_correct(&correction, &given), EVTEST_OK);
    record = money_invoices_record_of(bench_slice(), 1);
    CHECK_EQ_I64(test, record->net_cents, 1);
    CHECK_EQ_U64(test, record->flags, INVOICES_FLAG_PRINTED_PAID | INVOICES_FLAG_CLAUDE);
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_EIK), bench_eik_other));
    CHECK_EQ_U64(test, record->iban, 0);
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_BIC), bench_bic));
    CHECK_EQ_U64(test, record->corrected, correction.fields);
    CHECK_EQ_U64(test, record->review, bench_bit(MONEY_INVOICES_FIELD_VAT));
    CHECK_EQ_U64(test, record->verdict, MONEY_INVOICES_VERDICT_INVOICE);
    CHECK_EQ_U64(test, record->decided_by, BENCH_PERSON);
    CHECK_EQ_U64(test, record->kind, INVOICES_KIND_INVOICE);
}

static void t_a_correction_applied_twice_gives_the_same_bytes(ctest_t *test) {
    invoices_corrected correction = bench_correction(1, (uint16_t)(bench_bit(INVOICES_FIELD_SUPPLIER) |
                                                                     bench_bit(MONEY_INVOICES_FIELD_GROSS)));
    bench_words given = {bench_supplier_cyrillic, NULL, NULL, NULL, NULL, NULL, NULL};
    bench_tail tail = bench_correction_tail(&given);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    correction.gross_cents = 51000;
    bench_fill_correction(&correction, &given);
    CHECK(test, bench_twice_same(INVOICES_CORRECTED, &correction, sizeof correction, &tail));
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_SUPPLIER), bench_supplier_cyrillic));
    CHECK_EQ_I64(test, money_invoices_record_of(bench_slice(), 1)->gross_cents, 51000);
}

static void t_marks_and_payments_fold(ctest_t *test) {
    invoices_marked marked = bench_marked(1, "scanned");
    invoices_payment_set payment = bench_payment(1, INVOICES_PAID_BY_LEDGER, 4);
    bench_tail note = bench_tail_of("scanned", NULL, NULL, NULL);
    bench_tail none = bench_tail_of(NULL, NULL, NULL, NULL);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    CHECK(test, bench_twice_same(INVOICES_MARKED, &marked, sizeof marked, &note));
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->verdict, MONEY_INVOICES_VERDICT_NOT_INVOICE);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->decided_by, BENCH_PERSON);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_PERSON_NOTE), "scanned"));
    CHECK(test, bench_twice_same(INVOICES_PAYMENT_SET, &payment, sizeof payment, &none));
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->paid_by, INVOICES_PAID_BY_LEDGER);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->paid_ref, 4);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_PERSON_NOTE), "scanned"));
    marked.invoice = 9;
    payment.invoice = 9;
    CHECK_EQ_I64(test, bench_fold_tail(INVOICES_MARKED, &marked, sizeof marked, &note), EVTEST_OK);
    CHECK_EQ_I64(test, bench_fold_tail(INVOICES_PAYMENT_SET, &payment, sizeof payment, &none), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_rejected, 2);
}

static void t_rejections_count_and_saturate(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_reject(1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_rejected, 1);
    bench_slice_to_change()->n_rejected = UINT32_MAX;
    CHECK_EQ_I64(test, bench_reject(1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_rejected, UINT32_MAX);
}

static void t_text_set_replaces_one_text_of_an_invoice(ctest_t *test) {
    invoices_text_set made = bench_text_set(1, INVOICES_FIELD_READER_NOTE, "a payroll list");
    bench_tail tail = bench_tail_of("a payroll list", NULL, NULL, NULL);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    CHECK(test, bench_twice_same(INVOICES_TEXT_SET, &made, sizeof made, &tail));
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_READER_NOTE), "a payroll list"));
    CHECK_EQ_U64(test, bench_slice()->text_used, strlen(bench_path) + strlen(bench_drive_id) + 14);
    CHECK_EQ_U64(test, bench_slice()->n_rejected, 0);
}

static void t_kinds_the_module_does_not_fold_change_nothing(ctest_t *test) {
    invoices_rejected other = bench_rejection(1);
    bench_tail none = {.bytes = NULL, .length = 0};
    CHECK(test, money_invoices_bench_open());
    bench_direct_tail(INVOICES_SUBMIT_FILE, &other, sizeof other, &none);
    bench_direct_tail(INVOICES_CALL_ASKED, &other, sizeof other, &none);
    memset(&kept, 0, sizeof kept);
    CHECK_EQ_MEM(test, bench_slice(), sizeof kept, &kept, sizeof kept);
}

static void t_a_correction_makes_a_record_without_a_kind_an_invoice(ctest_t *test) {
    invoices_corrected net = bench_correction(1, bench_bit(MONEY_INVOICES_FIELD_NET));
    invoices_corrected none = bench_correction(2, bench_bit(MONEY_INVOICES_FIELD_KIND));
    bench_words bare = bench_words_none();
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_add_file(2, 2), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->kind, 0);
    CHECK_EQ_I64(test, bench_correct(&net, &bare), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->kind, INVOICES_KIND_INVOICE);
    CHECK_EQ_I64(test, bench_correct(&none, &bare), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 2)->kind, 0);
}

static void t_a_correction_keeps_the_kind_a_reading_gave(ctest_t *test) {
    invoices_reading_set reading = bench_reading(1, bench_today(), 0);
    invoices_corrected net = bench_correction(1, bench_bit(MONEY_INVOICES_FIELD_NET));
    bench_words bare = bench_words_none();
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    reading.kind = INVOICES_KIND_PROFORMA;
    CHECK_EQ_I64(test, bench_read(&reading, &bare), EVTEST_OK);
    CHECK_EQ_I64(test, bench_correct(&net, &bare), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->kind, INVOICES_KIND_PROFORMA);
}

static void t_each_missing_bit_of_a_reading_lands_on_its_own_text(ctest_t *test) {
    static const uint8_t given[5] = {INVOICES_MISSING_SUPPLIER, INVOICES_MISSING_NUMBER, INVOICES_MISSING_VAT_NO,
                                     INVOICES_MISSING_NOTE, INVOICES_MISSING_IBAN};
    static const uint16_t kept_bits[5] = {MONEY_INVOICES_MISSING_SUPPLIER, MONEY_INVOICES_MISSING_NUMBER,
                                          MONEY_INVOICES_MISSING_VAT_NO, MONEY_INVOICES_MISSING_READER_NOTE,
                                          MONEY_INVOICES_MISSING_IBAN};
    invoices_reading_set reading = bench_reading(1, bench_today(), 0);
    bench_words bare = bench_words_none();
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    for (uint32_t index = 0; index < 5; index++) {
        reading.text_missing = given[index];
        CHECK_EQ_I64(test, bench_read(&reading, &bare), EVTEST_OK);
        CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->text_missing, kept_bits[index]);
    }
    reading.text_missing = 0;
    CHECK_EQ_I64(test, bench_read(&reading, &bare), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->text_missing, 0);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    CHECK_EQ_U64(test, bench_invoice(2, bench_today() - 3, bench_today() + 3), 2);
    CHECK_EQ_I64(test, money_invoices_bench_mark(2, "twice"), EVTEST_OK);
    CHECK_EQ_I64(test, bench_pay(1, INVOICES_PAID_ELSEWHERE, 0, "owner card"), EVTEST_OK);
    memcpy(&kept, bench_slice(), sizeof kept);
    CHECK(test, money_invoices_bench_refold());
    CHECK_EQ_MEM(test, bench_slice(), sizeof kept, &kept, sizeof kept);
}

CTEST_SUITE("money_invoices_fold",
    {"file_added_appends_in_order_and_counts_a_gap", t_file_added_appends_in_order_and_counts_a_gap},
    {"a_known_file_added_again_changes_nothing", t_a_known_file_added_again_changes_nothing},
    {"a_reading_replaces_values_and_its_codes", t_a_reading_replaces_values_and_its_codes},
    {"a_reading_without_a_code_clears_the_one_it_had", t_a_reading_without_a_code_clears_the_one_it_had},
    {"a_correction_applies_the_person_layer", t_a_correction_applies_the_person_layer},
    {"a_correction_applied_twice_gives_the_same_bytes", t_a_correction_applied_twice_gives_the_same_bytes},
    {"marks_and_payments_fold", t_marks_and_payments_fold},
    {"rejections_count_and_saturate", t_rejections_count_and_saturate},
    {"text_set_replaces_one_text_of_an_invoice", t_text_set_replaces_one_text_of_an_invoice},
    {"a_correction_makes_a_record_without_a_kind_an_invoice", t_a_correction_makes_a_record_without_a_kind_an_invoice},
    {"a_correction_keeps_the_kind_a_reading_gave", t_a_correction_keeps_the_kind_a_reading_gave},
    {"each_missing_bit_of_a_reading_lands_on_its_own_text", t_each_missing_bit_of_a_reading_lands_on_its_own_text},
    {"kinds_the_module_does_not_fold_change_nothing", t_kinds_the_module_does_not_fold_change_nothing},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state})

#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices/tests/invoices_bench.h"
#include "systems/money/invoices/invoices/tests/invoices_direct.h"

static bench_record found;

static void expect_reading_refused(ctest_t *test, const bench_reading *reading, uint8_t reason) {
    CHECK_EQ_U64(test, bench_send_reading(reading), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 2);
    CHECK_EQ_U64(test, bench_refusal(), reason);
    CHECK_EQ_U64(test, invoices_bench_rejected().command, INVOICES_COMMAND_PUT_READING);
    CHECK_EQ_U64(test, invoices_bench_rejected().invoice, reading->reading.invoice);
    CHECK_EQ_U64(test, bench_files_answer().outcome, INVOICES_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, bench_files_answer().refusal, reason);
}

static void t_a_read_invoice_stores_its_values_and_texts(ctest_t *test) {
    bench_reading reading;
    invoices_reading_set made;
    const money_invoices_slice *slice;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    reading = bench_read_of(1);
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK(test, invoices_bench_find(INVOICES_READING_SET, 0, &found));
    memcpy(&made, found.bytes, sizeof made);
    CHECK_EQ_U64(test, made.invoice, 1);
    CHECK_EQ_I64(test, made.gross_cents, 12000);
    CHECK_EQ_U64(test, made.iban_len, 22);
    CHECK_EQ_U64(test, made.text_missing, 0);
    CHECK_EQ_U64(test, bench_files_answer().reading_state, INVOICES_READ);
    CHECK_EQ_U64(test, bench_files_answer().result, INVOICES_RESULT_DONE);
    slice = bench_invoices();
    CHECK_EQ_U64(test, money_invoices_state_of(slice, 1), INVOICES_READ);
    CHECK_EQ_I64(test, money_invoices_due_day(slice, 1), BENCH_DAY + 9);
    CHECK(test, bench_text_is(money_invoices_text_of(slice, 1, INVOICES_FIELD_SUPPLIER), "Velvet Supplies Ltd"));
    CHECK(test, bench_text_is(money_invoices_text_of(slice, 1, INVOICES_FIELD_NUMBER), "VS-2026-0042"));
    CHECK(test, bench_text_is(money_invoices_text_of(slice, 1, INVOICES_FIELD_VAT_NO), "BG201234567"));
    CHECK(test, bench_text_is(money_invoices_code(slice, 1, INVOICES_FIELD_EIK), "201234567"));
    CHECK(test, bench_text_is(money_invoices_code(slice, 1, INVOICES_FIELD_BIC), "TSTBBGSF"));
    CHECK(test, bench_text_is(money_invoices_code(slice, 1, INVOICES_FIELD_IBAN), "BG00TSTB00000000000001"));
    CHECK_EQ_U64(test, slice->n_rejected, 0);
}

static void t_every_other_outcome_needs_only_a_reason(ctest_t *test) {
    static const uint8_t outcomes[3] = {INVOICES_UNREADABLE, INVOICES_NOT_INVOICE, INVOICES_SKIPPED};
    CHECK(test, invoices_bench_open());
    for (uint32_t index = 0; index < 3; index++) {
        bench_reading reading = bench_other_of(index + 1u, outcomes[index], "");
        CHECK_EQ_U64(test, invoices_bench_add_file(index + 1u), index + 1u);
        expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
        reading.note = "scan is blurred";
        CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
        CHECK_EQ_U64(test, bench_count_of(INVOICES_READING_SET), 1);
        CHECK_EQ_U64(test, bench_files_answer().reading_state, outcomes[index]);
        CHECK_EQ_U64(test, money_invoices_state_of(bench_invoices(), index + 1u), outcomes[index]);
        CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), index + 1u, INVOICES_FIELD_READER_NOTE),
                                  "scan is blurred"));
    }
}

static void t_a_reading_that_is_not_read_carries_no_values(ctest_t *test) {
    bench_reading reading = bench_other_of(1, INVOICES_UNREADABLE, "torn");
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    reading.reading.gross_cents = 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_other_of(1, INVOICES_UNREADABLE, "torn");
    reading.supplier = "Somebody";
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_other_of(1, INVOICES_UNREADABLE, "torn");
    reading.reading.iban_len = 22;
    memcpy(reading.reading.iban, "BG00TSTB00000000000001", 22);
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_other_of(1, INVOICES_UNREADABLE, "torn");
    reading.reading.flags = INVOICES_FLAG_PRINTED_PAID;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading.reading.flags = INVOICES_FLAG_CLAUDE;
    reading.reading.confidence[3] = 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading.reading.confidence[3] = 0;
    reading.reading.review = 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading.reading.review = 0;
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_READING_SET), 1);
}

static void t_a_read_reading_refuses_bad_numbers(ctest_t *test) {
    bench_reading reading = bench_read_of(1);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    reading.reading.kind = 0;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading.reading.kind = INVOICES_KIND_PROFORMA + 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_read_of(1);
    reading.reading.method = INVOICES_METHOD_OTHER + 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_read_of(1);
    reading.reading.flags = 4;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_read_of(1);
    reading.reading.currency = INVOICES_CURRENCY_MAX + 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_invoices(), 1), INVOICES_NEW);
}

static void t_a_read_reading_refuses_bad_ranges(ctest_t *test) {
    bench_reading reading = bench_read_of(1);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    reading.reading.confidence[15] = INVOICES_CONFIDENCE_MAX + 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_read_of(1);
    reading.reading.outcome = INVOICES_NEW;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading.reading.outcome = INVOICES_SKIPPED + 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_read_of(0);
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_read_of(1);
    reading.reading.reserved_tail[5] = 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_invoices(), 1), INVOICES_NEW);
}

static void t_a_read_reading_refuses_bad_texts(ctest_t *test) {
    bench_reading reading = bench_read_of(1);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    reading.vat_no = "BG1";
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading.vat_no = "bg201234567";
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_read_of(1);
    reading.supplier = "Velvet\nSupplies";
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_read_of(1);
    reading.note = "\xff";
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_read_of(1);
    reading.supplier = invoices_bench_repeat("s", INVOICES_SUPPLIER_MAX + 1);
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_read_of(1);
    reading.reading.eik[0] = 'A';
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading = bench_read_of(1);
    reading.reading.iban_len = INVOICES_IBAN_MAX + 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
}

static void t_dates_amounts_and_unknown_records_in_check_order(ctest_t *test) {
    bench_reading reading = bench_read_of(1);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    reading.reading.due_day = INVOICES_DAY_MAX + 1;
    reading.reading.gross_cents = INVOICES_AMOUNT_MAX_CENTS + 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_DATE);
    reading.reading.due_day = INVOICES_DAY_MIN - 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_DATE);
    reading.reading.due_day = 0;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_AMOUNT);
    reading.reading.gross_cents = -INVOICES_AMOUNT_MAX_CENTS - 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_AMOUNT);
    reading.reading.gross_cents = -INVOICES_AMOUNT_MAX_CENTS;
    reading.reading.invoice = 2;
    expect_reading_refused(test, &reading, INVOICES_REJECT_UNKNOWN);
    reading.reading.invoice = 1;
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_files_answer().result, INVOICES_RESULT_DONE);
}

static void t_the_first_failure_wins(ctest_t *test) {
    bench_reading reading = bench_read_of(7);
    CHECK(test, bench_open_direct());
    reading.reading.kind = 0;
    reading.reading.due_day = 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_FIELD);
    reading.reading.kind = INVOICES_KIND_INVOICE;
    expect_reading_refused(test, &reading, INVOICES_REJECT_BAD_DATE);
}

static void t_a_retry_produces_nothing_and_a_change_is_already_read(ctest_t *test) {
    static bench_reading reading;
    reading = bench_read_of(1);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_files_answer().result, INVOICES_RESULT_UNCHANGED);
    CHECK_EQ_U64(test, bench_files_answer().outcome, INVOICES_OUTCOME_DONE);
    CHECK_EQ_U64(test, bench_files_answer().flags, 0);
    reading.reading.gross_cents = 12001;
    expect_reading_refused(test, &reading, INVOICES_REJECT_ALREADY_READ);
    reading = bench_read_of(1);
    reading.reading.confidence[0] = 1;
    expect_reading_refused(test, &reading, INVOICES_REJECT_ALREADY_READ);
}

static void t_reader_not_an_invoice_stays_unreadable_and_skipped_read_again(ctest_t *test) {
    bench_reading reading = bench_other_of(1, INVOICES_NOT_INVOICE, "a price list");
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    reading = bench_read_of(1);
    expect_reading_refused(test, &reading, INVOICES_REJECT_ALREADY_READ);
    CHECK_EQ_U64(test, invoices_bench_add_file(2), 2);
    reading = bench_other_of(2, INVOICES_UNREADABLE, "torn");
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    reading = bench_read_of(2);
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_invoices(), 2), INVOICES_READ);
    CHECK_EQ_U64(test, invoices_bench_add_file(3), 3);
    reading = bench_other_of(3, INVOICES_SKIPPED, "later");
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    reading = bench_read_of(3);
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_invoices(), 3), INVOICES_READ);
}

static void t_a_person_decided_record_refuses_readings(ctest_t *test) {
    static bench_correction correction;
    static bench_reading reading;
    correction = bench_correction_of(1, 1u << (MONEY_INVOICES_FIELD_GROSS - 1));
    reading = bench_read_of(1);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    correction.correct.gross_cents = 500;
    CHECK_EQ_U64(test, bench_send_correction(&correction), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_CORRECTED), 1);
    expect_reading_refused(test, &reading, INVOICES_REJECT_PERSON_DECIDED);
    CHECK_EQ_U64(test, invoices_bench_add_file(2), 2);
    CHECK_EQ_U64(test, bench_send_mark(2, "a quote"), EVTEST_OK);
    reading = bench_read_of(2);
    expect_reading_refused(test, &reading, INVOICES_REJECT_PERSON_DECIDED);
}

static void t_a_corrected_record_without_a_verdict_refuses_readings(ctest_t *test) {
    bench_reading reading = bench_read_of(1);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    direct_invoices()->records[0].corrected = 1u << (MONEY_INVOICES_FIELD_GROSS - 1);
    CHECK_EQ_U64(test, direct_invoices()->records[0].verdict, MONEY_INVOICES_VERDICT_NONE);
    expect_reading_refused(test, &reading, INVOICES_REJECT_PERSON_DECIDED);
}

CTEST_SUITE("invoices_reading",
    {"a_read_invoice_stores_its_values_and_texts", t_a_read_invoice_stores_its_values_and_texts},
    {"every_other_outcome_needs_only_a_reason", t_every_other_outcome_needs_only_a_reason},
    {"a_reading_that_is_not_read_carries_no_values", t_a_reading_that_is_not_read_carries_no_values},
    {"a_read_reading_refuses_bad_numbers", t_a_read_reading_refuses_bad_numbers},
    {"a_read_reading_refuses_bad_ranges", t_a_read_reading_refuses_bad_ranges},
    {"a_read_reading_refuses_bad_texts", t_a_read_reading_refuses_bad_texts},
    {"dates_amounts_and_unknown_records_in_check_order", t_dates_amounts_and_unknown_records_in_check_order},
    {"the_first_failure_wins", t_the_first_failure_wins},
    {"a_retry_produces_nothing_and_a_change_is_already_read", t_a_retry_produces_nothing_and_a_change_is_already_read},
    {"reader_not_an_invoice_stays_unreadable_and_skipped_read_again",
     t_reader_not_an_invoice_stays_unreadable_and_skipped_read_again},
    {"a_person_decided_record_refuses_readings", t_a_person_decided_record_refuses_readings},
    {"a_corrected_record_without_a_verdict_refuses_readings", t_a_corrected_record_without_a_verdict_refuses_readings})

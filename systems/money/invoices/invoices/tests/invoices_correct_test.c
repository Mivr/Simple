#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices/tests/invoices_bench.h"

enum {
    GROSS = 1u << (MONEY_INVOICES_FIELD_GROSS - 1),
    ISSUED = 1u << (MONEY_INVOICES_FIELD_ISSUED - 1),
    KIND = 1u << (MONEY_INVOICES_FIELD_KIND - 1),
    METHOD = 1u << (MONEY_INVOICES_FIELD_METHOD - 1),
    CURRENCY = 1u << (MONEY_INVOICES_FIELD_CURRENCY - 1),
    PRINTED = 1u << (MONEY_INVOICES_FIELD_PRINTED_PAID - 1),
    SUPPLIER = 1u << (INVOICES_FIELD_SUPPLIER - 1),
    VAT_NO = 1u << (INVOICES_FIELD_VAT_NO - 1),
    EIK = 1u << (INVOICES_FIELD_EIK - 1)
};

static bench_record found;

static void expect_correction_refused(ctest_t *test, const bench_correction *correction, uint8_t reason) {
    CHECK_EQ_U64(test, bench_send_correction(correction), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 2);
    CHECK_EQ_U64(test, bench_refusal(), reason);
    CHECK_EQ_U64(test, invoices_bench_rejected().command, INVOICES_COMMAND_CORRECT);
    CHECK_EQ_U64(test, bench_list_answer().outcome, INVOICES_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, bench_list_answer().refusal, reason);
    CHECK_EQ_U64(test, bench_list_answer().given, correction->correct.fields);
}

static void expect_corrected(ctest_t *test, const bench_correction *correction) {
    CHECK_EQ_U64(test, bench_send_correction(correction), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_CORRECTED), 1);
    CHECK_EQ_U64(test, bench_list_answer().result, INVOICES_RESULT_DONE);
    CHECK_EQ_U64(test, bench_list_answer().given, correction->correct.fields);
}

static void t_a_number_field_is_set_and_cleared(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, GROSS);
    const money_invoices_record *record;
    invoices_corrected made;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    correction.correct.gross_cents = 15000;
    expect_corrected(test, &correction);
    CHECK(test, invoices_bench_find(INVOICES_CORRECTED, 0, &found));
    memcpy(&made, found.bytes, sizeof made);
    CHECK_EQ_U64(test, made.person, BENCH_PERSON);
    CHECK_EQ_U64(test, made.fields, GROSS);
    record = money_invoices_record_of(bench_invoices(), 1);
    CHECK_EQ_I64(test, record->gross_cents, 15000);
    CHECK_EQ_U64(test, record->corrected, GROSS);
    CHECK_EQ_U64(test, record->verdict, MONEY_INVOICES_VERDICT_INVOICE);
    CHECK_EQ_U64(test, record->decided_by, BENCH_PERSON);
    correction.correct.gross_cents = 0;
    expect_corrected(test, &correction);
    CHECK_EQ_I64(test, money_invoices_record_of(bench_invoices(), 1)->gross_cents, 0);
}

static void t_a_text_field_is_set_and_cleared(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, SUPPLIER | VAT_NO);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    correction.supplier = "Velvet Supplies Group";
    correction.vat_no = "BG999999999";
    expect_corrected(test, &correction);
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_SUPPLIER), "Velvet Supplies Group"));
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_VAT_NO), "BG999999999"));
    correction.supplier = "";
    correction.vat_no = "";
    expect_corrected(test, &correction);
    CHECK_EQ_U64(test, money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_SUPPLIER).len, 0);
    CHECK_EQ_U64(test, money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_VAT_NO).len, 0);
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_NUMBER), "VS-2026-0042"));
}

static void t_a_code_field_is_expected_with_its_bit_and_cleared_without(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, EIK);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    correction.correct.eik_len = 13;
    memcpy(correction.correct.eik, "2012345670001", 13);
    expect_corrected(test, &correction);
    CHECK(test, bench_text_is(money_invoices_code(bench_invoices(), 1, INVOICES_FIELD_EIK), "2012345670001"));
    correction.correct.fields = GROSS;
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
    correction.correct.fields = EIK;
    correction.correct.eik_len = 0;
    memset(correction.correct.eik, 0, sizeof correction.correct.eik);
    expect_corrected(test, &correction);
    CHECK_EQ_U64(test, money_invoices_code(bench_invoices(), 1, INVOICES_FIELD_EIK).len, 0);
}

static void t_paid_on_document_sets_its_flag_and_keeps_claude(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, PRINTED);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    correction.correct.flags = INVOICES_FLAG_PRINTED_PAID;
    expect_corrected(test, &correction);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 1)->flags, INVOICES_FLAGS_ALL);
    correction.correct.flags = 0;
    expect_corrected(test, &correction);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 1)->flags, INVOICES_FLAG_CLAUDE);
    correction.correct.flags = INVOICES_FLAG_CLAUDE;
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
}

static void t_a_correction_clears_exactly_its_review_bits(ctest_t *test) {
    bench_reading reading = bench_read_of(1);
    bench_correction correction = bench_correction_of(1, GROSS);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    reading.reading.review = GROSS | ISSUED;
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    correction.correct.gross_cents = 12000;
    expect_corrected(test, &correction);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 1)->review, ISSUED);
}

static void t_equal_numbers_on_a_corrected_record_change_nothing(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, GROSS | KIND);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    correction.correct.gross_cents = 15000;
    correction.correct.kind = INVOICES_KIND_INVOICE;
    expect_corrected(test, &correction);
    CHECK_EQ_U64(test, bench_send_correction(&correction), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_list_answer().result, INVOICES_RESULT_UNCHANGED);
    CHECK_EQ_U64(test, bench_list_answer().given, GROSS | KIND);
    correction.correct.fields = SUPPLIER;
    correction.correct.gross_cents = 0;
    correction.correct.kind = 0;
    correction.supplier = "Velvet Supplies Ltd";
    expect_corrected(test, &correction);
}

static void t_a_correction_flips_a_record_marked_not_an_invoice(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, GROSS);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    CHECK_EQ_U64(test, bench_send_mark(1, "looked like a quote"), EVTEST_OK);
    correction.correct.gross_cents = 900;
    expect_corrected(test, &correction);
    CHECK_EQ_U64(test, bench_list_answer().flags, INVOICES_LIST_WAS_MARKED);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 1)->verdict, MONEY_INVOICES_VERDICT_INVOICE);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_invoices(), 1), INVOICES_READ);
}

static void t_the_kind_defaults_to_invoice(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, GROSS);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    correction.correct.gross_cents = 900;
    expect_corrected(test, &correction);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 1)->kind, INVOICES_KIND_INVOICE);
}

static void t_payment_fields_are_locked_by_an_active_request(ctest_t *test) {
    invoices_set_payment set = {.invoice = 1, .person = BENCH_PERSON, .paid_by = INVOICES_PAID_BY_REQUEST};
    bench_correction correction = bench_correction_of(1, GROSS);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    set.reference = bench_bank_request(MONEY_BANK_REQUESTED);
    CHECK_EQ_U64(test, bench_send_set(&set, ""), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_PAYMENT_SET), 1);
    correction.correct.gross_cents = 1;
    expect_correction_refused(test, &correction, INVOICES_REJECT_REQUEST_ACTIVE);
    correction.correct.fields = CURRENCY;
    correction.correct.gross_cents = 0;
    correction.correct.currency = 975;
    expect_correction_refused(test, &correction, INVOICES_REJECT_REQUEST_ACTIVE);
    correction.correct.fields = ISSUED;
    correction.correct.currency = 0;
    correction.correct.issued_day = BENCH_DAY;
    expect_corrected(test, &correction);
    bench_bank_image()->request[0].status = MONEY_BANK_CANCELLED;
    CHECK(test, bench_push());
    correction = bench_correction_of(1, GROSS);
    correction.correct.gross_cents = 1;
    expect_corrected(test, &correction);
}

static void t_a_correction_refuses_bad_fields(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, GROSS);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    correction.correct.fields = 0;
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
    correction = bench_correction_of(0, GROSS);
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
    correction = bench_correction_of(1, GROSS);
    correction.correct.call.ticket.person = 0;
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
    correction = bench_correction_of(1, GROSS);
    correction.correct.reserved[0] = 1;
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
    correction = bench_correction_of(1, GROSS);
    correction.correct.net_cents = 1;
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
    correction = bench_correction_of(1, GROSS);
    correction.supplier = "not given";
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
    invoices_bench_at(INT64_MIN);
    correction = bench_correction_of(1, GROSS);
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
}

static void t_a_correction_refuses_bad_values(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, KIND);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
    correction.correct.kind = INVOICES_KIND_PROFORMA + 1;
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
    correction = bench_correction_of(1, METHOD);
    correction.correct.method = INVOICES_METHOD_OTHER + 1;
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
    correction = bench_correction_of(1, CURRENCY);
    correction.correct.currency = INVOICES_CURRENCY_MAX + 1;
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
    correction = bench_correction_of(1, VAT_NO);
    correction.vat_no = "BG1";
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
    correction = bench_correction_of(1, EIK);
    correction.correct.eik_len = 10;
    memcpy(correction.correct.eik, "2012345678", 10);
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_FIELD);
}

static void t_dates_amounts_unknown_in_check_order(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, ISSUED | GROSS);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    correction.correct.issued_day = INVOICES_DAY_MAX + 1;
    correction.correct.gross_cents = INVOICES_AMOUNT_MAX_CENTS + 1;
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_DATE);
    correction.correct.issued_day = INVOICES_DAY_MAX;
    expect_correction_refused(test, &correction, INVOICES_REJECT_BAD_AMOUNT);
    correction.correct.gross_cents = INVOICES_AMOUNT_MAX_CENTS;
    correction.correct.invoice = 2;
    expect_correction_refused(test, &correction, INVOICES_REJECT_UNKNOWN);
    correction.correct.invoice = 1;
    expect_corrected(test, &correction);
}

CTEST_SUITE("invoices_correct",
    {"a_number_field_is_set_and_cleared", t_a_number_field_is_set_and_cleared},
    {"a_text_field_is_set_and_cleared", t_a_text_field_is_set_and_cleared},
    {"a_code_field_is_expected_with_its_bit_and_cleared_without", t_a_code_field_is_expected_with_its_bit_and_cleared_without},
    {"paid_on_document_sets_its_flag_and_keeps_claude", t_paid_on_document_sets_its_flag_and_keeps_claude},
    {"a_correction_clears_exactly_its_review_bits", t_a_correction_clears_exactly_its_review_bits},
    {"equal_numbers_on_a_corrected_record_change_nothing", t_equal_numbers_on_a_corrected_record_change_nothing},
    {"a_correction_flips_a_record_marked_not_an_invoice", t_a_correction_flips_a_record_marked_not_an_invoice},
    {"the_kind_defaults_to_invoice", t_the_kind_defaults_to_invoice},
    {"payment_fields_are_locked_by_an_active_request", t_payment_fields_are_locked_by_an_active_request},
    {"a_correction_refuses_bad_fields", t_a_correction_refuses_bad_fields},
    {"a_correction_refuses_bad_values", t_a_correction_refuses_bad_values},
    {"dates_amounts_unknown_in_check_order", t_dates_amounts_unknown_in_check_order})

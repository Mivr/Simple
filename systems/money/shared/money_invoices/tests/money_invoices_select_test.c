#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"

static evtest_rc correct_with(uint32_t invoice, uint16_t fields, const invoices_corrected *values) {
    invoices_corrected correction = *values;
    bench_words none = bench_words_none();
    correction.invoice = invoice;
    correction.fields = fields;
    return bench_correct(&correction, &none);
}

static evtest_rc correct_kind(uint32_t invoice, uint8_t kind) {
    invoices_corrected values = bench_correction(invoice, 0);
    values.kind = kind;
    return correct_with(invoice, bench_bit(MONEY_INVOICES_FIELD_KIND), &values);
}

static void t_records_are_found_by_id_and_checksum(ctest_t *test) {
    uint8_t checksum[INVOICES_CHECKSUM_BYTES];
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(11, bench_today(), 0), 1);
    CHECK_EQ_U64(test, bench_invoice(12, bench_today(), 0), 2);
    CHECK(test, money_invoices_record_of(bench_slice(), 2) == &bench_slice()->records[1]);
    CHECK(test, money_invoices_record_of(bench_slice(), 0) == NULL);
    CHECK(test, money_invoices_record_of(bench_slice(), 3) == NULL);
    CHECK(test, money_invoices_record_of(NULL, 1) == NULL);
    CHECK(test, money_invoices_exists(bench_slice(), 1));
    CHECK(test, !money_invoices_exists(bench_slice(), 3));
    CHECK(test, !money_invoices_exists(NULL, 1));
    bench_checksum(12, checksum);
    CHECK_EQ_U64(test, money_invoices_by_checksum(bench_slice(), checksum), 2);
    bench_checksum(13, checksum);
    CHECK_EQ_U64(test, money_invoices_by_checksum(bench_slice(), checksum), 0);
    CHECK_EQ_U64(test, money_invoices_by_checksum(NULL, checksum), 0);
    CHECK_EQ_U64(test, money_invoices_by_checksum(bench_slice(), NULL), 0);
    CHECK_EQ_U64(test, money_invoices_count(bench_slice()) + money_invoices_count(NULL), 2);
}

static void t_the_effective_state_puts_the_person_first(ctest_t *test) {
    invoices_corrected net = bench_correction(1, 0);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_slice(), 1), INVOICES_NEW);
    CHECK_EQ_I64(test, money_invoices_bench_outcome(1, INVOICES_UNREADABLE, "scan"), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_slice(), 1), INVOICES_UNREADABLE);
    CHECK_EQ_I64(test, correct_with(1, bench_bit(MONEY_INVOICES_FIELD_NET), &net), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_slice(), 1), INVOICES_READ);
    CHECK_EQ_I64(test, money_invoices_bench_mark(1, "twice"), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_slice(), 1), INVOICES_NOT_INVOICE);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_slice(), 2), 0);
    CHECK_EQ_U64(test, money_invoices_state_of(NULL, 1), 0);
}

static void t_the_gross_in_euro_needs_a_read_record_and_a_euro_amount(ctest_t *test) {
    invoices_corrected values = bench_correction(1, 0);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    CHECK_EQ_I64(test, money_invoices_gross_cents(bench_slice(), 1), BENCH_GROSS);
    values.currency = MONEY_INVOICES_CURRENCY_BGN;
    values.gross_cents = 85543;
    CHECK_EQ_I64(test, correct_with(1, bench_bit(MONEY_INVOICES_FIELD_CURRENCY) | bench_bit(MONEY_INVOICES_FIELD_GROSS),
                                    &values), EVTEST_OK);
    CHECK_EQ_I64(test, money_invoices_gross_cents(bench_slice(), 1), 43737);
    values.currency = 840;
    CHECK_EQ_I64(test, correct_with(1, bench_bit(MONEY_INVOICES_FIELD_CURRENCY), &values), EVTEST_OK);
    CHECK_EQ_I64(test, money_invoices_gross_cents(bench_slice(), 1), 0);
    values.currency = MONEY_INVOICES_CURRENCY_BGN;
    values.kind = INVOICES_KIND_CREDIT_NOTE;
    CHECK_EQ_I64(test, correct_with(1, bench_bit(MONEY_INVOICES_FIELD_CURRENCY) | bench_bit(MONEY_INVOICES_FIELD_KIND),
                                    &values), EVTEST_OK);
    CHECK_EQ_I64(test, money_invoices_gross_cents(bench_slice(), 1), -43737);
    CHECK_EQ_I64(test, bench_add_file(2, 2), EVTEST_OK);
    CHECK_EQ_I64(test, money_invoices_gross_cents(bench_slice(), 2), 0);
    CHECK_EQ_I64(test, money_invoices_gross_cents(NULL, 1), 0);
}

static void t_codes_and_the_payable_iban(ctest_t *test) {
    invoices_corrected correction = bench_correction(1, bench_bit(INVOICES_FIELD_IBAN));
    bench_words wrong = {NULL, NULL, NULL, NULL, NULL, NULL, "BG31XMPL96611012345679"};
    bench_words none = bench_words_none();
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    CHECK(test, bench_is(money_invoices_iban_of(bench_slice(), 1), money_invoices_bench_iban));
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_EIK), bench_eik));
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_BIC), bench_bic));
    CHECK_EQ_U64(test, money_invoices_code(bench_slice(), 1, INVOICES_FIELD_SUPPLIER).len, 0);
    CHECK_EQ_U64(test, money_invoices_code(bench_slice(), 2, INVOICES_FIELD_EIK).len, 0);
    CHECK_EQ_I64(test, bench_correct(&correction, &none), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_iban_of(bench_slice(), 1).len, 0);
    CHECK_EQ_I64(test, bench_correct(&correction, &wrong), EVTEST_OK);
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_IBAN), "BG31XMPL96611012345679"));
    CHECK_EQ_U64(test, money_invoices_iban_of(bench_slice(), 1).len, 0);
    CHECK_EQ_U64(test, money_invoices_iban_of(NULL, 1).len, 0);
}

static void t_dates_fall_back_to_the_found_day(ctest_t *test) {
    int32_t found = bench_found_day();
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today() - 30, bench_today() - 5), 1);
    CHECK_EQ_U64(test, bench_invoice(2, bench_today() - 30, 0), 2);
    CHECK_EQ_I64(test, bench_add_file(3, 3), EVTEST_OK);
    CHECK_EQ_I64(test, money_invoices_date(bench_slice(), 1), bench_today() - 30);
    CHECK_EQ_I64(test, money_invoices_date(bench_slice(), 3), found);
    CHECK_EQ_I64(test, money_invoices_due_day(bench_slice(), 1), bench_today() - 5);
    CHECK_EQ_I64(test, money_invoices_due_day(bench_slice(), 2), bench_today() - 16);
    CHECK_EQ_I64(test, money_invoices_due_day(bench_slice(), 3), 0);
    CHECK_EQ_I64(test, money_invoices_found_day(bench_slice(), 3), found);
    CHECK_EQ_I64(test, money_invoices_found_day(bench_slice(), 4), 0);
    CHECK_EQ_I64(test, money_invoices_date(NULL, 1) + money_invoices_due_day(NULL, 1) + money_invoices_found_day(NULL, 1), 0);
}

static void t_the_pay_state_follows_each_link_and_status(ctest_t *test) {
    money_invoices_link link = {.request_status = MONEY_INVOICES_REQUEST_UNKNOWN, .entry_live = 0};
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, &link), INVOICES_PAY_UNPAID);
    CHECK_EQ_I64(test, bench_pay(1, INVOICES_PAID_BY_REQUEST, 1, NULL), EVTEST_OK);
    link.request_status = MONEY_INVOICES_REQUEST_REQUESTED;
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, &link), INVOICES_PAY_REQUESTED);
    link.request_status = MONEY_INVOICES_REQUEST_PAID;
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, &link), INVOICES_PAY_PAID);
    link.request_status = MONEY_INVOICES_REQUEST_CANCELLED;
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, &link), INVOICES_PAY_UNPAID);
    link.request_status = MONEY_INVOICES_REQUEST_UNKNOWN;
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, &link), INVOICES_PAY_UNPAID);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, NULL), INVOICES_PAY_UNPAID);
    link.entry_live = 1;
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, &link), INVOICES_PAY_UNPAID);
}

static void t_cash_elsewhere_and_the_document_count_as_paid(ctest_t *test) {
    money_invoices_link link = {.request_status = MONEY_INVOICES_REQUEST_UNKNOWN, .entry_live = 1};
    invoices_corrected printed = bench_correction(2, 0);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    CHECK_EQ_U64(test, bench_invoice(2, bench_today(), 0), 2);
    CHECK_EQ_U64(test, bench_invoice(3, bench_today(), 0), 3);
    CHECK_EQ_I64(test, bench_pay(1, INVOICES_PAID_BY_LEDGER, 4, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, &link), INVOICES_PAY_PAID);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, NULL), INVOICES_PAY_UNPAID);
    link.entry_live = 0;
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, &link), INVOICES_PAY_UNPAID);
    printed.flags = INVOICES_FLAG_PRINTED_PAID;
    CHECK_EQ_I64(test, correct_with(2, bench_bit(MONEY_INVOICES_FIELD_PRINTED_PAID), &printed), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 2, &link), INVOICES_PAY_PAID);
    CHECK_EQ_I64(test, bench_pay(3, INVOICES_PAID_ELSEWHERE, 0, "ok"), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 3, &link), INVOICES_PAY_PAID);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 4, &link), INVOICES_PAY_NOT_PAYABLE);
    CHECK_EQ_U64(test, money_invoices_pay_state(NULL, 1, &link), INVOICES_PAY_NOT_PAYABLE);
}

static void t_credit_notes_and_records_not_read_are_not_payable(ctest_t *test) {
    money_invoices_link link = {.request_status = MONEY_INVOICES_REQUEST_UNKNOWN, .entry_live = 0};
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    CHECK_EQ_I64(test, bench_add_file(2, 2), EVTEST_OK);
    CHECK_EQ_I64(test, correct_kind(1, INVOICES_KIND_CREDIT_NOTE), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, &link), INVOICES_PAY_NOT_PAYABLE);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 2, &link), INVOICES_PAY_NOT_PAYABLE);
    CHECK_EQ_I64(test, correct_kind(1, INVOICES_KIND_PROFORMA), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, &link), INVOICES_PAY_UNPAID);
}

static void t_a_link_is_live_by_the_status_of_its_kind(ctest_t *test) {
    money_invoices_link link = {.request_status = MONEY_INVOICES_REQUEST_REQUESTED, .entry_live = 0};
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    CHECK(test, !money_invoices_link_live(bench_slice(), 1, &link));
    CHECK_EQ_I64(test, bench_pay(1, INVOICES_PAID_BY_REQUEST, 5, NULL), EVTEST_OK);
    CHECK(test, money_invoices_link_live(bench_slice(), 1, &link));
    link.request_status = MONEY_INVOICES_REQUEST_CANCELLED;
    CHECK(test, !money_invoices_link_live(bench_slice(), 1, &link));
    CHECK_EQ_I64(test, bench_pay(1, INVOICES_PAID_BY_LEDGER, 5, NULL), EVTEST_OK);
    CHECK(test, !money_invoices_link_live(bench_slice(), 1, &link));
    link.entry_live = 1;
    CHECK(test, money_invoices_link_live(bench_slice(), 1, &link));
    CHECK_EQ_I64(test, bench_pay(1, INVOICES_PAID_ELSEWHERE, 0, "ok"), EVTEST_OK);
    CHECK(test, money_invoices_link_live(bench_slice(), 1, NULL));
    CHECK(test, !money_invoices_link_live(bench_slice(), 2, &link));
}

CTEST_SUITE("money_invoices_select",
    {"records_are_found_by_id_and_checksum", t_records_are_found_by_id_and_checksum},
    {"the_effective_state_puts_the_person_first", t_the_effective_state_puts_the_person_first},
    {"the_gross_in_euro_needs_a_read_record_and_a_euro_amount",
     t_the_gross_in_euro_needs_a_read_record_and_a_euro_amount},
    {"codes_and_the_payable_iban", t_codes_and_the_payable_iban},
    {"dates_fall_back_to_the_found_day", t_dates_fall_back_to_the_found_day},
    {"the_pay_state_follows_each_link_and_status", t_the_pay_state_follows_each_link_and_status},
    {"cash_elsewhere_and_the_document_count_as_paid", t_cash_elsewhere_and_the_document_count_as_paid},
    {"credit_notes_and_records_not_read_are_not_payable", t_credit_notes_and_records_not_read_are_not_payable},
    {"a_link_is_live_by_the_status_of_its_kind", t_a_link_is_live_by_the_status_of_its_kind})

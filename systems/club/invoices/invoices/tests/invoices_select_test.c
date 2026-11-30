#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

static invfx_world_t g_world;
static ev_t g_out[INVFX_FACTS_CAP];

static uint16_t bit(uint8_t field) {
    return (uint16_t)(1u << (field - 1u));
}

static void reset(void) {
    memset(&g_world, 0, sizeof g_world);
}

static bool corrected(const invoices_reading_t *correction) {
    return invfx_answered(invfx_run(&g_world, INVOICES_CORRECT, correction, sizeof *correction, g_out), g_out,
                          INVOICES_CORRECTED);
}

static bool linked(uint32_t invoice, uint8_t paid_by, uint32_t reference) {
    invoices_payment_t payment = invfx_payment(invoice, paid_by, reference);
    if (paid_by == INVOICES_PAID_ELSEWHERE) payment.note_len = 2;
    return invfx_answered(invfx_run(&g_world, INVOICES_SET_PAYMENT, &payment, sizeof payment, g_out), g_out,
                          INVOICES_PAYMENT_SET);
}

static void t_records_are_found_by_id_and_checksum(ctest_t *test) {
    uint8_t checksum[INVOICES_CHECKSUM_BYTES];
    reset();
    CHECK_EQ_U64(test, invfx_add(&g_world, 11), 1);
    CHECK_EQ_U64(test, invfx_add(&g_world, 12), 2);
    CHECK(test, invoices_record(&g_world.slice, 2) == &g_world.slice.records[1]);
    CHECK(test, invoices_record(&g_world.slice, 0) == NULL);
    CHECK(test, invoices_record(&g_world.slice, 3) == NULL);
    CHECK(test, invoices_record(NULL, 1) == NULL);
    CHECK(test, invoices_exists(&g_world.slice, 1));
    CHECK(test, !invoices_exists(&g_world.slice, 3));
    CHECK(test, !invoices_exists(NULL, 1));
    invfx_checksum(12, checksum);
    CHECK_EQ_U64(test, invoices_by_checksum(&g_world.slice, checksum), 2);
    invfx_checksum(13, checksum);
    CHECK_EQ_U64(test, invoices_by_checksum(&g_world.slice, checksum), 0);
    CHECK_EQ_U64(test, invoices_by_checksum(NULL, checksum), 0);
    CHECK_EQ_U64(test, invoices_by_checksum(&g_world.slice, NULL), 0);
}

static void t_the_effective_state_puts_the_person_first(ctest_t *test) {
    invoices_reading_t unreadable;
    invoices_reading_t correction = invfx_correction(1, bit(INVOICES_FIELD_NET));
    invoices_mark_t verdict = invfx_mark(1, 2);
    reset();
    CHECK_EQ_U64(test, invfx_add(&g_world, 1), 1);
    CHECK_EQ_U64(test, invoices_state(&g_world.slice, 1), INVOICES_NEW);
    memset(&unreadable, 0, sizeof unreadable);
    unreadable.invoice = 1, unreadable.outcome = INVOICES_UNREADABLE, unreadable.note_len = 4;
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_PUT_READING, &unreadable, sizeof unreadable, g_out),
                               g_out, INVOICES_READING_SET));
    CHECK_EQ_U64(test, invoices_state(&g_world.slice, 1), INVOICES_UNREADABLE);
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, invoices_state(&g_world.slice, 1), INVOICES_READ);
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_MARK, &verdict, sizeof verdict, g_out), g_out,
                               INVOICES_MARKED));
    CHECK_EQ_U64(test, invoices_state(&g_world.slice, 1), INVOICES_NOT_INVOICE);
    CHECK_EQ_U64(test, invoices_state(&g_world.slice, 2), 0);
    CHECK_EQ_U64(test, invoices_state(NULL, 1), 0);
}

static void t_the_gross_in_euro_needs_a_read_record_and_a_euro_amount(ctest_t *test) {
    invoices_reading_t correction = invfx_correction(1, bit(INVOICES_FIELD_CURRENCY) | bit(INVOICES_FIELD_GROSS));
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, invfx_today(), 0), 1);
    CHECK_EQ_I64(test, invoices_gross_cents(&g_world.slice, 1), INVFX_GROSS);
    correction.currency = INVOICES_CURRENCY_BGN, correction.gross_cents = 85543;
    CHECK(test, corrected(&correction));
    CHECK_EQ_I64(test, invoices_gross_cents(&g_world.slice, 1), 43737);
    correction.currency = 840;
    CHECK(test, corrected(&correction));
    CHECK_EQ_I64(test, invoices_gross_cents(&g_world.slice, 1), 0);
    correction = invfx_correction(1, bit(INVOICES_FIELD_CURRENCY) | bit(INVOICES_FIELD_KIND));
    correction.currency = INVOICES_CURRENCY_BGN, correction.kind = INVOICES_KIND_CREDIT_NOTE;
    CHECK(test, corrected(&correction));
    CHECK_EQ_I64(test, invoices_gross_cents(&g_world.slice, 1), -43737);
    CHECK_EQ_U64(test, invfx_add(&g_world, 2), 2);
    CHECK_EQ_I64(test, invoices_gross_cents(&g_world.slice, 2), 0);
    CHECK_EQ_I64(test, invoices_gross_cents(NULL, 1), 0);
}

static void t_codes_and_the_payable_iban(ctest_t *test) {
    invoices_reading_t correction = invfx_correction(1, bit(INVOICES_FIELD_IBAN));
    textparts_part_t part = invfx_part(1, INVOICES_FIELD_IBAN, "BG31XMPL96611012345679", 0);
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, invfx_today(), 0), 1);
    CHECK(test, invfx_is(invoices_iban(&g_world.slice, 1), invfx_iban));
    CHECK(test, invfx_is(invoices_code(&g_world.slice, 1, INVOICES_FIELD_EIK), invfx_eik));
    CHECK(test, invfx_is(invoices_code(&g_world.slice, 1, INVOICES_FIELD_BIC), invfx_bic));
    CHECK_EQ_U64(test, invoices_code(&g_world.slice, 1, INVOICES_FIELD_SUPPLIER).len, 0);
    CHECK_EQ_U64(test, invoices_code(&g_world.slice, 2, INVOICES_FIELD_EIK).len, 0);
    correction.codes = correction.fields;
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, invoices_iban(&g_world.slice, 1).len, 0);
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_PUT_TEXT, &part, sizeof part, g_out), g_out,
                               INVOICES_TEXT_SET));
    CHECK(test, invfx_is(invoices_code(&g_world.slice, 1, INVOICES_FIELD_IBAN), "BG31XMPL96611012345679"));
    CHECK_EQ_U64(test, invoices_iban(&g_world.slice, 1).len, 0);
    CHECK_EQ_U64(test, invoices_iban(NULL, 1).len, 0);
}

static void t_dates_fall_back_to_the_found_day(ctest_t *test) {
    int32_t found = eutime_local_day(INVFX_NOW_UTC - 20 * INVFX_DAY_S, CLUB_UTC_OFFSET_S);
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, invfx_today() - 30, invfx_today() - 5), 1);
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 2, invfx_today() - 30, 0), 2);
    CHECK_EQ_U64(test, invfx_add(&g_world, 3), 3);
    CHECK_EQ_I64(test, invoices_date(&g_world.slice, 1), invfx_today() - 30);
    CHECK_EQ_I64(test, invoices_date(&g_world.slice, 3), found);
    CHECK_EQ_I64(test, invoices_due_day(&g_world.slice, 1), invfx_today() - 5);
    CHECK_EQ_I64(test, invoices_due_day(&g_world.slice, 2), invfx_today() - 16);
    CHECK_EQ_I64(test, invoices_due_day(&g_world.slice, 3), 0);
    CHECK_EQ_I64(test, invoices_found_day(&g_world.slice, 3), found);
    CHECK_EQ_I64(test, invoices_found_day(&g_world.slice, 4), 0);
    CHECK_EQ_I64(test, invoices_date(NULL, 1) + invoices_due_day(NULL, 1) + invoices_found_day(NULL, 1), 0);
}

static void t_the_pay_state_follows_each_link_and_status(ctest_t *test) {
    unsigned calls = 0;
    invfx_fake_requests_t fake = {{0}, &calls};
    invoices_requests_t requests = invfx_fake(&fake);
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, invfx_today(), 0), 1);
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 1), INVOICES_PAY_UNPAID);
    CHECK_EQ_U64(test, calls, 0);
    CHECK(test, linked(1, INVOICES_PAID_BY_REQUEST, invfx_request(&g_world, PAYREQ_REQUESTED)));
    fake.status[1] = INVOICES_REQUEST_REQUESTED;
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 1), INVOICES_PAY_REQUESTED);
    fake.status[1] = INVOICES_REQUEST_PAID;
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 1), INVOICES_PAY_PAID);
    fake.status[1] = INVOICES_REQUEST_CANCELLED;
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 1), INVOICES_PAY_UNPAID);
    fake.status[1] = INVOICES_REQUEST_UNKNOWN;
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 1), INVOICES_PAY_UNPAID);
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, NULL, 1), INVOICES_PAY_UNPAID);
    CHECK_EQ_U64(test, calls, 4);
    fake.status[1] = INVOICES_REQUEST_PAID;
    requests.status = NULL;
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 1), INVOICES_PAY_UNPAID);
}

static void t_cash_elsewhere_and_the_document_count_as_paid(ctest_t *test) {
    invoices_requests_t requests = invfx_requests(&g_world);
    invoices_reading_t correction = invfx_correction(2, bit(INVOICES_FIELD_PRINTED_PAID));
    uint32_t entry;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, invfx_today(), 0), 1);
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 2, invfx_today(), 0), 2);
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 3, invfx_today(), 0), 3);
    entry = invfx_cash(&g_world, invfx_today(), INVFX_GROSS, LEDGER_OUT, LEDGER_KIND_EXPENSE);
    CHECK(test, linked(1, INVOICES_PAID_BY_LEDGER, entry));
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 1), INVOICES_PAY_PAID);
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, NULL, &requests, 1), INVOICES_PAY_UNPAID);
    invfx_void_cash(&g_world, entry);
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 1), INVOICES_PAY_UNPAID);
    correction.flags = INVOICES_FLAG_PRINTED_PAID;
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 2), INVOICES_PAY_PAID);
    CHECK(test, linked(3, INVOICES_PAID_ELSEWHERE, 0));
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 3), INVOICES_PAY_PAID);
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 4), INVOICES_PAY_NOT_PAYABLE);
    CHECK_EQ_U64(test, invoices_pay_state(NULL, &g_world.ledger, &requests, 1), INVOICES_PAY_NOT_PAYABLE);
}

static void t_credit_notes_and_records_not_read_are_not_payable(ctest_t *test) {
    invoices_requests_t requests = invfx_requests(&g_world);
    invoices_reading_t correction = invfx_correction(1, bit(INVOICES_FIELD_KIND));
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, invfx_today(), 0), 1);
    CHECK_EQ_U64(test, invfx_add(&g_world, 2), 2);
    correction.kind = INVOICES_KIND_CREDIT_NOTE;
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 1), INVOICES_PAY_NOT_PAYABLE);
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 2), INVOICES_PAY_NOT_PAYABLE);
    correction.kind = INVOICES_KIND_PROFORMA;
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 1), INVOICES_PAY_UNPAID);
}

CTEST_SUITE("invoices_select",
    {"records_are_found_by_id_and_checksum", t_records_are_found_by_id_and_checksum},
    {"the_effective_state_puts_the_person_first", t_the_effective_state_puts_the_person_first},
    {"the_gross_in_euro_needs_a_read_record_and_a_euro_amount",
     t_the_gross_in_euro_needs_a_read_record_and_a_euro_amount},
    {"codes_and_the_payable_iban", t_codes_and_the_payable_iban},
    {"dates_fall_back_to_the_found_day", t_dates_fall_back_to_the_found_day},
    {"the_pay_state_follows_each_link_and_status", t_the_pay_state_follows_each_link_and_status},
    {"cash_elsewhere_and_the_document_count_as_paid", t_cash_elsewhere_and_the_document_count_as_paid},
    {"credit_notes_and_records_not_read_are_not_payable", t_credit_notes_and_records_not_read_are_not_payable})

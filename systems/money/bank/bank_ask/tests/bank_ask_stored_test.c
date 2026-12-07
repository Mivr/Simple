#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/bank_ask/tests/bank_ask_bench.h"

enum { REQUEST = BANK_ASK_TOOL_REQUEST_PAYMENT, MARK = BANK_ASK_TOOL_MARK_PAID, CANCEL = BANK_ASK_TOOL_CANCEL_REQUEST };

static char arguments[512];

static const char *payee_request(const char *ids) {
    int written = snprintf(arguments, sizeof arguments,
                           "{\"beneficiary_id\":\"%s\",\"amount\":1,\"reason\":\"r\",\"due_date\":\"2026-12-05\"%s}",
                           bench_ice_id, ids);
    return written > 0 && (size_t)written < sizeof arguments ? arguments : "{}";
}

static bank_answered_requests answer_of(uint8_t outcome, uint8_t refusal) {
    bank_answered_requests answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = outcome;
    answered.refusal = refusal;
    return answered;
}

static bank_payreq_request request_of(const char *iban, size_t length) {
    bank_payreq_request request;
    memset(&request, 0, sizeof request);
    request.amount_cents = 100;
    request.due_day = bank_ask_bench_day("2026-12-05");
    request.iban_len = (uint8_t)length;
    memcpy(request.iban, iban, length);
    return request;
}

static bool with_ice(void) {
    return bank_ask_bench_reset() && bank_ask_bench_payee(bench_ice_id, bench_ice_iban, 0) && bank_ask_bench_preset();
}

static void t_a_count_of_requests_past_the_table_reaches_only_the_table(ctest_t *test) {
    bank_answered_requests full = answer_of(BANK_OUTCOME_REFUSED, BANK_REFUSAL_LIST_FULL);
    CHECK(test, with_ice());
    bank_ask_bench_request(BANK_REQUESTS_MAX, MONEY_BANK_REQUESTED, 0);
    bank_ask_bench_bank()->n_requests = UINT32_MAX;
    CHECK(test, bank_ask_bench_preset());
    full.iban_len = (uint8_t)strlen(bench_ice_iban);
    memcpy(full.iban, bench_ice_iban, full.iban_len);
    CHECK(test, bench_requests_is(REQUEST, payee_request(""), &full, ""));
    CHECK(test, bench_cancel_is("{\"request_id\":2048}", 2048));
    CHECK(test, bank_ask_bench_refused(CANCEL, "{\"request_id\":2049}", "request_id: give a whole number from 1 to 2048."));
}

static void t_a_count_of_payees_past_the_table_reaches_only_the_table(ctest_t *test) {
    bank_payreq_request request = request_of(bench_ice_iban, strlen(bench_ice_iban));
    CHECK(test, with_ice());
    bench_wallet()->n_payees = UINT32_MAX;
    memset(bench_wallet()->payees + 1, 0xFF, sizeof(wallet_payee) * (WALLET_PAYEES_CAP - 1u));
    CHECK(test, bank_ask_bench_preset());
    CHECK(test, bench_request_is(payee_request(""), &request, "r"));
}

static void t_a_count_of_invoices_past_the_table_reaches_only_the_table(ctest_t *test) {
    CHECK(test, with_ice());
    bank_ask_bench_invoice(MONEY_INVOICES_CAP, bench_ice_iban);
    bank_ask_bench_invoices()->n_records = UINT32_MAX;
    CHECK(test, bank_ask_bench_preset());
    CHECK(test, bank_ask_bench_refused(REQUEST, payee_request(",\"invoice_ids\":[8193]"), "invoice_ids: no invoice 8193."));
    CHECK_EQ_U64(test, bank_ask_bench_ask(REQUEST, payee_request(",\"invoice_ids\":[8192]")), EVTEST_OK);
    CHECK_EQ_U64(test, bank_ask_bench_output_kind(0), BANK_PAYREQ_REQUEST);
}

static void t_a_stored_beneficiary_iban_of_a_bad_length_is_not_valid(ctest_t *test) {
    bank_answered_requests answered = answer_of(BANK_OUTCOME_REFUSED, BANK_REFUSAL_NOT_VALID);
    CHECK(test, with_ice());
    bench_wallet()->payees[0].iban_len = BANK_IBAN_MIN - 1u;
    CHECK(test, bank_ask_bench_preset());
    answered.module_reason = BANK_PAYREQ_REJECT_BAD_IBAN;
    answered.iban_len = BANK_IBAN_MIN - 1u;
    memcpy(answered.iban, bench_ice_iban, answered.iban_len);
    CHECK(test, bench_requests_is(REQUEST, payee_request(""), &answered, ""));
    bench_wallet()->payees[0].iban_len = 0;
    CHECK(test, bank_ask_bench_preset());
    answered.iban_len = 0;
    memset(answered.iban, 0, sizeof answered.iban);
    CHECK(test, bench_requests_is(REQUEST, payee_request(""), &answered, ""));
}

static void t_a_stored_beneficiary_iban_past_its_array_is_cut(ctest_t *test) {
    char stored[BANK_IBAN_MAX];
    bank_payreq_request request;
    memset(stored, 'Q', sizeof stored);
    request = request_of(stored, sizeof stored);
    CHECK(test, with_ice());
    memcpy(bench_wallet()->payees[0].iban, stored, sizeof stored);
    bench_wallet()->payees[0].iban_len = UINT8_MAX;
    CHECK(test, bank_ask_bench_preset());
    CHECK(test, bench_request_is(payee_request(""), &request, "r"));
}

static void t_a_stored_paid_day_outside_the_days_is_echoed_as_zero(ctest_t *test) {
    bank_answered_requests answered = answer_of(BANK_OUTCOME_REFUSED, BANK_REFUSAL_REQUEST_PAID);
    CHECK(test, bank_ask_bench_reset());
    bank_ask_bench_request(1, MONEY_BANK_PAID, INT32_MAX);
    bank_ask_bench_request(2, MONEY_BANK_PAID, BANK_DAY_MIN - 1);
    CHECK(test, bank_ask_bench_preset());
    answered.request = 1;
    CHECK(test, bench_requests_is(MARK, "{\"request_id\":1}", &answered, ""));
    answered.request = 2;
    CHECK(test, bench_requests_is(CANCEL, "{\"request_id\":2}", &answered, ""));
}

static void t_a_stored_unknown_status_is_read_as_cancelled(ctest_t *test) {
    bank_answered_requests answered = answer_of(BANK_OUTCOME_REFUSED, BANK_REFUSAL_REQUEST_CANCELLED);
    CHECK(test, bank_ask_bench_reset());
    bank_ask_bench_request(1, UINT8_MAX, bank_ask_bench_day("2026-11-01"));
    bank_ask_bench_request(2, MONEY_BANK_REQUEST_UNKNOWN, 0);
    CHECK(test, bank_ask_bench_preset());
    answered.request = 1;
    CHECK(test, bench_requests_is(MARK, "{\"request_id\":1}", &answered, ""));
    answered.request = 2;
    CHECK(test, bench_requests_is(CANCEL, "{\"request_id\":2}", &answered, ""));
}

static void t_a_stored_link_to_no_request_or_entry_is_dead(ctest_t *test) {
    bank_payreq_request request = request_of(bench_ice_iban, strlen(bench_ice_iban));
    CHECK(test, with_ice());
    bank_ask_bench_invoice(1, bench_ice_iban);
    bank_ask_bench_invoice(2, bench_ice_iban);
    bank_ask_bench_invoice(3, bench_ice_iban);
    bank_ask_bench_link(1, INVOICES_PAID_BY_REQUEST, UINT32_MAX);
    bank_ask_bench_link(2, INVOICES_PAID_BY_LEDGER, UINT32_MAX);
    bank_ask_bench_link(3, UINT8_MAX, 1);
    bank_ask_bench_ledger()->n_entries = UINT32_MAX;
    CHECK(test, bank_ask_bench_preset());
    request.invoice_count = 3;
    request.invoices[0] = 1;
    request.invoices[1] = 2;
    request.invoices[2] = 3;
    CHECK(test, bench_request_is(payee_request(",\"invoice_ids\":[1,2,3]"), &request, "r"));
}

static void t_a_stored_iban_entry_past_the_table_is_no_iban(ctest_t *test) {
    bank_answered_requests answered = answer_of(BANK_OUTCOME_REFUSED, BANK_REFUSAL_INVOICE_NO_IBAN);
    CHECK(test, with_ice());
    bank_ask_bench_invoice(1, bench_ice_iban);
    bank_ask_bench_invoices()->records[0].iban = UINT16_MAX;
    bank_ask_bench_invoices()->ibans[0].length = UINT8_MAX;
    CHECK(test, bank_ask_bench_preset());
    answered.invoice = 1;
    answered.iban_len = (uint8_t)strlen(bench_ice_iban);
    memcpy(answered.iban, bench_ice_iban, answered.iban_len);
    CHECK(test, bench_requests_is(REQUEST, payee_request(",\"invoice_ids\":[1]"), &answered, ""));
    bank_ask_bench_invoices()->records[0].iban = 1;
    CHECK(test, bank_ask_bench_preset());
    CHECK(test, bench_requests_is(REQUEST, payee_request(",\"invoice_ids\":[1]"), &answered, ""));
}

CTEST_SUITE("bank_ask_stored",
            {"a_count_of_requests_past_the_table_reaches_only_the_table",
             t_a_count_of_requests_past_the_table_reaches_only_the_table},
            {"a_count_of_payees_past_the_table_reaches_only_the_table",
             t_a_count_of_payees_past_the_table_reaches_only_the_table},
            {"a_count_of_invoices_past_the_table_reaches_only_the_table",
             t_a_count_of_invoices_past_the_table_reaches_only_the_table},
            {"a_stored_beneficiary_iban_of_a_bad_length_is_not_valid",
             t_a_stored_beneficiary_iban_of_a_bad_length_is_not_valid},
            {"a_stored_beneficiary_iban_past_its_array_is_cut", t_a_stored_beneficiary_iban_past_its_array_is_cut},
            {"a_stored_paid_day_outside_the_days_is_echoed_as_zero",
             t_a_stored_paid_day_outside_the_days_is_echoed_as_zero},
            {"a_stored_unknown_status_is_read_as_cancelled", t_a_stored_unknown_status_is_read_as_cancelled},
            {"a_stored_link_to_no_request_or_entry_is_dead", t_a_stored_link_to_no_request_or_entry_is_dead},
            {"a_stored_iban_entry_past_the_table_is_no_iban", t_a_stored_iban_entry_past_the_table_is_no_iban})

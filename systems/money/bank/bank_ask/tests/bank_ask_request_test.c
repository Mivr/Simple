#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/bank_ask/tests/bank_ask_bench.h"

enum {
    REQUEST = BANK_ASK_TOOL_REQUEST_PAYMENT,
    UNREAD = 1,
    CREDIT_NOTE = 2,
    GOOD = 3,
    NO_IBAN = 4,
    OTHER_IBAN = 5,
    PRINTED_PAID = 6,
    PAID_ELSEWHERE = 7,
    PAID_IN_CASH = 8,
    CASH_VOIDED = 9,
    REQUESTED = 10,
    PAID_BY_REQUEST = 11,
    REQUEST_CANCELLED = 12,
    SECOND_GOOD = 13
};

static char arguments[1024];

static const char *request_for(const char *ids, const char *amount) {
    int written = snprintf(arguments, sizeof arguments,
                           "{\"beneficiary_id\":\"%s\",\"amount\":%s,\"reason\":\"Ice for the bar\","
                           "\"due_date\":\"2026-12-05\",\"invoice_ids\":%s}",
                           bench_ice_id, amount, ids);
    return written > 0 && (size_t)written < sizeof arguments ? arguments : "{}";
}

static void linked_invoices(void) {
    bank_ask_bench_invoice(PAID_IN_CASH, bench_ice_iban);
    bank_ask_bench_invoice(CASH_VOIDED, bench_ice_iban);
    bank_ask_bench_entry(1, false);
    bank_ask_bench_entry(2, true);
    bank_ask_bench_link(PAID_IN_CASH, INVOICES_PAID_BY_LEDGER, 1);
    bank_ask_bench_link(CASH_VOIDED, INVOICES_PAID_BY_LEDGER, 2);
    bank_ask_bench_invoice(REQUESTED, bench_ice_iban);
    bank_ask_bench_invoice(PAID_BY_REQUEST, bench_ice_iban);
    bank_ask_bench_invoice(REQUEST_CANCELLED, bench_ice_iban);
    bank_ask_bench_request(1, MONEY_BANK_REQUESTED, 0);
    bank_ask_bench_request(2, MONEY_BANK_PAID, bank_ask_bench_day("2026-11-30"));
    bank_ask_bench_request(3, MONEY_BANK_CANCELLED, 0);
    bank_ask_bench_link(REQUESTED, INVOICES_PAID_BY_REQUEST, 1);
    bank_ask_bench_link(PAID_BY_REQUEST, INVOICES_PAID_BY_REQUEST, 2);
    bank_ask_bench_link(REQUEST_CANCELLED, INVOICES_PAID_BY_REQUEST, 3);
}

static bool story(void) {
    if (!bank_ask_bench_reset()) return false;
    if (!bank_ask_bench_payee(bench_ice_id, bench_ice_iban, 0) || !bank_ask_bench_payee(bench_sound_id, bench_sound_iban, 0)) return false;
    bench_unread(UNREAD);
    bench_invoice_of(CREDIT_NOTE, bench_ice_iban, INVOICES_KIND_CREDIT_NOTE, 0);
    bank_ask_bench_invoice(GOOD, bench_ice_iban);
    bank_ask_bench_invoice(NO_IBAN, NULL);
    bank_ask_bench_invoice(OTHER_IBAN, bench_other_iban);
    bench_invoice_of(PRINTED_PAID, bench_ice_iban, INVOICES_KIND_INVOICE, INVOICES_FLAG_PRINTED_PAID);
    bank_ask_bench_invoice(PAID_ELSEWHERE, bench_ice_iban);
    bank_ask_bench_link(PAID_ELSEWHERE, INVOICES_PAID_ELSEWHERE, 0);
    linked_invoices();
    bank_ask_bench_invoice(SECOND_GOOD, bench_ice_iban);
    return bank_ask_bench_preset();
}

static bank_answered_requests refusal_of(uint8_t refusal, uint32_t invoice, const char *iban) {
    bank_answered_requests answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = BANK_OUTCOME_REFUSED;
    answered.refusal = refusal;
    answered.invoice = invoice;
    answered.iban_len = (uint8_t)strlen(iban);
    memcpy(answered.iban, iban, strlen(iban));
    return answered;
}

static bool refused_with(const char *ids, uint8_t refusal, uint32_t invoice, uint32_t other) {
    bank_answered_requests answered = refusal_of(refusal, invoice, bench_ice_iban);
    answered.other_request = other;
    return bench_requests_is(REQUEST, request_for(ids, "100"), &answered, "");
}

static bool refused_naming(const char *ids, uint32_t invoice, const char *named) {
    bank_answered_requests answered = refusal_of(BANK_REFUSAL_INVOICE_OTHER_IBAN, invoice, bench_ice_iban);
    return bench_requests_is(REQUEST, request_for(ids, "100"), &answered, named);
}

static bank_payreq_request sent_of(int32_t amount_cents, const char *iban) {
    bank_payreq_request request;
    memset(&request, 0, sizeof request);
    request.amount_cents = amount_cents;
    request.due_day = bank_ask_bench_day("2026-12-05");
    request.iban_len = (uint8_t)strlen(iban);
    memcpy(request.iban, iban, strlen(iban));
    return request;
}

static void paid_and_iban_refusals(ctest_t *test) {
    CHECK(test, refused_with("[6]", BANK_REFUSAL_INVOICE_PAID, PRINTED_PAID, 0));
    CHECK(test, refused_with("[7]", BANK_REFUSAL_INVOICE_PAID, PAID_ELSEWHERE, 0));
    CHECK(test, refused_with("[8]", BANK_REFUSAL_INVOICE_PAID, PAID_IN_CASH, 0));
    CHECK(test, refused_with("[4]", BANK_REFUSAL_INVOICE_NO_IBAN, NO_IBAN, 0));
    CHECK(test, refused_naming("[5]", OTHER_IBAN, bench_other_iban));
}

static void t_each_unpayable_invoice_is_refused_before_anything_is_submitted(ctest_t *test) {
    CHECK(test, story());
    CHECK(test, refused_with("[1]", BANK_REFUSAL_INVOICE_NOT_PAYABLE, UNREAD, 0));
    CHECK(test, refused_with("[2]", BANK_REFUSAL_INVOICE_NOT_PAYABLE, CREDIT_NOTE, 0));
    CHECK(test, refused_with("[10]", BANK_REFUSAL_INVOICE_IN_REQUEST, REQUESTED, 1));
    CHECK(test, refused_with("[11]", BANK_REFUSAL_INVOICE_PAID, PAID_BY_REQUEST, 0));
    paid_and_iban_refusals(test);
}

static void t_the_second_of_two_invoices_failing_refuses_both(ctest_t *test) {
    CHECK(test, story());
    CHECK(test, refused_with("[3,8]", BANK_REFUSAL_INVOICE_PAID, PAID_IN_CASH, 0));
    CHECK(test, refused_naming("[3,5]", OTHER_IBAN, bench_other_iban));
    CHECK(test, refused_with("[5,1]", BANK_REFUSAL_INVOICE_NOT_PAYABLE, UNREAD, 0));
}

static void t_dead_links_are_accepted_and_relinked(ctest_t *test) {
    bank_payreq_request request = sent_of(20000, bench_ice_iban);
    request.invoice_count = 2;
    request.invoices[0] = REQUEST_CANCELLED;
    request.invoices[1] = CASH_VOIDED;
    CHECK(test, story());
    CHECK(test, bench_request_is(request_for("[12,9]", "200"), &request, "Ice for the bar"));
}

static void t_a_request_carries_every_field_it_names(ctest_t *test) {
    bank_payreq_request request = sent_of(12550, bench_ice_iban);
    request.invoice_count = 2;
    request.invoices[0] = GOOD;
    request.invoices[1] = SECOND_GOOD;
    CHECK(test, story());
    CHECK(test, bench_request_is(request_for("[3,13]", "125.50"), &request, "Ice for the bar"));
    request = sent_of(1, bench_sound_iban);
    CHECK(test, bench_request_is("{\"iban\":\"bg73 test 5678 1098 7654 32\",\"amount\":0.01,\"reason\":\"x\","
                                 "\"due_date\":\"2026-12-05\"}", &request, "x"));
}

static void t_a_gone_beneficiary_is_refused(ctest_t *test) {
    bank_answered_requests answered = refusal_of(BANK_REFUSAL_BENEFICIARY_GONE, 0, bench_sound_iban);
    CHECK(test, story());
    bench_wallet()->payees[1].flags = BANK_BENEFICIARY_GONE;
    CHECK(test, bank_ask_bench_preset());
    CHECK(test, bank_ask_bench_account(bench_sound_id, answered.account));
    snprintf(arguments, sizeof arguments,
             "{\"beneficiary_id\":\"%s\",\"amount\":1,\"reason\":\"x\",\"due_date\":\"2026-12-05\",\"invoice_ids\":[5]}",
             bench_sound_id);
    CHECK(test, bench_requests_is(REQUEST, arguments, &answered, ""));
}

static void t_a_full_list_is_refused_before_submitting(ctest_t *test) {
    bank_answered_requests answered = refusal_of(BANK_REFUSAL_LIST_FULL, 0, bench_ice_iban);
    CHECK(test, story());
    bank_ask_bench_request(BANK_REQUESTS_MAX, MONEY_BANK_REQUESTED, 0);
    CHECK(test, bank_ask_bench_preset());
    CHECK(test, bench_requests_is(REQUEST, request_for("[3]", "100"), &answered, ""));
    bank_ask_bench_bank()->n_requests = BANK_REQUESTS_MAX - 1u;
    CHECK(test, bank_ask_bench_preset());
    CHECK_EQ_U64(test, bank_ask_bench_ask(REQUEST, request_for("[3]", "100")), EVTEST_OK);
    CHECK_EQ_U64(test, bank_ask_bench_output_kind(0), BANK_PAYREQ_REQUEST);
}

static void t_a_list_full_comes_after_the_invoices(ctest_t *test) {
    CHECK(test, story());
    bank_ask_bench_request(BANK_REQUESTS_MAX, MONEY_BANK_REQUESTED, 0);
    CHECK(test, bank_ask_bench_preset());
    CHECK(test, refused_with("[8]", BANK_REFUSAL_INVOICE_PAID, PAID_IN_CASH, 0));
    CHECK(test, refused_naming("[5]", OTHER_IBAN, bench_other_iban));
}

static void t_a_gone_beneficiary_comes_before_the_invoices(ctest_t *test) {
    bank_answered_requests answered = refusal_of(BANK_REFUSAL_BENEFICIARY_GONE, 0, bench_ice_iban);
    CHECK(test, story());
    bench_wallet()->payees[0].flags = BANK_BENEFICIARY_GONE | BANK_BENEFICIARY_ARCHIVED;
    CHECK(test, bank_ask_bench_preset());
    CHECK(test, bank_ask_bench_account(bench_ice_id, answered.account));
    CHECK(test, bench_requests_is(REQUEST, request_for("[1]", "100"), &answered, ""));
}

static void t_an_archived_beneficiary_is_still_paid(ctest_t *test) {
    bank_payreq_request request = sent_of(10000, bench_ice_iban);
    CHECK(test, story());
    bench_wallet()->payees[0].flags = BANK_BENEFICIARY_ARCHIVED;
    CHECK(test, bank_ask_bench_preset());
    request.invoice_count = 1;
    request.invoices[0] = GOOD;
    CHECK(test, bench_request_is(request_for("[3]", "100"), &request, "Ice for the bar"));
}

CTEST_SUITE("bank_ask_request",
            {"each_unpayable_invoice_is_refused_before_anything_is_submitted",
             t_each_unpayable_invoice_is_refused_before_anything_is_submitted},
            {"the_second_of_two_invoices_failing_refuses_both", t_the_second_of_two_invoices_failing_refuses_both},
            {"dead_links_are_accepted_and_relinked", t_dead_links_are_accepted_and_relinked},
            {"a_request_carries_every_field_it_names", t_a_request_carries_every_field_it_names},
            {"a_gone_beneficiary_is_refused", t_a_gone_beneficiary_is_refused},
            {"a_full_list_is_refused_before_submitting", t_a_full_list_is_refused_before_submitting},
            {"a_list_full_comes_after_the_invoices", t_a_list_full_comes_after_the_invoices},
            {"a_gone_beneficiary_comes_before_the_invoices", t_a_gone_beneficiary_comes_before_the_invoices},
            {"an_archived_beneficiary_is_still_paid", t_an_archived_beneficiary_is_still_paid})

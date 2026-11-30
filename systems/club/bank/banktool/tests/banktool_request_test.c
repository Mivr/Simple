#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/banktool/tests/bkfx.h"

enum {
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
    SECOND_GOOD = 13,
    HUNDRED = 10000
};

static char g_args[1024];

static const char *request_for(const char *ids, const char *amount) {
    int written = snprintf(g_args, sizeof g_args,
                           "{\"beneficiary_id\":\"%s\",\"amount\":%s,\"reason\":\"Ice for the bar\","
                           "\"due_date\":\"2026-12-05\",\"invoice_ids\":%s}",
                           bkfx_ice_id, amount, ids);
    return written > 0 && (size_t)written < sizeof g_args ? g_args : "{}";
}

static bool ok_call(const char *tool, const char *args) {
    bool is_error = true;
    const char *text = bkfx_call(tool, args, &is_error);
    return !is_error && text[0] != '(';
}

static bool cash_invoices(void) {
    uint32_t paid_entry, voided_entry;
    if (bkfx_invoice(PAID_IN_CASH, HUNDRED, bkfx_ice_iban) != PAID_IN_CASH) return false;
    if (bkfx_invoice(CASH_VOIDED, HUNDRED, bkfx_ice_iban) != CASH_VOIDED) return false;
    paid_entry = bkfx_cash_out(bkfx_day("2026-11-29"), HUNDRED);
    voided_entry = bkfx_cash_out(bkfx_day("2026-11-29"), HUNDRED);
    if (paid_entry == 0 || voided_entry == 0) return false;
    if (!bkfx_link(PAID_IN_CASH, INVOICES_PAID_BY_LEDGER, paid_entry)) return false;
    return bkfx_link(CASH_VOIDED, INVOICES_PAID_BY_LEDGER, voided_entry) && bkfx_void_cash(voided_entry);
}

static bool request_invoices(void) {
    if (bkfx_invoice(REQUESTED, HUNDRED, bkfx_ice_iban) != REQUESTED) return false;
    if (bkfx_invoice(PAID_BY_REQUEST, HUNDRED, bkfx_ice_iban) != PAID_BY_REQUEST) return false;
    if (bkfx_invoice(REQUEST_CANCELLED, HUNDRED, bkfx_ice_iban) != REQUEST_CANCELLED) return false;
    if (!ok_call("request_payment", request_for("[10]", "100"))) return false;
    if (!ok_call("request_payment", request_for("[11]", "100"))) return false;
    if (!ok_call("request_payment", request_for("[12]", "100"))) return false;
    return ok_call("mark_payment_paid", "{\"request_id\":2}") && ok_call("cancel_payment_request", "{\"request_id\":3}");
}

static bool story(void) {
    if (!bkfx_open(bkfx_local("2026-11-30", 14, 30))) return false;
    if (!bkfx_payee(bkfx_ice_id, bkfx_ice_iban, "Ice supplier", "Example Ice Ltd", false)) return false;
    if (!bkfx_payee(bkfx_sound_id, bkfx_sound_iban, "Sound rental", "Example Audio Ltd", false)) return false;
    if (bkfx_unread_invoice(UNREAD) != UNREAD) return false;
    if (bkfx_invoice_of(CREDIT_NOTE, HUNDRED, bkfx_ice_iban, INVOICES_KIND_CREDIT_NOTE, 0) != CREDIT_NOTE) return false;
    if (bkfx_invoice(GOOD, HUNDRED, bkfx_ice_iban) != GOOD) return false;
    if (bkfx_invoice(NO_IBAN, HUNDRED, NULL) != NO_IBAN) return false;
    if (bkfx_invoice(OTHER_IBAN, HUNDRED, bkfx_other_iban) != OTHER_IBAN) return false;
    if (bkfx_invoice_of(PRINTED_PAID, HUNDRED, bkfx_ice_iban, INVOICES_KIND_INVOICE, INVOICES_FLAG_PRINTED_PAID) !=
        PRINTED_PAID) {
        return false;
    }
    if (bkfx_invoice(PAID_ELSEWHERE, HUNDRED, bkfx_ice_iban) != PAID_ELSEWHERE) return false;
    if (!bkfx_replay_elsewhere(PAID_ELSEWHERE) || !cash_invoices() || !request_invoices()) return false;
    return bkfx_invoice(SECOND_GOOD, 2550, bkfx_ice_iban) == SECOND_GOOD;
}

static uint8_t pay_state(uint32_t invoice) {
    const banktool_ctx_t *ctx = bkfx_ctx();
    return invoices_pay_state(bkfx_slice(INVOICES_SLICE), bkfx_slice(LEDGER_SLICE), &ctx->invoice_requests, invoice);
}

static void refused_with(ctest_t *t, const char *ids, const char *expected) {
    uint32_t before = bkfx_submits(), requests = payreq_count(bkfx_slice(PAYREQ_SLICE));
    CHECK_EQ_STR(t, bkfx_error("request_payment", request_for(ids, "100")), expected);
    CHECK_EQ_U64(t, bkfx_submits(), before);
    CHECK_EQ_U64(t, payreq_count(bkfx_slice(PAYREQ_SLICE)), requests);
}

static void t_each_unpayable_invoice_is_refused_before_anything_is_submitted(ctest_t *t) {
    static const char not_payable[] = " is not a read invoice that can be paid (not read yet, not an invoice, or a "
                                      "credit note); nothing changed.\n";
    char expected[256];
    CHECK(t, story());
    snprintf(expected, sizeof expected, "Refused: invoice 1%s", not_payable);
    refused_with(t, "[1]", expected);
    snprintf(expected, sizeof expected, "Refused: invoice 2%s", not_payable);
    refused_with(t, "[2]", expected);
    refused_with(t, "[10]", "Refused: invoice 10 is already in payment request 1; nothing changed.\n");
    refused_with(t, "[11]", "Refused: invoice 11 is already paid; nothing changed.\n");
    refused_with(t, "[6]", "Refused: invoice 6 is already paid; nothing changed.\n");
    refused_with(t, "[7]", "Refused: invoice 7 is already paid; nothing changed.\n");
    refused_with(t, "[8]", "Refused: invoice 8 is already paid; nothing changed.\n");
    refused_with(t, "[4]",
                 "Refused: invoice 4 has no valid IBAN; correct it with correct_invoice first. Nothing changed.\n");
    refused_with(t, "[5]",
                 "Refused: invoice 5 names IBAN BG15XMPL98765432109876, not BG95EXMP12341012345678; nothing changed.\n");
}

static void t_the_second_of_two_invoices_failing_refuses_both(ctest_t *t) {
    CHECK(t, story());
    refused_with(t, "[3,8]", "Refused: invoice 8 is already paid; nothing changed.\n");
    refused_with(t, "[3,5]",
                 "Refused: invoice 5 names IBAN BG15XMPL98765432109876, not BG95EXMP12341012345678; nothing changed.\n");
    refused_with(t, "[5,1]",
                 "Refused: invoice 1 is not a read invoice that can be paid (not read yet, not an invoice, or a credit "
                 "note); nothing changed.\n");
    CHECK_EQ_U64(t, pay_state(GOOD), INVOICES_PAY_UNPAID);
}

static void t_dead_links_are_accepted_and_relinked(ctest_t *t) {
    const char *text;
    uint32_t linked[4];
    CHECK(t, story());
    CHECK_EQ_U64(t, pay_state(CASH_VOIDED), INVOICES_PAY_UNPAID);
    CHECK_EQ_U64(t, pay_state(REQUEST_CANCELLED), INVOICES_PAY_UNPAID);
    text = bkfx_ok("request_payment", request_for("[12,9]", "200"));
    CHECK_EQ_STR(t, bkfx_line(text, 0), "Requested payment 4; not paid yet. Pay it in the Viva app:");
    CHECK_EQ_STR(t, bkfx_line(text, 5), "Invoices: 12, 9 (together 200.00 EUR).");
    CHECK_EQ_STR(t, bkfx_line(text, 6), "When it is paid, call mark_payment_paid with request_id 4.");
    CHECK_EQ_U64(t, pay_state(REQUEST_CANCELLED), INVOICES_PAY_REQUESTED);
    CHECK_EQ_U64(t, pay_state(CASH_VOIDED), INVOICES_PAY_REQUESTED);
    CHECK_EQ_U64(t, invoices_of_request(bkfx_slice(INVOICES_SLICE), 4, linked, 4), 2);
    CHECK_EQ_U64(t, invoices_of_request(bkfx_slice(INVOICES_SLICE), 3, linked, 4), 0);
    CHECK(t, strstr(bkfx_ok("list_payment_requests", "{\"request_id\":4}"),
                    "| reason: Ice for the bar | invoices 9, 12 | by Ana Petrova 2026-11-30 14:30\n") != NULL);
}

static void t_a_refused_link_is_a_warning_and_the_next_is_tried(ctest_t *t) {
    const char *text;
    CHECK(t, story());
    bkfx_fail_submit(3);
    text = bkfx_ok("request_payment", request_for("[3,13]", "125.50"));
    CHECK_EQ_STR(t, bkfx_line(text, 0), "Requested payment 4; not paid yet. Pay it in the Viva app:");
    CHECK_EQ_STR(t, bkfx_line(text, 6), "Warning: invoice 3 was not linked: the change could not be recorded.");
    CHECK_EQ_STR(t, bkfx_line(text, 7), "When it is paid, call mark_payment_paid with request_id 4.");
    CHECK_EQ_U64(t, pay_state(GOOD), INVOICES_PAY_UNPAID);
    CHECK_EQ_U64(t, pay_state(SECOND_GOOD), INVOICES_PAY_REQUESTED);
    bkfx_forge_rejection(INVOICES_SET_PAYMENT, INVOICES_REJECT_ALREADY_LINKED);
    text = bkfx_ok("request_payment", request_for("[3]", "100"));
    CHECK_EQ_STR(t, bkfx_line(text, 6), "Warning: invoice 3 was not linked: it is already linked to another payment.");
    CHECK_EQ_U64(t, bkfx_submitted(bkfx_submits() - 1u), INVOICES_SET_PAYMENT);
}

static void t_a_sum_that_differs_is_a_warning(ctest_t *t) {
    const char *text;
    CHECK(t, story());
    text = bkfx_ok("request_payment", request_for("[3,13]", "90"));
    CHECK_EQ_STR(t, bkfx_line(text, 5), "Invoices: 3, 13 (together 125.50 EUR).");
    CHECK_EQ_STR(t, bkfx_line(text, 6), "Warning: the invoices add up to 125.50 EUR, the request is 90.00 EUR.");
}

static void t_a_gone_beneficiary_is_refused(ctest_t *t) {
    char args[256];
    uint32_t before;
    CHECK(t, story());
    CHECK(t, bkfx_payees_end(bkfx_ice_id));
    before = bkfx_submits();
    snprintf(args, sizeof args,
             "{\"beneficiary_id\":\"%s\",\"amount\":1,\"reason\":\"x\",\"due_date\":\"2026-12-05\"}", bkfx_sound_id);
    CHECK_EQ_STR(t, bkfx_error("request_payment", args),
                 "Refused: beneficiary 9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f is no longer saved in the Viva app; "
                 "nothing changed.\n");
    CHECK_EQ_U64(t, bkfx_submits(), before);
}

static void t_rejections_and_failures_of_the_request_are_reported(ctest_t *t) {
    CHECK(t, story());
    bkfx_forge_rejection(PAYREQ_REQUEST, PAYREQ_REJECT_BAD_DATE);
    CHECK_EQ_STR(t, bkfx_error("request_payment", request_for("[3]", "100")),
                 "Refused: the request is not valid (reason 4); nothing changed.\n");
    bkfx_forge_rejection(PAYREQ_REQUEST, PAYREQ_REJECT_FULL);
    CHECK_EQ_STR(t, bkfx_error("request_payment", request_for("[3]", "100")),
                 "Refused: the list of payment requests is full (2048); nothing changed.\n");
    bkfx_forge_rejection(0, 0);
    bkfx_forge_silence(PAYREQ_REQUEST);
    CHECK_EQ_STR(t, bkfx_error("request_payment", request_for("[3]", "100")),
                 "Not requested: the change could not be recorded.\n");
    bkfx_forge_silence(0);
    bkfx_fail_submit(1);
    CHECK_EQ_STR(t, bkfx_error("request_payment", request_for("[3]", "100")),
                 "Not requested: the change could not be recorded.\n");
    CHECK_EQ_U64(t, pay_state(GOOD), INVOICES_PAY_UNPAID);
}

static void t_the_reason_travels_in_parts(ctest_t *t) {
    char reason[160];
    const char *text;
    size_t position;
    uint32_t before;
    CHECK(t, story());
    for (position = 0; position < 70; position++) memcpy(reason + 2u * position, "\xd0\x96", 2);
    reason[140] = 0;
    snprintf(g_args, sizeof g_args, "{\"iban\":\"%s\",\"amount\":3,\"reason\":\"%s\",\"due_date\":\"2026-12-05\"}",
             bkfx_ice_iban, reason);
    before = bkfx_submits();
    text = bkfx_ok("request_payment", g_args);
    CHECK_EQ_STR(t, bkfx_line(text, 0), "Requested payment 4; not paid yet. Pay it in the Viva app:");
    CHECK_EQ_U64(t, bkfx_submits() - before, 4);
    CHECK(t, payreq_reason_complete(bkfx_slice(PAYREQ_TEXTS_SLICE), 4));
    CHECK_EQ_U64(t, payreq_reason(bkfx_slice(PAYREQ_TEXTS_SLICE), 4).len, 140);
    CHECK(t, memcmp(payreq_reason(bkfx_slice(PAYREQ_TEXTS_SLICE), 4).ptr, reason, 140) == 0);
}

static void t_a_reason_part_lost_is_a_warning(ctest_t *t) {
    char reason[160];
    const char *text;
    CHECK(t, story());
    memset(reason, 'q', 120);
    reason[120] = 0;
    snprintf(g_args, sizeof g_args, "{\"iban\":\"%s\",\"amount\":3,\"reason\":\"%s\",\"due_date\":\"2026-12-05\"}",
             bkfx_ice_iban, reason);
    bkfx_fail_submit(3);
    text = bkfx_ok("request_payment", g_args);
    CHECK_EQ_STR(t, bkfx_line(text, 5),
                 "Warning: the reason was not recorded completely; cancel this request and request it again.");
    CHECK(t, !payreq_reason_complete(bkfx_slice(PAYREQ_TEXTS_SLICE), 4));
    CHECK(t, strstr(bkfx_ok("list_payment_requests", "{}"), "| reason: (reason incomplete) |") != NULL);
    CHECK(t, strstr(bkfx_ok("list_payment_requests", "{\"request_id\":4}"), "  Reason: (reason incomplete)\n") != NULL);
}

static void t_a_full_list_is_refused_before_submitting(ctest_t *t) {
    uint32_t number, before;
    bool all_added = true;
    CHECK(t, story());
    for (number = 4; number <= PAYREQ_CAP; number++) {
        all_added = all_added && ok_call("request_payment", "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,"
                                                            "\"reason\":\"r\",\"due_date\":\"2026-12-05\"}");
    }
    CHECK(t, all_added);
    CHECK(t, payreq_full(bkfx_slice(PAYREQ_SLICE)));
    before = bkfx_submits();
    CHECK_EQ_STR(t, bkfx_error("request_payment", request_for("[3]", "100")),
                 "Refused: the list of payment requests is full (2048); nothing changed.\n");
    CHECK_EQ_U64(t, bkfx_submits(), before);
}

CTEST_SUITE("banktool_request",
            {"each_unpayable_invoice_is_refused_before_anything_is_submitted",
             t_each_unpayable_invoice_is_refused_before_anything_is_submitted},
            {"the_second_of_two_invoices_failing_refuses_both", t_the_second_of_two_invoices_failing_refuses_both},
            {"dead_links_are_accepted_and_relinked", t_dead_links_are_accepted_and_relinked},
            {"a_refused_link_is_a_warning_and_the_next_is_tried", t_a_refused_link_is_a_warning_and_the_next_is_tried},
            {"a_sum_that_differs_is_a_warning", t_a_sum_that_differs_is_a_warning},
            {"a_gone_beneficiary_is_refused", t_a_gone_beneficiary_is_refused},
            {"rejections_and_failures_of_the_request_are_reported",
             t_rejections_and_failures_of_the_request_are_reported},
            {"the_reason_travels_in_parts", t_the_reason_travels_in_parts},
            {"a_reason_part_lost_is_a_warning", t_a_reason_part_lost_is_a_warning},
            {"a_full_list_is_refused_before_submitting", t_a_full_list_is_refused_before_submitting})

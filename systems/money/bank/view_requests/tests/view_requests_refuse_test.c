#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_requests/tests/view_requests_bench.h"

static const char not_payable[] = " is not a read invoice that can be paid (not read yet, not an invoice, or a credit note); "
                                  "nothing changed.\n";

static bool refused_says(uint8_t refusal, uint32_t invoice, const char *expected) {
    bank_answered_requests answered = rqb_refused(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, refusal);
    answered.invoice = invoice;
    answered.other_request = 7;
    answered.iban_len = (uint8_t)strlen(rqb_ice_iban);
    memcpy(answered.iban, rqb_ice_iban, answered.iban_len);
    return rqb_errors(&answered, "", expected);
}

static void t_each_unpayable_invoice_is_refused_with_its_text(ctest_t *test) {
    static char expected[256];
    CHECK(test, rqb_open());
    CHECK(test, refused_says(BANK_REFUSAL_INVOICE_PAID, 11, "Refused: invoice 11 is already paid; nothing changed.\n"));
    CHECK(test, refused_says(BANK_REFUSAL_INVOICE_IN_REQUEST, 10, "Refused: invoice 10 is already in payment request 7; nothing changed.\n"));
    (void)snprintf(expected, sizeof expected, "Refused: invoice 2%s", not_payable);
    CHECK(test, refused_says(BANK_REFUSAL_INVOICE_NOT_PAYABLE, 2, expected));
    CHECK(test, refused_says(BANK_REFUSAL_INVOICE_NO_IBAN, 4,
                             "Refused: invoice 4 has no valid IBAN; correct it with correct_invoice first. Nothing changed.\n"));
}

static void t_another_iban_names_both_ibans(ctest_t *test) {
    bank_answered_requests answered = rqb_refused(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, BANK_REFUSAL_INVOICE_OTHER_IBAN);
    answered.invoice = 5;
    answered.iban_len = (uint8_t)strlen(rqb_ice_iban);
    memcpy(answered.iban, rqb_ice_iban, answered.iban_len);
    CHECK(test, rqb_open());
    CHECK(test, rqb_errors(&answered, rqb_other_iban,
                           "Refused: invoice 5 names IBAN BG15XMPL98765432109876, not BG95EXMP12341012345678; nothing changed.\n"));
}

static void t_a_gone_beneficiary_is_named_by_its_id(ctest_t *test) {
    bank_answered_requests answered = rqb_refused(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, BANK_REFUSAL_BENEFICIARY_GONE);
    CHECK(test, rqb_open());
    CHECK(test, wallet_id_from_text(core_str_from_cstr(rqb_sound_id), answered.account));
    CHECK(test, rqb_errors(&answered, "",
                           "Refused: beneficiary 9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f is no longer saved in the Viva app; "
                           "nothing changed.\n"));
}

static void t_a_full_list_is_refused(ctest_t *test) {
    bank_answered_requests ask = rqb_refused(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, BANK_REFUSAL_LIST_FULL);
    bank_answered_requests handler = rqb_refused(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, BANK_REFUSAL_NONE);
    CHECK(test, rqb_open());
    handler.module_reason = BANK_PAYREQ_REJECT_FULL;
    CHECK(test, rqb_errors(&ask, "", "Refused: the list of payment requests is full (2048); nothing changed.\n"));
    CHECK(test, rqb_errors(&handler, "", "Refused: the list of payment requests is full (2048); nothing changed.\n"));
}

static void t_a_rejected_request_names_its_reason(ctest_t *test) {
    bank_answered_requests handler = rqb_refused(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, BANK_REFUSAL_NONE);
    bank_answered_requests ask = rqb_refused(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, BANK_REFUSAL_NOT_VALID);
    CHECK(test, rqb_open());
    handler.module_reason = BANK_PAYREQ_REJECT_BAD_DATE;
    ask.module_reason = BANK_PAYREQ_REJECT_BAD_IBAN;
    CHECK(test, rqb_errors(&handler, "", "Refused: the request is not valid (reason 4); nothing changed.\n"));
    CHECK(test, rqb_errors(&ask, "", "Refused: the request is not valid (reason 2); nothing changed.\n"));
}

static void t_a_closed_request_is_refused_with_its_day(ctest_t *test) {
    bank_answered_requests paid = rqb_refused(VIEW_REQUESTS_TOOL_MARK_PAID, BANK_REFUSAL_REQUEST_PAID);
    bank_answered_requests cancelled = rqb_refused(VIEW_REQUESTS_TOOL_CANCEL, BANK_REFUSAL_REQUEST_CANCELLED);
    CHECK(test, rqb_story_two());
    paid.request = 1;
    paid.paid_day = rqb_day("2026-11-30");
    cancelled.request = 2;
    CHECK(test, rqb_errors(&paid, "", "Refused: request 1 is already paid on 2026-11-30; nothing changed.\n"));
    paid.call.ticket.tool = VIEW_REQUESTS_TOOL_CANCEL;
    CHECK(test, rqb_errors(&paid, "", "Refused: request 1 is already paid on 2026-11-30; nothing changed.\n"));
    CHECK(test, rqb_errors(&cancelled, "", "Refused: request 2 is already cancelled; nothing changed.\n"));
    cancelled.call.ticket.tool = VIEW_REQUESTS_TOOL_MARK_PAID;
    CHECK(test, rqb_errors(&cancelled, "", "Refused: request 2 is already cancelled; nothing changed.\n"));
}

static void t_a_paid_request_without_a_day_prints_day_zero(ctest_t *test) {
    bank_answered_requests paid = rqb_refused(VIEW_REQUESTS_TOOL_MARK_PAID, BANK_REFUSAL_REQUEST_PAID);
    CHECK(test, rqb_story_two());
    paid.request = 1;
    CHECK(test, rqb_errors(&paid, "", "Refused: request 1 is already paid on 1970-01-01; nothing changed.\n"));
}

static void t_a_rejected_change_names_its_reason(ctest_t *test) {
    bank_answered_requests mark = rqb_refused(VIEW_REQUESTS_TOOL_MARK_PAID, BANK_REFUSAL_NOT_VALID);
    bank_answered_requests cancel = rqb_refused(VIEW_REQUESTS_TOOL_CANCEL, BANK_REFUSAL_NONE);
    CHECK(test, rqb_story_two());
    mark.request = 1;
    mark.module_reason = BANK_PAYREQ_REJECT_BAD_DATE;
    cancel.request = 1;
    cancel.module_reason = BANK_PAYREQ_REJECT_NOT_REQUESTED;
    CHECK(test, rqb_errors(&mark, "", "Refused: the change is not valid (reason 4); nothing changed.\n"));
    CHECK(test, rqb_errors(&cancel, "", "Refused: the change is not valid (reason 6); nothing changed.\n"));
}

static void t_a_rejection_of_a_closed_request_reads_its_record(ctest_t *test) {
    bank_answered_requests cancel = rqb_refused(VIEW_REQUESTS_TOOL_CANCEL, BANK_REFUSAL_NONE);
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_mark(1, RQB_BORIS, "2026-11-29"));
    CHECK(test, rqb_cancel(2, RQB_BORIS));
    cancel.module_reason = BANK_PAYREQ_REJECT_NOT_REQUESTED;
    cancel.request = 1;
    CHECK(test, rqb_errors(&cancel, "", "Refused: request 1 is already paid on 2026-11-29; nothing changed.\n"));
    cancel.request = 2;
    CHECK(test, rqb_errors(&cancel, "", "Refused: request 2 is already cancelled; nothing changed.\n"));
    cancel.request = 0;
    CHECK(test, rqb_errors(&cancel, "", "Refused: the change is not valid (reason 6); nothing changed.\n"));
}

static bool not_recorded_says(uint16_t tool, const char *expected) {
    bank_answered_requests answered = rqb_answered(tool, BANK_OUTCOME_BROKEN);
    answered.refusal = BANK_REFUSAL_NOT_RECORDED;
    return rqb_errors(&answered, "", expected);
}

static void t_a_failed_change_is_reported_as_not_recorded(ctest_t *test) {
    CHECK(test, rqb_open());
    CHECK(test, not_recorded_says(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, "Not requested: the change could not be recorded.\n"));
    CHECK(test, not_recorded_says(VIEW_REQUESTS_TOOL_MARK_PAID, "Not marked: the change could not be recorded.\n"));
    CHECK(test, not_recorded_says(VIEW_REQUESTS_TOOL_CANCEL, "Not cancelled: the change could not be recorded.\n"));
    CHECK(test, not_recorded_says(VIEW_REQUESTS_TOOL_LIST, "the bank tools are not available.\n"));
}

static void t_the_ask_texts_are_printed_with_a_line_feed(ctest_t *test) {
    bank_answered_requests bad = rqb_answered(VIEW_REQUESTS_TOOL_LIST, BANK_OUTCOME_BAD_ARGUMENTS);
    bank_answered_requests broken = rqb_answered(VIEW_REQUESTS_TOOL_CANCEL, BANK_OUTCOME_BROKEN);
    CHECK(test, rqb_open());
    CHECK(test, rqb_errors(&bad, "status: give open, paid, cancelled or all.", "status: give open, paid, cancelled or all.\n"));
    CHECK(test, rqb_errors(&broken, "the bank tools are not available.", "the bank tools are not available.\n"));
}

CTEST_SUITE("view_requests_refuse",
            {"each_unpayable_invoice_is_refused_with_its_text", t_each_unpayable_invoice_is_refused_with_its_text},
            {"another_iban_names_both_ibans", t_another_iban_names_both_ibans},
            {"a_gone_beneficiary_is_named_by_its_id", t_a_gone_beneficiary_is_named_by_its_id},
            {"a_full_list_is_refused", t_a_full_list_is_refused},
            {"a_rejected_request_names_its_reason", t_a_rejected_request_names_its_reason},
            {"a_closed_request_is_refused_with_its_day", t_a_closed_request_is_refused_with_its_day},
            {"a_paid_request_without_a_day_prints_day_zero", t_a_paid_request_without_a_day_prints_day_zero},
            {"a_rejected_change_names_its_reason", t_a_rejected_change_names_its_reason},
            {"a_rejection_of_a_closed_request_reads_its_record", t_a_rejection_of_a_closed_request_reads_its_record},
            {"a_failed_change_is_reported_as_not_recorded", t_a_failed_change_is_reported_as_not_recorded},
            {"the_ask_texts_are_printed_with_a_line_feed", t_the_ask_texts_are_printed_with_a_line_feed})

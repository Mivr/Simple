#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_requests/tests/view_requests_bench.h"

static const char not_available[] = "the bank tools are not available.\n";

static bool direct_says(const bank_answered_requests *answered, const rqb_direct *given, const char *expected) {
    static rqb_book book;
    core_str_t text;
    bool is_error = false;
    rqb_direct_run(answered, given, &book);
    if (book.reserves != 1u || book.commits != 1u || book.reserved_kind != BANK_CALL_REPLY) return false;
    if (!rqb_render_payload(book.bytes, book.reserved_bytes, &text, &is_error)) return false;
    return is_error && text.len == strlen(expected) && memcmp(text.ptr, expected, text.len) == 0;
}

static rqb_direct plain(const char *tail) {
    rqb_direct given = {.tail = tail, .tail_bytes = (uint32_t)strlen(tail), .time_us = (int64_t)1800000000 * 1000000};
    return given;
}

static bool direct_broken(const bank_answered_requests *answered, const char *tail) {
    rqb_direct given = plain(tail);
    return direct_says(answered, &given, not_available);
}

static void t_a_tool_the_ask_never_gives_is_not_available(ctest_t *test) {
    CHECK(test, rqb_story_two());
    for (uint16_t tool = 0; tool <= CALL_TOOL_MAX; tool++) {
        bank_answered_requests answered = rqb_list("open", 0, 0);
        if (tool >= VIEW_REQUESTS_TOOL_REQUEST_PAYMENT && tool <= VIEW_REQUESTS_TOOL_CANCEL) continue;
        answered.call.ticket.tool = tool;
        CHECK(test, direct_broken(&answered, ""));
    }
}

static void t_a_tool_the_ask_never_gives_still_answers_a_text(ctest_t *test) {
    bank_answered_requests answered = rqb_answered(VIEW_REQUESTS_TOOL_CANCEL + 1u, BANK_OUTCOME_BAD_ARGUMENTS);
    CHECK(test, rqb_open());
    answered.text_bytes = 1;
    CHECK(test, rqb_broken_reply(&answered, "x", false));
    answered.call.ticket.tool = VIEW_REQUESTS_TOOL_REQUEST_PAYMENT - 1u;
    CHECK(test, rqb_broken_reply(&answered, "x", false));
}

static void t_an_outcome_nobody_sends_is_not_available(ctest_t *test) {
    bank_answered_requests answered = rqb_list("open", 0, 0);
    CHECK(test, rqb_story_two());
    for (uint8_t outcome = 0; outcome <= 9; outcome++) {
        if (outcome >= BANK_OUTCOME_READ && outcome <= BANK_OUTCOME_BROKEN) continue;
        answered.outcome = outcome;
        CHECK(test, direct_broken(&answered, ""));
    }
}

static void t_a_list_never_finishes_or_refuses(ctest_t *test) {
    bank_answered_requests list_done = rqb_done(VIEW_REQUESTS_TOOL_LIST, 1);
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_broken_reply(&list_done, "", false));
}

static void t_a_list_refusal_is_not_available(ctest_t *test) {
    bank_answered_requests refused = rqb_refused(VIEW_REQUESTS_TOOL_LIST, BANK_REFUSAL_REQUEST_PAID);
    CHECK(test, rqb_story_two());
    refused.request = 1;
    CHECK(test, rqb_broken_reply(&refused, "", false));
}

static void t_a_read_of_a_change_tool_is_not_available(ctest_t *test) {
    bank_answered_requests read = rqb_list("open", 0, 0);
    CHECK(test, rqb_story_two());
    read.call.ticket.tool = VIEW_REQUESTS_TOOL_REQUEST_PAYMENT;
    CHECK(test, rqb_broken_reply(&read, "", false));
    read.call.ticket.tool = VIEW_REQUESTS_TOOL_MARK_PAID;
    CHECK(test, rqb_broken_reply(&read, "", false));
}

static void t_a_text_outcome_without_a_text_is_not_available(ctest_t *test) {
    bank_answered_requests bad = rqb_answered(VIEW_REQUESTS_TOOL_LIST, BANK_OUTCOME_BAD_ARGUMENTS);
    bank_answered_requests broken = rqb_answered(VIEW_REQUESTS_TOOL_CANCEL, BANK_OUTCOME_BROKEN);
    CHECK(test, rqb_open());
    CHECK(test, rqb_broken_reply(&bad, "", false));
    CHECK(test, rqb_broken_reply(&broken, "", false));
    broken.refusal = BANK_REFUSAL_REQUEST_PAID;
    CHECK(test, rqb_broken_reply(&broken, "", false));
}

static void t_a_read_with_a_text_is_not_available(ctest_t *test) {
    bank_answered_requests answered = rqb_list("open", 0, 0);
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_broken_reply(&answered, "x", false));
}

static void t_a_text_not_as_long_as_its_length_is_not_available(ctest_t *test) {
    bank_answered_requests answered = rqb_answered(VIEW_REQUESTS_TOOL_LIST, BANK_OUTCOME_BAD_ARGUMENTS);
    rqb_direct given = plain("abc");
    CHECK(test, rqb_open());
    answered.text_bytes = 5;
    CHECK(test, direct_says(&answered, &given, not_available));
    answered.text_bytes = 3;
    CHECK(test, direct_says(&answered, &given, "abc\n"));
}

static void t_a_missing_book_or_scratch_is_not_available(ctest_t *test) {
    bank_answered_requests answered = rqb_list("open", 0, 0);
    rqb_direct given = plain("");
    CHECK(test, rqb_story_two());
    CHECK(test, !direct_says(&answered, &given, not_available));
    given.without_scratch = true;
    CHECK(test, direct_says(&answered, &given, not_available));
    given = plain("");
    given.without_bank = true;
    CHECK(test, direct_says(&answered, &given, not_available));
    given = plain("");
    given.without_invoices = true;
    CHECK(test, direct_says(&answered, &given, not_available));
    given = plain("");
    given.without_venue = true;
    CHECK(test, direct_says(&answered, &given, not_available));
    given = plain("");
    given.without_wallet = true;
    CHECK(test, direct_says(&answered, &given, not_available));
    given = plain("");
    given.without_reasons = true;
    CHECK(test, direct_says(&answered, &given, not_available));
}

static void t_a_missing_book_stops_a_done_and_a_refused_answer(ctest_t *test) {
    bank_answered_requests done = rqb_done(VIEW_REQUESTS_TOOL_CANCEL, 1);
    bank_answered_requests refused = rqb_refused(VIEW_REQUESTS_TOOL_CANCEL, BANK_REFUSAL_REQUEST_CANCELLED);
    rqb_direct given = plain("");
    CHECK(test, rqb_story_two());
    refused.request = 1;
    given.without_venue = true;
    CHECK(test, direct_says(&done, &given, not_available));
    CHECK(test, direct_says(&refused, &given, not_available));
}

static void t_a_list_query_the_ask_never_gives_is_not_available(ctest_t *test) {
    bank_answered_requests query = rqb_list("open", 0, 0);
    CHECK(test, rqb_story_two());
    query.status = 4;
    CHECK(test, direct_broken(&query, ""));
    query = rqb_list("open", 0, 0);
    query.request = BANK_REQUESTS_MAX + 1u;
    CHECK(test, direct_broken(&query, ""));
    query = rqb_list("open", 3, 0);
    CHECK(test, direct_broken(&query, ""));
    query = rqb_list("open", 0, 0);
    query.offset = BANK_REQUESTS_MAX + 1u;
    CHECK(test, direct_broken(&query, ""));
}

static bank_answered_requests request_base(void) {
    bank_answered_requests base = rqb_done(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, 1);
    base.amount_cents = 100;
    base.due_day = rqb_day("2026-12-05");
    base.iban_len = (uint8_t)strlen(rqb_ice_iban);
    memcpy(base.iban, rqb_ice_iban, base.iban_len);
    return base;
}

static void t_a_request_answer_with_good_fields_is_read(ctest_t *test) {
    bank_answered_requests base = request_base();
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_says(&base, "x", "Requested payment 1; not paid yet. Pay it in the Viva app:\n"
                                    "  Beneficiary: Ice supplier (saved as Example Ice Ltd), IBAN BG95EXMP12341012345678\n"
                                    "  Amount: 1.00 EUR\n  Reason: x\nDue 2026-12-05.\n"
                                    "When it is paid, call mark_payment_paid with request_id 1.\n"));
    CHECK(test, rqb_broken_reply(&base, "", false));
}

static void t_a_request_answer_with_a_bad_number_is_not_available(ctest_t *test) {
    bank_answered_requests answered = request_base();
    CHECK(test, rqb_story_two());
    answered.request = 0;
    CHECK(test, rqb_broken_reply(&answered, "x", false));
    answered = request_base();
    answered.amount_cents = 0;
    CHECK(test, rqb_broken_reply(&answered, "x", false));
    answered.amount_cents = BANK_REQUEST_MAX_CENTS + 1;
    CHECK(test, direct_broken(&answered, "x"));
    answered = request_base();
    answered.due_day = BANK_DAY_MIN - 1;
    CHECK(test, direct_broken(&answered, "x"));
}

static void t_a_request_answer_with_a_bad_iban_or_list_is_not_available(ctest_t *test) {
    bank_answered_requests answered = request_base();
    CHECK(test, rqb_story_two());
    answered.iban_len = BANK_IBAN_MIN - 1u;
    CHECK(test, direct_broken(&answered, "x"));
    answered.iban_len = BANK_IBAN_MAX + 1u;
    CHECK(test, direct_broken(&answered, "x"));
    answered = request_base();
    answered.invoice_count = BANK_INVOICES_MAX + 1u;
    CHECK(test, direct_broken(&answered, "x"));
}

static void t_a_close_answer_the_handler_never_gives_is_not_available(ctest_t *test) {
    bank_answered_requests close = rqb_done(VIEW_REQUESTS_TOOL_MARK_PAID, 3);
    CHECK(test, rqb_story_two());
    CHECK(test, direct_broken(&close, ""));
    close = rqb_done(VIEW_REQUESTS_TOOL_CANCEL, 2049);
    CHECK(test, direct_broken(&close, ""));
    close = rqb_done(VIEW_REQUESTS_TOOL_MARK_PAID, 1);
    close.paid_day = BANK_DAY_MIN - 1;
    CHECK(test, direct_broken(&close, ""));
    close.paid_day = BANK_DAY_MIN;
    CHECK(test, !direct_broken(&close, ""));
    close.paid_day = BANK_DAY_MIN;
    close.text_bytes = 1;
    CHECK(test, direct_broken(&close, "x"));
}

static void t_a_refusal_the_ask_never_gives_is_not_available(ctest_t *test) {
    bank_answered_requests refusal = rqb_refused(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, BANK_REFUSAL_REQUEST_PAID);
    CHECK(test, rqb_story_two());
    refusal.request = 1;
    CHECK(test, direct_broken(&refusal, ""));
    refusal = rqb_refused(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, BANK_REFUSAL_NONE);
    CHECK(test, direct_broken(&refusal, ""));
    refusal.module_reason = BANK_PAYREQ_REJECT_MAX + 1u;
    CHECK(test, direct_broken(&refusal, ""));
    refusal = rqb_refused(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, BANK_REFUSAL_INVOICE_OTHER_IBAN);
    CHECK(test, direct_broken(&refusal, ""));
}

static void t_a_close_refusal_the_ask_never_gives_is_not_available(ctest_t *test) {
    bank_answered_requests refusal = rqb_refused(VIEW_REQUESTS_TOOL_CANCEL, BANK_REFUSAL_LIST_FULL);
    CHECK(test, rqb_story_two());
    CHECK(test, direct_broken(&refusal, ""));
    refusal.refusal = BANK_REFUSAL_REQUEST_PAID;
    CHECK(test, direct_broken(&refusal, ""));
    refusal.request = 1;
    refusal.paid_day = 5;
    CHECK(test, direct_broken(&refusal, ""));
}

CTEST_SUITE("view_requests_broken",
            {"a_tool_the_ask_never_gives_is_not_available", t_a_tool_the_ask_never_gives_is_not_available},
            {"a_tool_the_ask_never_gives_still_answers_a_text", t_a_tool_the_ask_never_gives_still_answers_a_text},
            {"an_outcome_nobody_sends_is_not_available", t_an_outcome_nobody_sends_is_not_available},
            {"a_list_never_finishes_or_refuses", t_a_list_never_finishes_or_refuses},
            {"a_list_refusal_is_not_available", t_a_list_refusal_is_not_available},
            {"a_read_of_a_change_tool_is_not_available", t_a_read_of_a_change_tool_is_not_available},
            {"a_text_outcome_without_a_text_is_not_available", t_a_text_outcome_without_a_text_is_not_available},
            {"a_read_with_a_text_is_not_available", t_a_read_with_a_text_is_not_available},
            {"a_text_not_as_long_as_its_length_is_not_available", t_a_text_not_as_long_as_its_length_is_not_available},
            {"a_missing_book_or_scratch_is_not_available", t_a_missing_book_or_scratch_is_not_available},
            {"a_missing_book_stops_a_done_and_a_refused_answer", t_a_missing_book_stops_a_done_and_a_refused_answer},
            {"a_list_query_the_ask_never_gives_is_not_available", t_a_list_query_the_ask_never_gives_is_not_available},
            {"a_request_answer_with_good_fields_is_read", t_a_request_answer_with_good_fields_is_read},
            {"a_request_answer_with_a_bad_number_is_not_available", t_a_request_answer_with_a_bad_number_is_not_available},
            {"a_request_answer_with_a_bad_iban_or_list_is_not_available",
             t_a_request_answer_with_a_bad_iban_or_list_is_not_available},
            {"a_close_answer_the_handler_never_gives_is_not_available",
             t_a_close_answer_the_handler_never_gives_is_not_available},
            {"a_refusal_the_ask_never_gives_is_not_available", t_a_refusal_the_ask_never_gives_is_not_available},
            {"a_close_refusal_the_ask_never_gives_is_not_available",
             t_a_close_refusal_the_ask_never_gives_is_not_available})

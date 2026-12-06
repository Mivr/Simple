#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/bank_ask/bank_ask.h"
#include "systems/money/bank/view_requests/tests/view_requests_bench.h"

static bool one_reply_for(uint16_t tool, uint8_t outcome) {
    bank_answered_requests answered = rqb_list("open", 0, 0);
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    answered.call.ticket.tool = tool;
    answered.outcome = outcome;
    if (rqb_deliver(&answered, "x", true) != EVTEST_OK) return false;
    if (evtest_output_count(&rqb_kit()->bench) != 1u) return false;
    if (!evtest_output(&rqb_kit()->bench, 0, &head, &payload) || head.kind != BANK_CALL_REPLY) return false;
    memcpy(&fixed, payload, sizeof fixed);
    return fixed.conn == 0x2233445566778899u && fixed.overflow == 0u && fixed.bytes == head.len - CALL_REPLY_BYTES;
}

static void t_every_answer_gets_one_reply_for_its_conn(ctest_t *test) {
    CHECK(test, rqb_open());
    for (uint16_t tool = 0; tool <= BANK_TOOLS; tool++) {
        for (uint8_t outcome = BANK_OUTCOME_READ; outcome <= BANK_OUTCOME_BROKEN; outcome++) {
            CHECK(test, one_reply_for(tool, outcome));
        }
    }
}

static void t_the_module_reads_five_selectors_and_emits_one_kind(ctest_t *test) {
    CHECK_EQ_U64(test, view_requests_module.read_count, 5u);
    CHECK_EQ_U64(test, view_requests_module.handler_count, 1u);
    CHECK_EQ_U64(test, view_requests_module.handlers[0].kind, BANK_ANSWERED_REQUESTS);
    CHECK_EQ_U64(test, view_requests_module.handlers[0].emit_count, 1u);
    CHECK_EQ_U64(test, view_requests_module.handlers[0].emits[0].kind, BANK_CALL_REPLY);
    CHECK_EQ_U64(test, view_requests_module.handlers[0].emits[0].most, 1u);
    CHECK_EQ_U64(test, view_requests_module.state_bytes, 0u);
    CHECK_EQ_U64(test, view_requests_module.scratch_bytes, sizeof(view_requests_scratch));
    CHECK_EQ_U64(test, view_requests_module.selector_count, 0u);
}

static void t_the_reads_are_the_books_in_order(ctest_t *test) {
    CHECK_EQ_STR(test, view_requests_module.reads[0].selector, "money.bank");
    CHECK_EQ_STR(test, view_requests_module.reads[1].selector, "money.invoices");
    CHECK_EQ_STR(test, view_requests_module.reads[2].selector, "money.venue");
    CHECK_EQ_STR(test, view_requests_module.reads[3].selector, "bank.wallet");
    CHECK_EQ_STR(test, view_requests_module.reads[4].selector, "bank.payreq_reasons");
    CHECK_EQ_U64(test, view_requests_module.reads[4].bytes, sizeof(payreq_reasons));
}

static void t_the_tools_are_the_tools_of_the_ask(ctest_t *test) {
    CHECK_EQ_U64(test, VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, BANK_ASK_TOOL_REQUEST_PAYMENT);
    CHECK_EQ_U64(test, VIEW_REQUESTS_TOOL_LIST, BANK_ASK_TOOL_LIST_REQUESTS);
    CHECK_EQ_U64(test, VIEW_REQUESTS_TOOL_MARK_PAID, BANK_ASK_TOOL_MARK_PAID);
    CHECK_EQ_U64(test, VIEW_REQUESTS_TOOL_CANCEL, BANK_ASK_TOOL_CANCEL_REQUEST);
    CHECK_EQ_U64(test, VIEW_REQUESTS_UTC_OFFSET_S, BANK_ASK_UTC_OFFSET_S);
    CHECK_EQ_U64(test, VIEW_REQUESTS_PAGE, sizeof(((view_requests_scratch *)0)->page) / sizeof(void *));
    CHECK_EQ_U64(test, MONEY_BANK_LIST_ALL, BANK_LIST_ALL);
    CHECK_EQ_U64(test, MONEY_BANK_REQUESTED, BANK_LIST_OPEN);
    CHECK_EQ_U64(test, MONEY_BANK_PAID, BANK_LIST_PAID);
    CHECK_EQ_U64(test, MONEY_BANK_CANCELLED, BANK_LIST_CANCELLED);
}

static void t_a_replayed_answer_gets_the_same_reply(ctest_t *test) {
    bank_answered_requests answered = rqb_list("all", 0, 0);
    static char first[RQB_TEXT_BYTES];
    bool is_error = true;
    CHECK(test, rqb_story_two());
    strncpy(first, rqb_text(&answered, "", &is_error), sizeof first - 1u);
    first[sizeof first - 1u] = 0;
    CHECK_EQ_STR(test, rqb_text(&answered, "", &is_error), first);
}

CTEST_SUITE("view_requests_reply",
            {"every_answer_gets_one_reply_for_its_conn", t_every_answer_gets_one_reply_for_its_conn},
            {"the_module_reads_five_selectors_and_emits_one_kind", t_the_module_reads_five_selectors_and_emits_one_kind},
            {"the_reads_are_the_books_in_order", t_the_reads_are_the_books_in_order},
            {"the_tools_are_the_tools_of_the_ask", t_the_tools_are_the_tools_of_the_ask},
            {"a_replayed_answer_gets_the_same_reply", t_a_replayed_answer_gets_the_same_reply})

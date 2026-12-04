#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/bank_ask/bank_ask.h"
#include "systems/money/bank/view_card/tests/view_card_bench.h"

static bool one_reply_for(uint16_t tool, uint8_t outcome) {
    bank_answered_card answered = card_night("2026-11-20");
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    answered.call.ticket.tool = tool;
    answered.outcome = outcome;
    if (card_deliver(&answered, "x", true) != EVTEST_OK) return false;
    if (evtest_output_count(&card_kit()->bench) != 1u) return false;
    if (!evtest_output(&card_kit()->bench, 0, &head, &payload) || head.kind != BANK_CALL_REPLY) return false;
    memcpy(&fixed, payload, sizeof fixed);
    return fixed.conn == 0x2233445566778899u && fixed.overflow == 0u && fixed.bytes == head.len - CALL_REPLY_BYTES;
}

static void t_every_answer_gets_one_reply_for_its_conn(ctest_t *test) {
    CHECK(test, card_open());
    for (uint16_t tool = 0; tool <= BANK_TOOLS; tool++) {
        for (uint8_t outcome = BANK_OUTCOME_READ; outcome <= BANK_OUTCOME_BROKEN; outcome++) {
            CHECK(test, one_reply_for(tool, outcome));
        }
    }
}

static void t_the_module_reads_three_selectors_and_emits_one_kind(ctest_t *test) {
    CHECK_EQ_U64(test, view_card_module.read_count, 3u);
    CHECK_EQ_U64(test, view_card_module.handler_count, 1u);
    CHECK_EQ_U64(test, view_card_module.handlers[0].kind, BANK_ANSWERED_CARD);
    CHECK_EQ_U64(test, view_card_module.handlers[0].emit_count, 1u);
    CHECK_EQ_U64(test, view_card_module.handlers[0].emits[0].kind, BANK_CALL_REPLY);
    CHECK_EQ_U64(test, view_card_module.handlers[0].emits[0].most, 1u);
    CHECK_EQ_U64(test, view_card_module.state_bytes, 0u);
    CHECK_EQ_U64(test, view_card_module.scratch_bytes, sizeof(view_card_scratch));
    CHECK_EQ_U64(test, view_card_module.selector_count, 0u);
}

static void t_the_reads_are_the_bank_the_sales_and_the_wallet(ctest_t *test) {
    CHECK_EQ_STR(test, view_card_module.reads[0].selector, "money.bank");
    CHECK_EQ_STR(test, view_card_module.reads[1].selector, "money.sales_shared");
    CHECK_EQ_STR(test, view_card_module.reads[2].selector, "bank.wallet");
    CHECK_EQ_U64(test, view_card_module.reads[0].bytes, sizeof(money_bank_bank));
    CHECK_EQ_U64(test, view_card_module.reads[1].bytes, sizeof(money_sales_shared_sales));
    CHECK_EQ_U64(test, view_card_module.reads[2].bytes, sizeof(wallet_book));
}

static void t_the_tools_are_the_tools_of_the_ask(ctest_t *test) {
    CHECK_EQ_U64(test, VIEW_CARD_TOOL_CARD_INCOME, BANK_ASK_TOOL_CARD_INCOME);
    CHECK_EQ_U64(test, VIEW_CARD_TOOL_WALLET, BANK_ASK_TOOL_WALLET);
    CHECK_EQ_U64(test, VIEW_CARD_UTC_OFFSET_S, BANK_ASK_UTC_OFFSET_S);
    CHECK_EQ_U64(test, VIEW_CARD_RANGE_NIGHTS, BANK_ASK_RANGE_NIGHTS_MAX);
    CHECK_EQ_U64(test, VIEW_CARD_RANGE_NIGHTS, sizeof(((view_card_scratch *)0)->viva_nights) / sizeof(void *));
}

static void t_a_replayed_answer_gets_the_same_reply(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-29");
    static char first[CARD_TEXT_BYTES];
    bool is_error = true;
    CHECK(test, card_story_week());
    strncpy(first, card_text(&answered, &is_error), sizeof first - 1u);
    first[sizeof first - 1u] = 0;
    CHECK_EQ_STR(test, card_text(&answered, &is_error), first);
}

CTEST_SUITE("view_card_reply",
            {"every_answer_gets_one_reply_for_its_conn", t_every_answer_gets_one_reply_for_its_conn},
            {"the_module_reads_three_selectors_and_emits_one_kind", t_the_module_reads_three_selectors_and_emits_one_kind},
            {"the_reads_are_the_bank_the_sales_and_the_wallet", t_the_reads_are_the_bank_the_sales_and_the_wallet},
            {"the_tools_are_the_tools_of_the_ask", t_the_tools_are_the_tools_of_the_ask},
            {"a_replayed_answer_gets_the_same_reply", t_a_replayed_answer_gets_the_same_reply})

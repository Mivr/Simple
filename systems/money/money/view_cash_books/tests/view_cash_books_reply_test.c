#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"

static bool one_reply_for(uint16_t tool, uint8_t outcome) {
    money_answered_cash_books answered = books_range(tool, "2026-12-01", "2026-12-03");
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    answered.outcome = outcome;
    if (books_deliver(&answered, "x", true) != EVTEST_OK) return false;
    if (evtest_output_count(&books_kit()->bench) != 1u) return false;
    if (!evtest_output(&books_kit()->bench, 0, &head, &payload) || head.kind != MONEY_CALL_REPLY) return false;
    memcpy(&fixed, payload, sizeof fixed);
    return fixed.conn == 0x2233445566778899u && fixed.overflow == 0u && fixed.bytes == head.len - CALL_REPLY_BYTES;
}

static void t_every_answer_gets_one_reply_for_its_conn(ctest_t *test) {
    CHECK(test, books_open());
    for (uint16_t tool = 0; tool <= MONEY_TOOLS; tool++) {
        for (uint8_t outcome = 0; outcome <= MONEY_BOOKS_BROKEN + 1u; outcome++) {
            CHECK(test, one_reply_for(tool, outcome));
        }
    }
}

static void t_a_read_of_an_empty_ledger_is_not_an_error(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2026-12-01", "2026-12-03");
    bool is_error = true;
    CHECK(test, books_open());
    CHECK_EQ_STR(test, books_text(&answered, &is_error), "No counts from 2026-12-01 to 2026-12-03.\n");
    CHECK(test, !is_error);
}

static void t_the_module_reads_three_selectors_and_emits_one_kind(ctest_t *test) {
    CHECK_EQ_U64(test, view_cash_books_module.read_count, 3u);
    CHECK_EQ_U64(test, view_cash_books_module.handler_count, 1u);
    CHECK_EQ_U64(test, view_cash_books_module.handlers[0].kind, MONEY_ANSWERED_CASH_BOOKS);
    CHECK_EQ_U64(test, view_cash_books_module.handlers[0].emit_count, 1u);
    CHECK_EQ_U64(test, view_cash_books_module.handlers[0].emits[0].kind, MONEY_CALL_REPLY);
    CHECK_EQ_U64(test, view_cash_books_module.handlers[0].emits[0].most, 1u);
    CHECK_EQ_U64(test, view_cash_books_module.state_bytes, 0u);
    CHECK_EQ_U64(test, view_cash_books_module.scratch_bytes, sizeof(view_cash_books_scratch));
    CHECK_EQ_U64(test, view_cash_books_module.selector_count, 0u);
}

static void t_the_reads_are_the_ledger_the_sales_and_the_people(ctest_t *test) {
    CHECK_EQ_STR(test, view_cash_books_module.reads[0].selector, "money.ledger_shared");
    CHECK_EQ_STR(test, view_cash_books_module.reads[1].selector, "money.sales_shared");
    CHECK_EQ_STR(test, view_cash_books_module.reads[2].selector, "money.venue");
    CHECK_EQ_U64(test, view_cash_books_module.reads[0].bytes, sizeof(money_ledger_shared_ledger));
    CHECK_EQ_U64(test, view_cash_books_module.reads[1].bytes, sizeof(money_sales_shared_sales));
    CHECK_EQ_U64(test, view_cash_books_module.reads[2].bytes, sizeof(money_venue_venue));
}

CTEST_SUITE("view_cash_books_reply",
            {"every_answer_gets_one_reply_for_its_conn", t_every_answer_gets_one_reply_for_its_conn},
            {"a_read_of_an_empty_ledger_is_not_an_error", t_a_read_of_an_empty_ledger_is_not_an_error},
            {"the_module_reads_three_selectors_and_emits_one_kind", t_the_module_reads_three_selectors_and_emits_one_kind},
            {"the_reads_are_the_ledger_the_sales_and_the_people", t_the_reads_are_the_ledger_the_sales_and_the_people})

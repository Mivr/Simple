#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_cash/tests/ask_cash_bench.h"

enum { FIRST = MONEY_TOOL_LIST_CASH_LEDGER, LAST = MONEY_TOOL_BOOK_TILL_CASH, LIST = MONEY_TOOL_LIST_CASH_LEDGER };

static const char internal_failure[] = "the cash ledger is not available.";
static cash_bench_book book;

static bool direct_broken(const cash_bench_book *seen, const call_request *call) {
    uint32_t length = (uint32_t)strlen(internal_failure);
    bool writes = call->ticket.tool >= ASK_CASH_FIRST_WRITE;
    uint8_t outcome = writes ? MONEY_WRITE_BROKEN : MONEY_BOOKS_BROKEN;
    size_t outcome_at = writes ? offsetof(money_answered_cash_write, outcome) : offsetof(money_answered_cash_books, outcome);
    uint16_t kind = writes ? MONEY_ANSWERED_CASH_WRITE : MONEY_ANSWERED_CASH_BOOKS;
    if (seen->commits != 1u || seen->reserved_kind != kind || seen->reserved_bytes != MONEY_ANSWERED_BOOKS_BYTES + length) {
        return false;
    }
    if (memcmp(seen->bytes, call, sizeof *call) != 0 || seen->bytes[outcome_at] != outcome) return false;
    return memcmp(seen->bytes + MONEY_ANSWERED_BOOKS_BYTES, internal_failure, length) == 0;
}

static void run_directly(const call_request *call, const char *arguments, uint8_t reads, uint32_t scratch_bytes) {
    cash_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                              .scratch_bytes = scratch_bytes, .reads = reads, .time_us = cash_bench_now_us()};
    cash_bench_direct(&scene, call, &book);
}

static bool broken_directly(uint16_t tool, const char *arguments, uint8_t reads, uint32_t scratch_bytes) {
    call_request call = cash_bench_call(tool, (uint32_t)strlen(arguments));
    run_directly(&call, arguments, reads, scratch_bytes);
    return direct_broken(&book, &call);
}

static bool dropped_directly(const call_request *call) {
    run_directly(call, "{}", CASH_BENCH_READS, sizeof(ask_cash_scratch));
    return book.reserves == 0u;
}

static void t_a_view_without_the_ledger_or_the_sales_is_unavailable(ctest_t *test) {
    CHECK(test, cash_bench_start());
    for (uint16_t tool = FIRST; tool <= LAST; tool++) {
        CHECK(test, broken_directly(tool, "{}", 0, sizeof(ask_cash_scratch)));
        CHECK(test, broken_directly(tool, "{\"date\":\"2026-12-04\"}", 1, sizeof(ask_cash_scratch)));
        CHECK(test, !broken_directly(tool, "{\"date\":\"2026-12-04\"}", CASH_BENCH_READS, sizeof(ask_cash_scratch)));
    }
}

static void t_no_scratch_or_a_small_one_is_broken(ctest_t *test) {
    CHECK(test, cash_bench_start());
    CHECK(test, broken_directly(LIST, "{}", CASH_BENCH_READS, 0));
    CHECK(test, broken_directly(LIST, "{}", CASH_BENCH_READS, sizeof(ask_cash_scratch) - 1u));
    CHECK(test, broken_directly(LAST, "{}", CASH_BENCH_READS, sizeof(ask_cash_scratch) - 1u));
    CHECK(test, !broken_directly(LIST, "{}", CASH_BENCH_READS, sizeof(ask_cash_scratch)));
}

static void t_a_tail_unlike_its_length_is_broken(ctest_t *test) {
    call_request call = cash_bench_call(LIST, 3);
    CHECK(test, cash_bench_start());
    run_directly(&call, "{}", CASH_BENCH_READS, sizeof(ask_cash_scratch));
    CHECK(test, direct_broken(&book, &call));
    call = cash_bench_call(LAST, 1);
    run_directly(&call, "{}", CASH_BENCH_READS, sizeof(ask_cash_scratch));
    CHECK(test, direct_broken(&book, &call));
}

static void t_invalid_json_and_duplicate_keys_are_broken(ctest_t *test) {
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_broken(LIST, "{"));
    CHECK(test, cash_bench_broken(LIST, ""));
    CHECK(test, cash_bench_broken(MONEY_TOOL_ADD_CASH_ENTRY, "{\"amount\":1,\"amount\":2}"));
    CHECK(test, cash_bench_broken(MONEY_TOOL_GET_CASH_BALANCE, "{\"\xff\":1}"));
    CHECK(test, cash_bench_broken(MONEY_TOOL_RECORD_CASH_COUNT, "null"));
}

static void t_tools_outside_the_cash_tools_get_no_answer(ctest_t *test) {
    static const uint16_t others[] = {MONEY_TOOL_GET_NIGHT_INCOME, MONEY_TOOL_LIST_INCOME,
                                      MONEY_TOOL_SET_NIGHT_FORECAST, MONEY_TOOLS, CALL_TOOL_MAX};
    CHECK(test, cash_bench_start());
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK_EQ_I64(test, cash_bench_ask(others[index], "{}"), EVTEST_OK);
        CHECK_EQ_U64(test, cash_bench_outputs(), 0);
    }
}

static void t_a_ticket_outside_its_ranges_is_dropped(ctest_t *test) {
    call_request call = cash_bench_call(LIST, 2);
    CHECK(test, cash_bench_start());
    call.ticket.tool = CALL_TOOL_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = cash_bench_call(LIST, 2);
    call.ticket.caller = 0;
    CHECK(test, dropped_directly(&call));
    call.ticket.caller = CALL_CALLER_LOGGED + 1u;
    CHECK(test, dropped_directly(&call));
    call.ticket.caller = CALL_CALLER_LOGGED;
    CHECK(test, !dropped_directly(&call));
    call.ticket.reserved = 1;
    CHECK(test, dropped_directly(&call));
}

static void t_an_address_outside_its_ranges_is_dropped(ctest_t *test) {
    call_request call = cash_bench_call(LIST, 2);
    CHECK(test, cash_bench_start());
    call.address.system = 0;
    CHECK(test, dropped_directly(&call));
    call.address.system = CALL_SYSTEM_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = cash_bench_call(LIST, 2);
    call.address.slot = CALL_SLOT_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call.address.slot = 0;
    CHECK(test, dropped_directly(&call));
    call = cash_bench_call(LIST, CALL_ARGS_MAX + 1u);
    CHECK(test, dropped_directly(&call));
}

static void t_a_stored_call_is_answered_with_its_prefix(ctest_t *test) {
    call_request call = cash_bench_call(LIST, 2);
    uint16_t kind = 0;
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    call.ticket.caller = CALL_CALLER_READER;
    call.address.system = CALL_SYSTEM_MAX;
    CHECK(test, cash_bench_start());
    CHECK_EQ_I64(test, cash_bench_send(&call, "{}", 2, true), EVTEST_OK);
    CHECK_EQ_U64(test, cash_bench_outputs(), 1);
    CHECK(test, cash_bench_output(0, &kind, &payload, &bytes));
    CHECK(test, kind == MONEY_ANSWERED_CASH_BOOKS && bytes == MONEY_ANSWERED_BOOKS_BYTES);
    CHECK(test, payload != NULL && memcmp(payload, &call, sizeof call) == 0);
}

static void t_every_tool_answers_with_one_record(ctest_t *test) {
    static const char *const arguments[ASK_CASH_TOOLS] = {
        "{}", "{}", "{\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-02\"}", "{}",
        "{\"direction\":\"in\",\"amount\":1,\"counterparty\":\"Door\",\"note\":\"x\"}",
        "{\"entry_id\":1,\"reason\":\"x\"}", "{\"total\":1}", "{\"date\":\"2026-12-01\"}"};
    static const uint16_t kinds[ASK_CASH_TOOLS] = {
        MONEY_ANSWERED_CASH_BOOKS, MONEY_ANSWERED_CASH_BOOKS, MONEY_ANSWERED_CASH_BOOKS, MONEY_ANSWERED_CASH_BOOKS,
        MONEY_LEDGER_ADD,          MONEY_LEDGER_VOID,         MONEY_LEDGER_COUNT,        MONEY_ANSWERED_CASH_WRITE};
    cash_bench_entry entry = {.date = "2026-12-01", .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_INCOME,
                              .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .amount_cents = 1};
    uint16_t kind = 0;
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    CHECK(test, cash_bench_start() && cash_bench_add(&entry) == 1u);
    for (uint16_t tool = FIRST; tool <= LAST; tool++) {
        CHECK_EQ_I64(test, cash_bench_ask(tool, arguments[tool - FIRST]), EVTEST_OK);
        CHECK_EQ_U64(test, cash_bench_outputs(), 1);
        CHECK(test, cash_bench_output(0, &kind, &payload, &bytes) && kind == kinds[tool - FIRST]);
    }
}

static bool ends_without_a_break(uint16_t tool, const char *arguments) {
    uint16_t kind = 0;
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    if (cash_bench_ask(tool, arguments) != EVTEST_OK || !cash_bench_output(0, &kind, &payload, &bytes)) return false;
    return bytes > MONEY_ANSWERED_BOOKS_BYTES && payload[bytes - 1u] == '.';
}

static void t_a_text_ends_without_a_line_break(ctest_t *test) {
    CHECK(test, cash_bench_start());
    for (uint16_t tool = FIRST; tool <= LAST; tool++) {
        CHECK(test, ends_without_a_break(tool, "{\"colour\":1}"));
        CHECK(test, ends_without_a_break(tool, "[]"));
    }
    CHECK(test, ends_without_a_break(LAST, "{\"date\":\"2026-12-01\"}"));
}

static void t_a_different_answer_is_noticed(ctest_t *test) {
    money_answered_cash_books answered = {.first_night = CASH_BENCH_NIGHT - 6, .last_night = CASH_BENCH_NIGHT};
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_read_is(LIST, "{}", &answered));
    CHECK(test, !cash_bench_refused(LIST, "{}", "x"));
    answered.last_night++;
    CHECK(test, !cash_bench_read_is(LIST, "{}", &answered));
    CHECK(test, !cash_bench_refused(LIST, "{\"colour\":1}", "unknown argument: colour!\n"));
}

static bool answered_directly(const call_request *call, const char *arguments, const void *fixed, const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    cash_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                              .scratch_bytes = sizeof(ask_cash_scratch), .reads = CASH_BENCH_READS,
                              .time_us = INT64_MIN};
    cash_bench_direct(&scene, call, &book);
    if (book.commits != 1u || book.reserved_bytes != MONEY_ANSWERED_BOOKS_BYTES + length) return false;
    if (memcmp(book.bytes, fixed, MONEY_ANSWERED_BOOKS_BYTES) != 0) return false;
    return length == 0u || memcmp(book.bytes + MONEY_ANSWERED_BOOKS_BYTES, text, length) == 0;
}

static void t_an_unknown_time_counts_as_the_first_second(ctest_t *test) {
    static const char late[] = "date: give a night as YYYY-MM-DD between 2000-01-01 and the current night, 1970-01-01.";
    static const char given[] = "{\"date\":\"2026-12-01\"}";
    money_answered_cash_books listed = {.call = cash_bench_call(LIST, 2), .first_night = MONEY_NIGHT_MIN,
                                        .last_night = MONEY_NIGHT_MIN, .outcome = MONEY_BOOKS_READ};
    money_answered_cash_write refused = {.call = cash_bench_call(LAST, sizeof given - 1u), .text_bytes = sizeof late - 1u,
                                         .outcome = MONEY_WRITE_BAD_ARGUMENTS};
    CHECK(test, cash_bench_start());
    CHECK(test, answered_directly(&listed.call, "{}", &listed, ""));
    CHECK(test, answered_directly(&refused.call, given, &refused, late));
}

CTEST_SUITE("ask_cash_call",
            {"a_view_without_the_ledger_or_the_sales_is_unavailable",
             t_a_view_without_the_ledger_or_the_sales_is_unavailable},
            {"no_scratch_or_a_small_one_is_broken", t_no_scratch_or_a_small_one_is_broken},
            {"a_tail_unlike_its_length_is_broken", t_a_tail_unlike_its_length_is_broken},
            {"invalid_json_and_duplicate_keys_are_broken", t_invalid_json_and_duplicate_keys_are_broken},
            {"tools_outside_the_cash_tools_get_no_answer", t_tools_outside_the_cash_tools_get_no_answer},
            {"a_ticket_outside_its_ranges_is_dropped", t_a_ticket_outside_its_ranges_is_dropped},
            {"an_address_outside_its_ranges_is_dropped", t_an_address_outside_its_ranges_is_dropped},
            {"a_stored_call_is_answered_with_its_prefix", t_a_stored_call_is_answered_with_its_prefix},
            {"every_tool_answers_with_one_record", t_every_tool_answers_with_one_record},
            {"a_text_ends_without_a_line_break", t_a_text_ends_without_a_line_break},
            {"a_different_answer_is_noticed", t_a_different_answer_is_noticed},
            {"an_unknown_time_counts_as_the_first_second", t_an_unknown_time_counts_as_the_first_second})

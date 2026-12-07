#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/bank_ask/tests/bank_ask_bench.h"

enum { CARD = BANK_ASK_TOOL_CARD_INCOME, REQUEST = BANK_ASK_TOOL_REQUEST_PAYMENT, LIST = BANK_ASK_TOOL_LIST_REQUESTS };

static bench_book book;

static const char internal_failure[] = "the bank tools are not available.";

static bool direct_broken(const bench_book *seen, const call_request *call, uint16_t kind) {
    size_t fixed = kind == BANK_ANSWERED_CARD ? sizeof(bank_answered_card) : sizeof(bank_answered_requests);
    call_request echoed;
    if (seen->commits != 1u || seen->reserved_kind != kind) return false;
    if (seen->reserved_bytes != fixed + strlen(internal_failure)) return false;
    memcpy(&echoed, seen->bytes, sizeof echoed);
    if (memcmp(&echoed, call, sizeof *call) != 0) return false;
    size_t outcome = kind == BANK_ANSWERED_CARD ? offsetof(bank_answered_card, outcome)
                                               : offsetof(bank_answered_requests, outcome);
    if (seen->bytes[outcome] != BANK_OUTCOME_BROKEN) return false;
    return memcmp(seen->bytes + fixed, internal_failure, strlen(internal_failure)) == 0;
}

static bool broken_directly(uint16_t tool, const char *arguments, bool without_state, uint32_t scratch_bytes) {
    call_request call = bank_ask_bench_call(tool, (uint32_t)strlen(arguments));
    bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                         .scratch_bytes = scratch_bytes, .time_us = bank_ask_bench_now()};
    uint16_t kind = tool == REQUEST || (tool > REQUEST && tool < BANK_TOOLS) ? BANK_ANSWERED_REQUESTS : BANK_ANSWERED_CARD;
    book.without_state = without_state;
    bank_ask_bench_direct(&scene, &call, &book);
    book.without_state = false;
    return direct_broken(&book, &call, kind);
}

static bool dropped(call_request call) {
    bench_scene scene = {.tail = (const unsigned char *)"{}", .tail_bytes = 2, .scratch_bytes = sizeof(bank_ask_scratch),
                         .time_us = bank_ask_bench_now()};
    book.without_state = false;
    bank_ask_bench_direct(&scene, &call, &book);
    return book.reserves == 0u && book.commits == 0u;
}

static void t_no_scratch_or_a_small_one_is_broken(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    CHECK(test, broken_directly(CARD, "{}", false, 0));
    CHECK(test, broken_directly(REQUEST, "{}", false, sizeof(bank_ask_scratch) - 1u));
    CHECK(test, !broken_directly(LIST, "{}", false, sizeof(bank_ask_scratch)));
}

static void t_a_tail_unlike_its_length_is_broken(ctest_t *test) {
    static const char arguments[] = "{}";
    call_request call = bank_ask_bench_call(LIST, sizeof arguments);
    bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = sizeof arguments - 1u,
                         .scratch_bytes = sizeof(bank_ask_scratch), .time_us = bank_ask_bench_now()};
    CHECK(test, bank_ask_bench_reset());
    bank_ask_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call, BANK_ANSWERED_REQUESTS));
    call = bank_ask_bench_call(LIST, 1);
    bank_ask_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call, BANK_ANSWERED_REQUESTS));
}

static void t_a_tool_past_the_table_is_broken_on_the_card_answer(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    CHECK(test, bank_ask_bench_broken(BANK_TOOLS, "{}"));
    CHECK(test, bank_ask_bench_broken(CALL_TOOL_MAX, "{}"));
    CHECK(test, broken_directly(BANK_TOOLS + 1u, "{}", false, sizeof(bank_ask_scratch)));
}

static void t_arguments_that_are_not_an_object_are_broken(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    CHECK(test, bank_ask_bench_broken(CARD, "[]"));
    CHECK(test, bank_ask_bench_broken(REQUEST, "{\"a\":1,\"a\":2}"));
    CHECK(test, bank_ask_bench_broken(LIST, "{"));
    CHECK(test, bank_ask_bench_broken(LIST, ""));
    CHECK(test, bank_ask_bench_broken(LIST, "null"));
}

static void t_a_ticket_outside_its_ranges_is_dropped(ctest_t *test) {
    call_request call = bank_ask_bench_call(LIST, 2);
    CHECK(test, bank_ask_bench_reset());
    call.ticket.tool = CALL_TOOL_MAX + 1u;
    CHECK(test, dropped(call));
    call = bank_ask_bench_call(LIST, 2);
    call.ticket.caller = 0;
    CHECK(test, dropped(call));
    call.ticket.caller = CALL_CALLER_LOGGED + 1u;
    CHECK(test, dropped(call));
    call.ticket.caller = CALL_CALLER_LOGGED;
    CHECK(test, !dropped(call));
    call.ticket.reserved = 1;
    CHECK(test, dropped(call));
}

static void t_an_address_outside_its_ranges_is_dropped(ctest_t *test) {
    call_request call = bank_ask_bench_call(LIST, 2);
    CHECK(test, bank_ask_bench_reset());
    call.address.system = 0;
    CHECK(test, dropped(call));
    call.address.system = CALL_SYSTEM_MAX + 1u;
    CHECK(test, dropped(call));
    call = bank_ask_bench_call(LIST, 2);
    call.address.slot = 0;
    CHECK(test, dropped(call));
    call.address.slot = CALL_SLOT_MAX + 1u;
    CHECK(test, dropped(call));
}

static void t_arguments_longer_than_the_limit_are_dropped(ctest_t *test) {
    call_request call = bank_ask_bench_call(LIST, CALL_ARGS_MAX + 1u);
    CHECK(test, bank_ask_bench_reset());
    CHECK(test, dropped(call));
    call.args_bytes = CALL_ARGS_MAX;
    CHECK(test, !dropped(call));
}

static void t_every_answer_starts_with_the_call(ctest_t *test) {
    call_request call = bank_ask_bench_call(LIST, 2);
    ev_head head;
    const unsigned char *payload = NULL;
    call.ticket.caller = CALL_CALLER_LOGGED;
    call.ticket.person = 0;
    call.address.system = CALL_SYSTEM_MAX;
    call.address.slot = CALL_SLOT_MAX;
    CHECK(test, bank_ask_bench_reset());
    CHECK_EQ_U64(test, bank_ask_bench_send(&call, "{}", 2), EVTEST_OK);
    CHECK_EQ_U64(test, bank_ask_bench_outputs(), 1);
    CHECK(test, evtest_output(&bank_ask_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, BANK_ANSWERED_REQUESTS);
    CHECK(test, payload != NULL && memcmp(payload, &call, sizeof call) == 0);
}

static const char request_call[] =
    "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\",\"due_date\":\"2026-12-01\"}";

static void t_one_record_per_call(ctest_t *test) {
    static const char *const calls[BANK_TOOLS] = {"{}", "{}", request_call, "{}", "{\"request_id\":1}",
                                                  "{\"request_id\":1}"};
    static const uint16_t kinds[BANK_TOOLS] = {BANK_ANSWERED_CARD, BANK_ANSWERED_CARD, BANK_PAYREQ_REQUEST,
                                               BANK_ANSWERED_REQUESTS, BANK_PAYREQ_MARK_PAID, BANK_PAYREQ_CANCEL};
    CHECK(test, bank_ask_bench_reset());
    bank_ask_bench_request(1, MONEY_BANK_REQUESTED, 0);
    CHECK(test, bank_ask_bench_preset());
    for (uint16_t tool = 0; tool < BANK_TOOLS; tool++) {
        CHECK_EQ_U64(test, bank_ask_bench_ask(tool, calls[tool]), EVTEST_OK);
        CHECK_EQ_U64(test, bank_ask_bench_outputs(), 1);
        CHECK_EQ_U64(test, bank_ask_bench_output_kind(0), kinds[tool]);
    }
}

static void t_the_module_reads_its_four_books_and_holds_no_state(ctest_t *test) {
    CHECK_EQ_STR(test, bank_ask_module.name, "bank.ask");
    CHECK_EQ_U64(test, bank_ask_module.state_bytes, 0);
    CHECK_EQ_U64(test, bank_ask_module.scratch_bytes, sizeof(bank_ask_scratch));
    CHECK_EQ_U64(test, bank_ask_module.read_count, 4);
    CHECK_EQ_STR(test, bank_ask_module.reads[0].selector, "money.bank");
    CHECK_EQ_STR(test, bank_ask_module.reads[1].selector, "money.invoices");
    CHECK_EQ_STR(test, bank_ask_module.reads[2].selector, "money.ledger_shared");
    CHECK_EQ_STR(test, bank_ask_module.reads[3].selector, "bank.wallet");
    CHECK_EQ_U64(test, bank_ask_module.handler_count, 1);
    CHECK_EQ_U64(test, bank_ask_module.handlers[0].kind, BANK_CALL_ASKED);
    CHECK_EQ_U64(test, bank_ask_module.handlers[0].emit_count, 5);
    for (uint16_t emit = 0; emit < bank_ask_module.handlers[0].emit_count; emit++) {
        CHECK_EQ_U64(test, bank_ask_module.handlers[0].emits[emit].most, 1);
    }
}

CTEST_SUITE("bank_ask_call", {"no_scratch_or_a_small_one_is_broken", t_no_scratch_or_a_small_one_is_broken},
            {"a_tail_unlike_its_length_is_broken", t_a_tail_unlike_its_length_is_broken},
            {"a_tool_past_the_table_is_broken_on_the_card_answer", t_a_tool_past_the_table_is_broken_on_the_card_answer},
            {"arguments_that_are_not_an_object_are_broken", t_arguments_that_are_not_an_object_are_broken},
            {"a_ticket_outside_its_ranges_is_dropped", t_a_ticket_outside_its_ranges_is_dropped},
            {"an_address_outside_its_ranges_is_dropped", t_an_address_outside_its_ranges_is_dropped},
            {"arguments_longer_than_the_limit_are_dropped", t_arguments_longer_than_the_limit_are_dropped},
            {"every_answer_starts_with_the_call", t_every_answer_starts_with_the_call},
            {"one_record_per_call", t_one_record_per_call},
            {"the_module_reads_its_four_books_and_holds_no_state", t_the_module_reads_its_four_books_and_holds_no_state})

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices_ask/tests/invoices_ask_bench.h"

static const char internal_failure[] = "the invoice list is not available.";
static ask_bench_book book;

static void run_directly(const call_request *call, const char *arguments, uint8_t reads, uint32_t scratch_bytes) {
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = scratch_bytes, .reads = reads};
    invoices_ask_bench_direct(&scene, call, &book);
}

static bool closed_directly(const call_request *call, uint8_t outcome, const char *text) {
    bool listing = call->ticket.tool >= INVOICES_ASK_FIRST_LIST;
    uint32_t fixed = listing ? sizeof(invoices_answered_list) : sizeof(invoices_answered_files);
    size_t outcome_at = listing ? offsetof(invoices_answered_list, outcome) : offsetof(invoices_answered_files, outcome);
    uint32_t length = (uint32_t)strlen(text);
    if (book.commits != 1u || book.reserved_bytes != fixed + length) return false;
    if (book.reserved_kind != (listing ? INVOICES_ANSWERED_LIST : INVOICES_ANSWERED_FILES)) return false;
    if (memcmp(book.bytes, call, sizeof *call) != 0 || book.bytes[outcome_at] != outcome) return false;
    return memcmp(book.bytes + fixed, text, length) == 0;
}

static bool broken_directly(uint16_t tool, const char *arguments, uint8_t reads, uint32_t scratch_bytes) {
    call_request call = invoices_ask_bench_call(tool, (uint32_t)strlen(arguments));
    run_directly(&call, arguments, reads, scratch_bytes);
    return closed_directly(&call, INVOICES_OUTCOME_BROKEN, internal_failure);
}

static bool refused_directly(uint16_t tool, const char *arguments, uint8_t reads, const char *text) {
    call_request call = invoices_ask_bench_call(tool, (uint32_t)strlen(arguments));
    run_directly(&call, arguments, reads, sizeof(invoices_ask_scratch));
    return closed_directly(&call, INVOICES_OUTCOME_BAD_ARGUMENTS, text);
}

static bool dropped_directly(const call_request *call) {
    run_directly(call, "{}", ASK_BENCH_READS, sizeof(invoices_ask_scratch));
    return book.reserves == 0u;
}

static bool opened(void) {
    if (!ask_bench_start()) return false;
    ask_bench_invoices_held(1);
    ask_bench_entries_held(1);
    return true;
}

static void t_unbound_tools_answer_not_available_after_the_argument_checks(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, broken_directly(INVOICES_ASK_LIST, "{}", 0, sizeof(invoices_ask_scratch)));
    CHECK(test, refused_directly(INVOICES_ASK_LIST, "{\"status\":\"x\"}", 0, "status: give unpaid, paid, all or problems."));
    CHECK(test, broken_directly(INVOICES_ASK_GET, "{\"invoice_id\":5}", 0, sizeof(invoices_ask_scratch)));
    CHECK(test, broken_directly(INVOICES_ASK_MARK, "{\"invoice_id\":5,\"reason\":\"r\"}", 0, sizeof(invoices_ask_scratch)));
    CHECK(test, broken_directly(INVOICES_ASK_LINK, "{\"invoice_id\":5,\"cash_entry_id\":9}", 1, sizeof(invoices_ask_scratch)));
    CHECK(test, broken_directly(INVOICES_ASK_LIST_FILES, "{}", 0, sizeof(invoices_ask_scratch)));
    CHECK(test, refused_directly(INVOICES_ASK_GET, "{\"invoice_id\":5}", ASK_BENCH_READS, "invoice_id: no invoice 5."));
}

static void t_no_scratch_or_a_small_one_is_broken(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, broken_directly(INVOICES_ASK_LIST, "{}", ASK_BENCH_READS, 0));
    CHECK(test, broken_directly(INVOICES_ASK_LIST, "{}", ASK_BENCH_READS, sizeof(invoices_ask_scratch) - 1u));
    CHECK(test, broken_directly(INVOICES_ASK_LIST_FILES, "{}", ASK_BENCH_READS, sizeof(invoices_ask_scratch) - 1u));
    CHECK(test, !broken_directly(INVOICES_ASK_LIST, "{}", ASK_BENCH_READS, sizeof(invoices_ask_scratch)));
}

static void t_a_tail_unlike_its_length_is_broken(ctest_t *test) {
    call_request call = invoices_ask_bench_call(INVOICES_ASK_LIST, 3);
    CHECK(test, opened());
    run_directly(&call, "{}", ASK_BENCH_READS, sizeof(invoices_ask_scratch));
    CHECK(test, closed_directly(&call, INVOICES_OUTCOME_BROKEN, internal_failure));
    call = invoices_ask_bench_call(INVOICES_ASK_SUBMIT_FILE, 1);
    run_directly(&call, "{}", ASK_BENCH_READS, sizeof(invoices_ask_scratch));
    CHECK(test, closed_directly(&call, INVOICES_OUTCOME_BROKEN, internal_failure));
}

static void t_invalid_json_and_duplicate_keys_are_broken(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, invoices_ask_bench_broken(INVOICES_ASK_LIST, "{"));
    CHECK(test, invoices_ask_bench_broken(INVOICES_ASK_LIST, ""));
    CHECK(test, invoices_ask_bench_broken(INVOICES_ASK_MARK, "{\"reason\":\"a\",\"reason\":\"b\"}"));
    CHECK(test, invoices_ask_bench_broken(INVOICES_ASK_GET, "{\"\xff\":1}"));
    CHECK(test, invoices_ask_bench_broken(INVOICES_ASK_SUBMIT_READING, "null"));
}

static void t_a_tool_past_the_table_is_broken(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, invoices_ask_bench_broken(INVOICES_TOOLS, "{}"));
    CHECK(test, invoices_ask_bench_broken(CALL_TOOL_MAX, "{}"));
}

static void t_a_ticket_outside_its_ranges_is_dropped(ctest_t *test) {
    call_request call = invoices_ask_bench_call(INVOICES_ASK_LIST, 2);
    CHECK(test, opened());
    call.ticket.tool = CALL_TOOL_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = invoices_ask_bench_call(INVOICES_ASK_LIST, 2);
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
    call_request call = invoices_ask_bench_call(INVOICES_ASK_LIST, 2);
    CHECK(test, opened());
    call.address.system = 0;
    CHECK(test, dropped_directly(&call));
    call.address.system = CALL_SYSTEM_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = invoices_ask_bench_call(INVOICES_ASK_LIST, 2);
    call.address.slot = CALL_SLOT_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call.address.slot = 0;
    CHECK(test, dropped_directly(&call));
    call = invoices_ask_bench_call(INVOICES_ASK_LIST, CALL_ARGS_MAX + 1u);
    CHECK(test, dropped_directly(&call));
}

static void t_a_stored_call_is_answered_with_its_prefix(ctest_t *test) {
    call_request call = invoices_ask_bench_call(INVOICES_ASK_LIST_FILES, 2);
    uint16_t kind = 0;
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    call.ticket.caller = CALL_CALLER_READER;
    call.address.system = CALL_SYSTEM_MAX;
    CHECK(test, opened());
    CHECK_EQ_I64(test, invoices_ask_bench_send(&call, "{}", 2, true), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_ask_bench_outputs(), 1);
    CHECK(test, ask_bench_output(0, &kind, &payload, &bytes));
    CHECK(test, kind == INVOICES_ANSWERED_FILES && bytes == sizeof(invoices_answered_files));
    CHECK(test, payload != NULL && memcmp(payload, &call, sizeof call) == 0);
}

static void t_every_tool_answers_with_one_record(ctest_t *test) {
    static const char file_call[] = "{\"drive_file_id\":\"D1\",\"path\":\"p\",\"md5\":\"00112233445566778899aabbccddeeff\","
                                    "\"size_bytes\":1,\"mime_type\":\"\"}";
    static const char *const arguments[INVOICES_TOOLS] = {
        file_call, "{}", "{\"invoice_id\":1,\"outcome\":\"read\"}", "{}", "{\"invoice_id\":1}", "{\"invoice_id\":1,\"net\":1}",
        "{\"invoice_id\":1,\"cash_entry_id\":1}", "{\"invoice_id\":1}", "{\"invoice_id\":1,\"reason\":\"r\"}"};
    static const uint16_t kinds[INVOICES_TOOLS] = {
        INVOICES_SUBMIT_FILE, INVOICES_ANSWERED_FILES, INVOICES_SUBMIT_READING, INVOICES_ANSWERED_LIST,
        INVOICES_ANSWERED_LIST, INVOICES_CORRECT, INVOICES_LINK_PAYMENT, INVOICES_UNLINK_PAYMENT,
        INVOICES_MARK_NOT_INVOICE};
    uint16_t kind = 0;
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    CHECK(test, opened());
    for (uint16_t tool = 0; tool < INVOICES_TOOLS; tool++) {
        CHECK_EQ_I64(test, invoices_ask_bench_ask(tool, arguments[tool]), EVTEST_OK);
        CHECK_EQ_U64(test, invoices_ask_bench_outputs(), 1);
        CHECK(test, ask_bench_output(0, &kind, &payload, &bytes) && kind == kinds[tool]);
    }
}

static bool ends_without_a_break(uint16_t tool, const char *arguments) {
    uint16_t kind = 0;
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    if (invoices_ask_bench_ask(tool, arguments) != EVTEST_OK || !ask_bench_output(0, &kind, &payload, &bytes)) return false;
    return bytes > sizeof(invoices_answered_files) && payload[bytes - 1u] == '.';
}

static void t_a_text_ends_without_a_line_break(ctest_t *test) {
    CHECK(test, opened());
    for (uint16_t tool = 0; tool < INVOICES_TOOLS; tool++) {
        CHECK(test, ends_without_a_break(tool, "{\"colour\":1}"));
        CHECK(test, ends_without_a_break(tool, "[]"));
    }
}

static void t_a_different_answer_is_noticed(ctest_t *test) {
    invoices_answered_list answered = {.status = INVOICES_LIST_UNPAID};
    CHECK(test, opened());
    CHECK(test, ask_bench_list_read(INVOICES_ASK_LIST, "{}", &answered, NULL));
    CHECK(test, !invoices_ask_bench_refused(INVOICES_ASK_LIST, "{}", "x"));
    answered.status = INVOICES_LIST_PAID;
    CHECK(test, !ask_bench_list_read(INVOICES_ASK_LIST, "{}", &answered, NULL));
    CHECK(test, !invoices_ask_bench_refused(INVOICES_ASK_LIST, "{\"colour\":1}", "unknown argument: colour!\n"));
}

CTEST_SUITE("invoices_ask_call",
            {"unbound_tools_answer_not_available_after_the_argument_checks",
             t_unbound_tools_answer_not_available_after_the_argument_checks},
            {"no_scratch_or_a_small_one_is_broken", t_no_scratch_or_a_small_one_is_broken},
            {"a_tail_unlike_its_length_is_broken", t_a_tail_unlike_its_length_is_broken},
            {"invalid_json_and_duplicate_keys_are_broken", t_invalid_json_and_duplicate_keys_are_broken},
            {"a_tool_past_the_table_is_broken", t_a_tool_past_the_table_is_broken},
            {"a_ticket_outside_its_ranges_is_dropped", t_a_ticket_outside_its_ranges_is_dropped},
            {"an_address_outside_its_ranges_is_dropped", t_an_address_outside_its_ranges_is_dropped},
            {"a_stored_call_is_answered_with_its_prefix", t_a_stored_call_is_answered_with_its_prefix},
            {"every_tool_answers_with_one_record", t_every_tool_answers_with_one_record},
            {"a_text_ends_without_a_line_break", t_a_text_ends_without_a_line_break},
            {"a_different_answer_is_noticed", t_a_different_answer_is_noticed})

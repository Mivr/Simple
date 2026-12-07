#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/pos/pos_ask/tests/pos_ask_bench.h"

static const char internal_failure[] = "the catalog is not available";

static ask_bench_book book;

static void open_menu(ctest_t *test) {
    CHECK(test, pos_ask_bench_reset());
    CHECK(test, ask_bench_menu_of_old_fixture());
}

static void direct(const call_request *call, const char *arguments, uint32_t scratch_bytes, bool without_state) {
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = scratch_bytes, .menu = ask_bench_menu()};
    book.without_state = without_state;
    pos_ask_bench_direct(&scene, call, &book);
}

static bool direct_broken(uint16_t kind) {
    uint32_t fixed = kind == POS_ANSWERED_PRODUCTS ? sizeof(pos_answered_products) : sizeof(pos_answered_categories);
    if (book.commits != 1u || book.reserves != 1u || book.reserved_kind != kind) return false;
    if (book.reserved_bytes != fixed + sizeof internal_failure - 1u) return false;
    return memcmp(book.bytes + fixed, internal_failure, sizeof internal_failure - 1u) == 0;
}

static void t_every_tool_says_when_the_catalog_is_not_available(ctest_t *test) {
    open_menu(test);
    for (uint16_t tool = 0; tool < POS_TOOLS; tool++) {
        call_request call = pos_ask_bench_call(tool, 2);
        bool categories = tool == POS_TOOL_LIST_CATEGORIES || tool >= POS_TOOL_ADD_CATEGORY;
        direct(&call, "{}", sizeof(pos_ask_scratch), true);
        CHECK(test, direct_broken(categories ? POS_ANSWERED_CATEGORIES : POS_ANSWERED_PRODUCTS));
    }
}

static void t_a_missing_or_small_scratch_is_broken(ctest_t *test) {
    call_request call = pos_ask_bench_call(POS_TOOL_LIST_PRODUCTS, 2);
    open_menu(test);
    direct(&call, "{}", 0, false);
    CHECK(test, direct_broken(POS_ANSWERED_PRODUCTS));
    direct(&call, "{}", sizeof(pos_ask_scratch) - 1u, false);
    CHECK(test, direct_broken(POS_ANSWERED_PRODUCTS));
    direct(&call, "{}", sizeof(pos_ask_scratch), false);
    CHECK(test, book.commits == 1u && book.reserved_kind == POS_ANSWERED_PRODUCTS);
    CHECK(test, book.reserved_bytes == sizeof(pos_answered_products));
}

static void t_a_tool_past_the_table_is_broken(ctest_t *test) {
    open_menu(test);
    CHECK(test, pos_ask_bench_broken(POS_TOOLS, "{}"));
    CHECK(test, pos_ask_bench_broken(CALL_TOOL_MAX, "{}"));
}

static void t_a_tail_unlike_args_bytes_is_broken(ctest_t *test) {
    call_request call = pos_ask_bench_call(POS_TOOL_UPDATE_CATEGORY, 5);
    open_menu(test);
    direct(&call, "{}", sizeof(pos_ask_scratch), false);
    CHECK(test, direct_broken(POS_ANSWERED_CATEGORIES));
    CHECK(test, memcmp(book.bytes, &call, sizeof call) == 0);
    call.ticket.tool = POS_TOOL_ADD_PRODUCT;
    call.args_bytes = 1;
    direct(&call, "{}", sizeof(pos_ask_scratch), false);
    CHECK(test, direct_broken(POS_ANSWERED_PRODUCTS));
}

static void t_a_tail_that_is_not_json_is_broken(ctest_t *test) {
    open_menu(test);
    CHECK(test, pos_ask_bench_broken(POS_TOOL_ADD_PRODUCT, "{\"name\":"));
    CHECK(test, pos_ask_bench_broken(POS_TOOL_LIST_CATEGORIES, "{\"a\":1,\"a\":2}"));
    CHECK(test, pos_ask_bench_broken(POS_TOOL_LIST_PRODUCTS, "\xff"));
    CHECK(test, pos_ask_bench_broken(POS_TOOL_LIST_PRODUCTS, ""));
}

static void t_an_envelope_outside_the_ranges_is_dropped(ctest_t *test) {
    call_request bad[6];
    for (size_t index = 0; index < 6; index++) bad[index] = pos_ask_bench_call(POS_TOOL_LIST_PRODUCTS, 2);
    bad[0].ticket.tool = CALL_TOOL_MAX + 1u;
    bad[1].ticket.caller = 0;
    bad[2].ticket.reserved = 1;
    bad[3].address.system = CALL_SYSTEM_MAX + 1u;
    bad[4].address.slot = 0;
    bad[5].args_bytes = CALL_ARGS_MAX + 1u;
    open_menu(test);
    for (size_t index = 0; index < 6; index++) {
        direct(&bad[index], "{}", sizeof(pos_ask_scratch), false);
        CHECK(test, book.reserves == 0u && book.commits == 0u);
    }
}

static void t_every_answer_copies_the_call_prefix_whole(ctest_t *test) {
    call_request call = pos_ask_bench_call(POS_TOOL_LIST_CATEGORIES, 2);
    call.ticket.caller = CALL_CALLER_LOGGED;
    call.ticket.person = 0;
    call.address = (call_address){.system = CALL_SYSTEM_MAX, .slot = CALL_SLOT_MAX};
    open_menu(test);
    direct(&call, "{}", sizeof(pos_ask_scratch), false);
    CHECK(test, book.commits == 1u && memcmp(book.bytes, &call, sizeof call) == 0);
    call.ticket.tool = POS_TOOL_REMOVE_PRODUCT;
    call.args_bytes = 17;
    direct(&call, "{\"product_id\":17}", sizeof(pos_ask_scratch), false);
    CHECK(test, book.commits == 1u && book.reserved_kind == POS_REQUEST_CHANGE);
    CHECK(test, memcmp(book.bytes, &call, sizeof call) == 0);
}

static void t_a_stored_call_is_answered_as_a_live_one(ctest_t *test) {
    pos_request_change change = {.call = pos_ask_bench_call(POS_TOOL_REMOVE_PRODUCT, 17), .key = 1,
                                 .mask = POS_FIELD_SALES, .forbid = 1};
    evtest_expect expect = {.kind = POS_REQUEST_CHANGE, .len = sizeof change, .payload = &change};
    open_menu(test);
    CHECK(test, pos_ask_bench_send(&change.call, "{\"product_id\":17}", 17, true) == EVTEST_OK);
    CHECK(test, evtest_only_output(&pos_ask_bench_kit()->bench, &expect));
}

static bool every_emit_is_at_most_one(void) {
    const ev_handler *handler = &pos_ask_module.handlers[0];
    for (uint16_t index = 0; index < handler->emit_count; index++) {
        if (handler->emits[index].most != 1u) return false;
    }
    return handler->emit_count == 7u;
}

static bool reads_only_the_menu(void) {
    const ev_read *read = &pos_ask_module.reads[0];
    if (pos_ask_module.read_count != 1u || strcmp(read->selector, "pos.menu") != 0) return false;
    return read->bytes == sizeof(items_menu);
}

static void t_the_module_reads_the_menu_and_keeps_no_state(ctest_t *test) {
    CHECK(test, strcmp(pos_ask_module.name, "pos.ask") == 0);
    CHECK(test, reads_only_the_menu());
    CHECK(test, pos_ask_module.state_bytes == 0u);
    CHECK(test, pos_ask_module.selector_count == 0u);
    CHECK(test, pos_ask_module.scratch_bytes == sizeof(pos_ask_scratch));
    CHECK(test, pos_ask_module.handler_count == 1u);
    CHECK(test, pos_ask_module.handlers[0].kind == POS_CALL_ASKED);
    CHECK(test, every_emit_is_at_most_one());
}

CTEST_SUITE("pos_ask_call",
            {"every_tool_says_when_the_catalog_is_not_available", t_every_tool_says_when_the_catalog_is_not_available},
            {"a_missing_or_small_scratch_is_broken", t_a_missing_or_small_scratch_is_broken},
            {"a_tool_past_the_table_is_broken", t_a_tool_past_the_table_is_broken},
            {"a_tail_unlike_args_bytes_is_broken", t_a_tail_unlike_args_bytes_is_broken},
            {"a_tail_that_is_not_json_is_broken", t_a_tail_that_is_not_json_is_broken},
            {"an_envelope_outside_the_ranges_is_dropped", t_an_envelope_outside_the_ranges_is_dropped},
            {"every_answer_copies_the_call_prefix_whole", t_every_answer_copies_the_call_prefix_whole},
            {"a_stored_call_is_answered_as_a_live_one", t_a_stored_call_is_answered_as_a_live_one},
            {"the_module_reads_the_menu_and_keeps_no_state", t_the_module_reads_the_menu_and_keeps_no_state})

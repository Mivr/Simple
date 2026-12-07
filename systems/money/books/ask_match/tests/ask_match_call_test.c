#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/ask_match/tests/ask_match_bench.h"

enum { MATCH_TOOLS = 4, ALL_TOOLS = 5, BAD_SHAPES = 3 };

static const char books_failure[] = "the bank books are not available.";
static const char matching_failure[] = "matching is not available yet.";
static const char some_args[] = "{\"bogus\":1}";
static const char void_args[] = "{\"line_id\":1,\"void_reason\":\"other\"}";
static const uint16_t match_tools[MATCH_TOOLS] = {ASK_MATCH_SUGGEST, ASK_MATCH_APPLY, ASK_MATCH_MATCH,
                                                  ASK_MATCH_UNMATCH};
static const uint16_t all_tools[ALL_TOOLS] = {ASK_MATCH_SUGGEST, ASK_MATCH_APPLY, ASK_MATCH_MATCH, ASK_MATCH_UNMATCH,
                                              ASK_MATCH_VOID};
static const char *const bad_shapes[BAD_SHAPES] = {"[]", "7", "\"x\""};

static ask_bench_book captured;

static bool world(void) {
    if (!ask_match_ask_bench_start()) return false;
    ask_bench_account(1, "bank-main");
    ask_bench_counts(2, 1, 1, 1);
    ask_bench_requests(1, 1);
    return true;
}

static ask_bench_scene scene_of(const char *arguments, uint8_t reads) {
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = sizeof(ask_match_scratch), .time_us = ASK_BENCH_TIME_US,
                             .reads = reads};
    return scene;
}

static bool dropped(call_request call) {
    ask_bench_scene scene = scene_of(void_args, ASK_BENCH_READS);
    ask_match_ask_bench_direct(&scene, &call, &captured);
    return captured.reserves == 0u && captured.commits == 0u;
}

static bool closed_with(uint16_t tool, const ask_bench_scene *scene, const char *text) {
    call_request call = ask_match_ask_bench_call(tool, scene->tail_bytes);
    ask_match_ask_bench_direct(scene, &call, &captured);
    return ask_bench_closed_directly(&captured, &call, BOOKS_OUTCOME_BROKEN, text);
}

static void t_a_ticket_out_of_range_is_dropped(ctest_t *test) {
    call_request call = ask_match_ask_bench_call(ASK_MATCH_VOID, sizeof void_args - 1u);
    CHECK(test, world());
    CHECK(test, !dropped(call) && captured.reserved_kind == BOOKS_VOID);
    call.ticket.tool = CALL_TOOL_MAX + 1u;
    CHECK(test, dropped(call));
    call = ask_match_ask_bench_call(ASK_MATCH_VOID, sizeof void_args - 1u);
    call.ticket.reserved = 1;
    CHECK(test, dropped(call));
    call.ticket.reserved = 0;
    call.ticket.caller = CALL_CALLER_PERSON - 1u;
    CHECK(test, dropped(call));
    call.ticket.caller = CALL_CALLER_LOGGED + 1u;
    CHECK(test, dropped(call));
}

static void t_an_address_or_size_out_of_range_is_dropped(ctest_t *test) {
    call_request call = ask_match_ask_bench_call(ASK_MATCH_VOID, sizeof void_args - 1u);
    CHECK(test, world());
    call.address.system = 0;
    CHECK(test, dropped(call));
    call.address.system = CALL_SYSTEM_MAX + 1u;
    CHECK(test, dropped(call));
    call.address.system = ASK_BENCH_SYSTEM;
    call.address.slot = 0;
    CHECK(test, dropped(call));
    call.address.slot = CALL_SLOT_MAX + 1u;
    CHECK(test, dropped(call));
    call.address.slot = ASK_BENCH_SLOT;
    call.args_bytes = CALL_ARGS_MAX + 1u;
    CHECK(test, dropped(call));
}

static void t_tools_of_the_other_groups_are_left_alone(ctest_t *test) {
    CHECK(test, world());
    for (uint16_t tool = 0; tool < ASK_MATCH_FIRST_TOOL; tool++) {
        CHECK(test, ask_match_ask_bench_ask(tool, "{}") == EVTEST_OK && ask_match_ask_bench_outputs() == 0u);
    }
    for (uint16_t tool = ASK_MATCH_LAST_TOOL + 1u; tool <= BOOKS_TOOLS + 1u; tool++) {
        CHECK(test, ask_match_ask_bench_ask(tool, "{}") == EVTEST_OK && ask_match_ask_bench_outputs() == 0u);
    }
    CHECK(test, ask_match_ask_bench_ask(CALL_TOOL_MAX, "{}") == EVTEST_OK && ask_match_ask_bench_outputs() == 0u);
}

static void t_arguments_that_are_not_an_object_are_broken(ctest_t *test) {
    CHECK(test, world());
    for (uint32_t tool = 0; tool < ALL_TOOLS; tool++) {
        for (uint32_t shape = 0; shape < BAD_SHAPES; shape++) {
            CHECK(test, ask_match_ask_bench_broken(all_tools[tool], bad_shapes[shape], books_failure));
        }
    }
}

static void t_a_tail_unlike_the_arguments_is_broken(ctest_t *test) {
    ask_bench_scene scene = scene_of(void_args, ASK_BENCH_READS);
    call_request call = ask_match_ask_bench_call(ASK_MATCH_VOID, scene.tail_bytes + 1u);
    CHECK(test, world());
    ask_match_ask_bench_direct(&scene, &call, &captured);
    CHECK(test, ask_bench_closed_directly(&captured, &call, BOOKS_OUTCOME_BROKEN, books_failure));
    call.args_bytes = scene.tail_bytes - 1u;
    ask_match_ask_bench_direct(&scene, &call, &captured);
    CHECK(test, ask_bench_closed_directly(&captured, &call, BOOKS_OUTCOME_BROKEN, books_failure));
}

static void t_a_missing_or_short_scratch_is_broken(ctest_t *test) {
    ask_bench_scene scene = scene_of(void_args, ASK_BENCH_READS);
    CHECK(test, world());
    scene.scratch_bytes = 0;
    CHECK(test, closed_with(ASK_MATCH_VOID, &scene, books_failure));
    scene.scratch_bytes = sizeof(ask_match_scratch) - 1u;
    CHECK(test, closed_with(ASK_MATCH_MATCH, &scene, books_failure));
}

static void t_without_recon_matching_is_not_available(ctest_t *test) {
    CHECK(test, world());
    for (uint8_t reads = 1; reads < ASK_BENCH_READS; reads++) {
        ask_bench_scene scene = scene_of(some_args, reads);
        for (uint32_t tool = 0; tool < MATCH_TOOLS; tool++) {
            CHECK(test, closed_with(match_tools[tool], &scene, matching_failure));
        }
        scene = scene_of(void_args, reads);
        call_request call = ask_match_ask_bench_call(ASK_MATCH_VOID, scene.tail_bytes);
        ask_match_ask_bench_direct(&scene, &call, &captured);
        CHECK(test, captured.commits == 1u && captured.reserved_kind == BOOKS_VOID);
    }
}

static void t_a_missing_bank_book_is_not_available_to_every_tool(ctest_t *test) {
    ask_bench_scene scene = scene_of(some_args, 0);
    CHECK(test, world());
    for (uint32_t tool = 0; tool < ALL_TOOLS; tool++) {
        CHECK(test, closed_with(all_tools[tool], &scene, books_failure));
    }
}

static bool suggests_from(int64_t time_us, int32_t from_day) {
    ask_bench_scene scene = scene_of("{}", ASK_BENCH_READS);
    call_request call = ask_match_ask_bench_call(ASK_MATCH_SUGGEST, scene.tail_bytes);
    books_suggest sent;
    scene.time_us = time_us;
    ask_match_ask_bench_direct(&scene, &call, &captured);
    if (captured.commits != 1u || captured.reserved_kind != BOOKS_SUGGEST) return false;
    memcpy(&sent, captured.bytes, sizeof sent);
    return sent.from_day == from_day && sent.to_day == eutime_month_next(from_day) - 1 && sent.month_given == 1u;
}

static void t_an_unknown_time_reads_the_first_month(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, suggests_from(INT64_MIN, BOOKS_DAY_MIN));
    CHECK(test, suggests_from(0, BOOKS_DAY_MIN));
    CHECK(test, suggests_from(-1, BOOKS_DAY_MIN));
    CHECK(test, suggests_from(949363200000000, BOOKS_DAY_MIN));
    CHECK(test, suggests_from(INT64_MAX, BOOKS_DAY_MAX - 60));
    CHECK(test, suggests_from(4102444799000000, BOOKS_DAY_MAX - 60));
    CHECK(test, suggests_from(ASK_BENCH_TIME_US, ASK_BENCH_NOVEMBER));
}

CTEST_SUITE("ask_match_call", {"a_ticket_out_of_range_is_dropped", t_a_ticket_out_of_range_is_dropped},
            {"an_address_or_size_out_of_range_is_dropped", t_an_address_or_size_out_of_range_is_dropped},
            {"tools_of_the_other_groups_are_left_alone", t_tools_of_the_other_groups_are_left_alone},
            {"arguments_that_are_not_an_object_are_broken", t_arguments_that_are_not_an_object_are_broken},
            {"a_tail_unlike_the_arguments_is_broken", t_a_tail_unlike_the_arguments_is_broken},
            {"a_missing_or_short_scratch_is_broken", t_a_missing_or_short_scratch_is_broken},
            {"without_recon_matching_is_not_available", t_without_recon_matching_is_not_available},
            {"a_missing_bank_book_is_not_available_to_every_tool", t_a_missing_bank_book_is_not_available_to_every_tool},
            {"an_unknown_time_reads_the_first_month", t_an_unknown_time_reads_the_first_month})

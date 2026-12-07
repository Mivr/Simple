#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/outside/sync/sync_ask/tests/sync_ask_bench.h"

static ask_bench_book book;

static void direct_on_both_tools(ctest_t *test, uint32_t scratch_bytes) {
    const char *arguments = "{\"bogus\":1}";
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = scratch_bytes};
    for (uint16_t tool = SYNC_TOOL_STATUS; tool < SYNC_TOOL_COUNT; tool++) {
        call_request call = ask_bench_call(tool, scene.tail_bytes);
        ask_bench_direct(&scene, &call, &book);
        CHECK(test, ask_bench_book_broken(&book, &call));
    }
}

static void t_no_scratch_is_not_available(ctest_t *test) {
    direct_on_both_tools(test, 0);
}

static void t_a_scratch_one_byte_short_is_not_available(ctest_t *test) {
    direct_on_both_tools(test, sizeof(sync_ask_scratch) - 1u);
    direct_on_both_tools(test, SYNC_ASK_ARENA_BYTES);
}

static void t_with_its_whole_scratch_the_ask_reads_the_arguments(ctest_t *test) {
    const char *arguments = "{\"system\":\"website\"}";
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = sizeof(sync_ask_scratch)};
    call_request call = ask_bench_call(SYNC_TOOL_NOW, scene.tail_bytes);
    sync_run_wanted wanted = {0};
    ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.commits, 2);
    CHECK_EQ_U64(test, book.kinds[0], SYNC_RUN_WANTED);
    CHECK_EQ_U64(test, book.lengths[0], SYNC_RUN_WANTED_BYTES);
    memcpy(&wanted, book.bytes[0], sizeof wanted);
    CHECK_EQ_U64(test, wanted.adapter, SYNC_ADAPTER_D1);
    CHECK_EQ_U64(test, book.kinds[1], SYNC_ANSWERED);
    CHECK_EQ_U64(test, book.lengths[1], SYNC_ANSWERED_BYTES);
}

static void t_arguments_that_are_not_json_are_broken(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, sync_ask_bench_broken(SYNC_TOOL_STATUS, ""));
    CHECK(test, sync_ask_bench_broken(SYNC_TOOL_NOW, "{"));
    CHECK(test, sync_ask_bench_broken(SYNC_TOOL_NOW, "{\"system\":\"pos\""));
    CHECK(test, sync_ask_bench_broken(SYNC_TOOL_NOW, "{\"system\":\"pos\"}x"));
    CHECK(test, sync_ask_bench_broken(SYNC_TOOL_NOW, "{\"system\":}"));
    CHECK(test, sync_ask_bench_broken(SYNC_TOOL_NOW, "{\"system\":\"pos\",\"system\":\"viva\"}"));
    CHECK(test, sync_ask_bench_broken(SYNC_TOOL_NOW, "{\"system\":\"\xff\"}"));
    CHECK(test, sync_ask_bench_broken(SYNC_TOOL_STATUS, "{\"x\":1,\"x\":2}"));
}

static void t_a_tool_index_of_2_or_more_is_broken(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, sync_ask_bench_broken(SYNC_TOOL_COUNT, "{}"));
    CHECK(test, sync_ask_bench_broken(3, "{\"system\":\"pos\"}"));
    CHECK(test, sync_ask_bench_broken(CALL_TOOL_MAX, "{\"x\":1}"));
}

static void t_a_tail_unlike_args_bytes_is_broken(ctest_t *test) {
    const char *arguments = "{\"system\":\"pos\"}";
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = sizeof(sync_ask_scratch)};
    call_request call = ask_bench_call(SYNC_TOOL_NOW, scene.tail_bytes + 1u);
    ask_bench_direct(&scene, &call, &book);
    CHECK(test, ask_bench_book_broken(&book, &call));
    call.args_bytes = scene.tail_bytes - 1u;
    ask_bench_direct(&scene, &call, &book);
    CHECK(test, ask_bench_book_broken(&book, &call));
    call.args_bytes = 0;
    ask_bench_direct(&scene, &call, &book);
    CHECK(test, ask_bench_book_broken(&book, &call));
}

static void t_a_tail_unlike_args_bytes_never_reads_past_the_view(ctest_t *test) {
    ask_bench_scene scene = {.tail = NULL, .tail_bytes = 0, .scratch_bytes = sizeof(sync_ask_scratch)};
    call_request call = ask_bench_call(SYNC_TOOL_NOW, UINT32_MAX);
    ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.reserves, 0);
    call = ask_bench_call(SYNC_TOOL_NOW, CALL_ARGS_MAX);
    ask_bench_direct(&scene, &call, &book);
    CHECK(test, ask_bench_book_broken(&book, &call));
}

static void t_a_broken_call_asks_no_system(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, sync_ask_bench_broken(SYNC_TOOL_NOW, "[\"pos\"]"));
    CHECK_EQ_U64(test, evtest_output_count(ask_bench_get()), 1);
}

CTEST_SUITE("sync_ask_broken",
    {"no_scratch_is_not_available", t_no_scratch_is_not_available},
    {"a_scratch_one_byte_short_is_not_available", t_a_scratch_one_byte_short_is_not_available},
    {"with_its_whole_scratch_the_ask_reads_the_arguments", t_with_its_whole_scratch_the_ask_reads_the_arguments},
    {"arguments_that_are_not_json_are_broken", t_arguments_that_are_not_json_are_broken},
    {"a_tool_index_of_2_or_more_is_broken", t_a_tool_index_of_2_or_more_is_broken},
    {"a_tail_unlike_args_bytes_is_broken", t_a_tail_unlike_args_bytes_is_broken},
    {"a_tail_unlike_args_bytes_never_reads_past_the_view", t_a_tail_unlike_args_bytes_never_reads_past_the_view},
    {"a_broken_call_asks_no_system", t_a_broken_call_asks_no_system})

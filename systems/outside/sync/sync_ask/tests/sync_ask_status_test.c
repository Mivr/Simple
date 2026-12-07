#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/sync/sync_ask/tests/sync_ask_bench.h"

static ask_bench_book book;

static bool broken_directly(uint32_t scratch_bytes, const char *arguments) {
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = scratch_bytes};
    call_request call = ask_bench_call(SYNC_TOOL_STATUS, scene.tail_bytes);
    ask_bench_direct(&scene, &call, &book);
    return ask_bench_book_broken(&book, &call);
}

static void t_status_submits_nothing(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, ask_bench_status("{}"));
    CHECK_EQ_U64(test, evtest_output_count(ask_bench_get()), 1);
    CHECK(test, ask_bench_status("{}"));
}

static void t_any_argument_is_refused_by_name(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_STATUS, "{\"system\":\"till\",\"x\":1}",
                                  "Bad argument system: get_sync_status takes no arguments."));
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_STATUS, "{\"x\":1,\"system\":\"till\"}",
                                  "Bad argument x: get_sync_status takes no arguments."));
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_STATUS, "{\"system\":3}",
                                  "Bad argument system: get_sync_status takes no arguments."));
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_STATUS, "{\"\":null}", "Bad argument : get_sync_status takes no arguments."));
}

static void t_a_long_argument_name_is_cut_on_a_character(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_STATUS,
                                  "{\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\xc3\xa9zzz\":0}",
                                  "Bad argument aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa: "
                                  "get_sync_status takes no arguments."));
}

static void t_unbound_fails(ctest_t *test) {
    CHECK(test, broken_directly(0, "{}"));
    CHECK(test, broken_directly(0, "{\"x\":1}"));
}

static void t_null_context_fails(ctest_t *test) {
    CHECK(test, broken_directly(sizeof(sync_ask_scratch) - 1u, "{}"));
    CHECK(test, broken_directly(1, "{}"));
}

static void t_bad_call_arguments_return_false(ctest_t *test) {
    static const char *const tails[] = {"[]", "7", "null", "\"{}\"", "false"};
    CHECK(test, ask_bench_open());
    for (size_t index = 0; index < sizeof tails / sizeof tails[0]; index++) {
        CHECK(test, sync_ask_bench_broken(SYNC_TOOL_STATUS, tails[index]));
    }
}

CTEST_SUITE("sync_ask_status",
    {"status_submits_nothing", t_status_submits_nothing},
    {"any_argument_is_refused_by_name", t_any_argument_is_refused_by_name},
    {"a_long_argument_name_is_cut_on_a_character", t_a_long_argument_name_is_cut_on_a_character},
    {"unbound_fails", t_unbound_fails},
    {"null_context_fails", t_null_context_fails},
    {"bad_call_arguments_return_false", t_bad_call_arguments_return_false})

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counts_ask/tests/counts_ask_bench.h"

static ask_bench_book book;

static bool only_broken(uint16_t tool, const char *arguments) {
    counts_answered answered = {.outcome = COUNTS_OUTCOME_BROKEN};
    call_request call = counts_ask_bench_call(tool, (uint32_t)strlen(arguments));
    if (counts_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    return counts_ask_bench_only_answered(&call, &answered, "");
}

static void t_a_tool_index_of_2_or_more_is_broken(ctest_t *test) {
    CHECK(test, counts_ask_bench_open());
    CHECK(test, only_broken(2, "{\"counter\":3,\"amount\":1}"));
    CHECK(test, only_broken(3, "{}"));
    CHECK(test, only_broken(CALL_TOOL_MAX, "{\"counter\":3}"));
}

static void t_a_tail_unlike_args_bytes_is_broken(ctest_t *test) {
    const char *arguments = "{\"counter\":3}";
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .with_scratch = true};
    call_request call = counts_ask_bench_call(COUNTS_TOOL_SHOW, scene.tail_bytes);
    counts_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.reserved_kind, COUNTS_ASK_SHOW);
    call.args_bytes = scene.tail_bytes + 1;
    counts_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.reserved_kind, COUNTS_ANSWERED);
    CHECK_EQ_U64(test, book.reserved_bytes, COUNTS_ANSWERED_BYTES);
    CHECK_EQ_U64(test, book.bytes[50], COUNTS_OUTCOME_BROKEN);
    CHECK_EQ_U64(test, book.commits, 1);
    call.args_bytes = scene.tail_bytes - 1;
    counts_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.bytes[50], COUNTS_OUTCOME_BROKEN);
    call.args_bytes = 0;
    counts_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.bytes[50], COUNTS_OUTCOME_BROKEN);
}

static void t_a_tail_unlike_args_bytes_never_reads_past_the_view(ctest_t *test) {
    ask_bench_scene scene = {.tail = NULL, .tail_bytes = 0, .with_scratch = true};
    call_request call = counts_ask_bench_call(COUNTS_TOOL_ADD, UINT32_MAX);
    counts_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.reserves, 0);
    call = counts_ask_bench_call(COUNTS_TOOL_ADD, 1);
    counts_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.reserved_kind, COUNTS_ANSWERED);
    CHECK_EQ_U64(test, book.bytes[50], COUNTS_OUTCOME_BROKEN);
}

static void t_no_scratch_is_broken(ctest_t *test) {
    const char *arguments = "{\"counter\":3}";
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .with_scratch = false};
    call_request call = counts_ask_bench_call(COUNTS_TOOL_SHOW, scene.tail_bytes);
    counts_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.reserved_kind, COUNTS_ANSWERED);
    CHECK_EQ_U64(test, book.bytes[50], COUNTS_OUTCOME_BROKEN);
    CHECK_EQ_U64(test, book.commits, 1);
}

static void t_arguments_that_are_not_an_object_are_broken(ctest_t *test) {
    CHECK(test, counts_ask_bench_open());
    CHECK(test, only_broken(COUNTS_TOOL_ADD, "[]"));
    CHECK(test, only_broken(COUNTS_TOOL_ADD, "[{\"counter\":3,\"amount\":1}]"));
    CHECK(test, only_broken(COUNTS_TOOL_SHOW, "7"));
    CHECK(test, only_broken(COUNTS_TOOL_SHOW, "\"counter\""));
    CHECK(test, only_broken(COUNTS_TOOL_SHOW, "null"));
    CHECK(test, only_broken(COUNTS_TOOL_SHOW, "true"));
}

static void t_arguments_that_are_not_json_are_broken(ctest_t *test) {
    CHECK(test, counts_ask_bench_open());
    CHECK(test, only_broken(COUNTS_TOOL_SHOW, ""));
    CHECK(test, only_broken(COUNTS_TOOL_SHOW, "{"));
    CHECK(test, only_broken(COUNTS_TOOL_SHOW, "{\"counter\":3"));
    CHECK(test, only_broken(COUNTS_TOOL_SHOW, "{\"counter\":3}x"));
    CHECK(test, only_broken(COUNTS_TOOL_SHOW, "{\"counter\":}"));
    CHECK(test, only_broken(COUNTS_TOOL_ADD, "{\"counter\":3,\"counter\":4,\"amount\":1}"));
}

static void t_an_envelope_out_of_range_is_dropped_without_an_answer(ctest_t *test) {
    const char *arguments = "{\"counter\":3}";
    call_request call = counts_ask_bench_call(COUNTS_TOOL_SHOW, (uint32_t)strlen(arguments));
    CHECK(test, counts_ask_bench_open());
    call.ticket.caller = 0;
    CHECK_EQ_I64(test, counts_ask_bench_send(&call, arguments, call.args_bytes, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(counts_ask_bench_get()), 0);
    call = counts_ask_bench_call(CALL_TOOL_MAX + 1, (uint32_t)strlen(arguments));
    CHECK_EQ_I64(test, counts_ask_bench_send(&call, arguments, call.args_bytes, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(counts_ask_bench_get()), 0);
    call = counts_ask_bench_call(COUNTS_TOOL_SHOW, (uint32_t)strlen(arguments));
    call.address.slot = 6;
    CHECK_EQ_I64(test, counts_ask_bench_send(&call, arguments, call.args_bytes, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(counts_ask_bench_get()), 0);
}

static void t_a_reserved_byte_or_a_long_args_count_is_dropped_unanswered(ctest_t *test) {
    const char *arguments = "{\"counter\":3}";
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .with_scratch = true};
    call_request call = counts_ask_bench_call(COUNTS_TOOL_SHOW, scene.tail_bytes);
    call.ticket.reserved = 1;
    counts_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.reserves, 0);
    call = counts_ask_bench_call(COUNTS_TOOL_SHOW, scene.tail_bytes);
    call.address.system = CALL_SYSTEM_MAX + 1;
    counts_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.reserves, 0);
    call = counts_ask_bench_call(COUNTS_TOOL_SHOW, CALL_ARGS_MAX + 1);
    scene.tail_bytes = CALL_ARGS_MAX + 1;
    counts_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.reserves, 0);
}

CTEST_SUITE("counts_ask_broken",
            {"a_tool_index_of_2_or_more_is_broken", t_a_tool_index_of_2_or_more_is_broken},
            {"a_tail_unlike_args_bytes_is_broken", t_a_tail_unlike_args_bytes_is_broken},
            {"a_tail_unlike_args_bytes_never_reads_past_the_view", t_a_tail_unlike_args_bytes_never_reads_past_the_view},
            {"no_scratch_is_broken", t_no_scratch_is_broken},
            {"arguments_that_are_not_an_object_are_broken", t_arguments_that_are_not_an_object_are_broken},
            {"arguments_that_are_not_json_are_broken", t_arguments_that_are_not_json_are_broken},
            {"an_envelope_out_of_range_is_dropped_without_an_answer",
             t_an_envelope_out_of_range_is_dropped_without_an_answer},
            {"a_reserved_byte_or_a_long_args_count_is_dropped_unanswered",
             t_a_reserved_byte_or_a_long_args_count_is_dropped_unanswered})

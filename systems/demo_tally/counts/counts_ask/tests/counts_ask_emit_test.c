#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counts_ask/tests/counts_ask_bench.h"

static bool only_add(const char *arguments, uint32_t counter, int32_t amount) {
    counts_ask_add request = {.call = counts_ask_bench_call(COUNTS_TOOL_ADD, (uint32_t)strlen(arguments)), .counter = counter,
                              .amount = amount};
    if (counts_ask_bench_ask(COUNTS_TOOL_ADD, arguments) != EVTEST_OK) return false;
    return counts_ask_bench_only_request(COUNTS_ASK_ADD, &request, sizeof request);
}

static bool only_show(const char *arguments, uint32_t counter) {
    counts_ask_show request = {.call = counts_ask_bench_call(COUNTS_TOOL_SHOW, (uint32_t)strlen(arguments)), .counter = counter};
    if (counts_ask_bench_ask(COUNTS_TOOL_SHOW, arguments) != EVTEST_OK) return false;
    return counts_ask_bench_only_request(COUNTS_ASK_SHOW, &request, sizeof request);
}

static void t_a_good_add_emits_ask_add(ctest_t *test) {
    CHECK(test, counts_ask_bench_open());
    CHECK(test, only_add("{\"counter\":3,\"amount\":-20}", 3, -20));
    CHECK(test, only_add("{\"amount\":7,\"counter\":12}", 12, 7));
    CHECK(test, only_add(" { \"counter\" : 5 , \"amount\" : 0 } ", 5, 0));
}

static void t_a_good_add_at_the_edges_emits_ask_add(ctest_t *test) {
    CHECK(test, counts_ask_bench_open());
    CHECK(test, only_add("{\"counter\":1,\"amount\":-1000}", 1, -1000));
    CHECK(test, only_add("{\"counter\":64,\"amount\":1000}", 64, 1000));
}

static void t_a_good_show_emits_ask_show(ctest_t *test) {
    CHECK(test, counts_ask_bench_open());
    CHECK(test, only_show("{\"counter\":3}", 3));
    CHECK(test, only_show("{\"counter\":1}", 1));
    CHECK(test, only_show("{\"counter\":64}", 64));
}

static void t_the_call_prefix_is_copied_whole(ctest_t *test) {
    const char *arguments = "{\"counter\":9,\"amount\":4}";
    call_request call = {.ticket = {.conn = UINT64_MAX - 5, .person = UINT32_MAX - 7, .tool = COUNTS_TOOL_ADD,
                                    .caller = CALL_CALLER_LOGGED},
                         .starts = UINT64_MAX - 11, .address = {.system = CALL_SYSTEM_MAX, .slot = CALL_SLOT_MAX},
                         .args_bytes = (uint32_t)strlen(arguments)};
    counts_ask_add request = {.call = call, .counter = 9, .amount = 4};
    CHECK(test, counts_ask_bench_open());
    CHECK_EQ_I64(test, counts_ask_bench_send(&call, arguments, call.args_bytes, false), EVTEST_OK);
    CHECK(test, counts_ask_bench_only_request(COUNTS_ASK_ADD, &request, sizeof request));
}

static void t_the_call_prefix_of_a_show_and_an_answer_is_copied_whole(ctest_t *test) {
    const char *arguments = "{\"counter\":9}";
    const char *refused = "{}";
    call_request call = {.ticket = {.conn = 77, .person = 0, .tool = COUNTS_TOOL_SHOW, .caller = CALL_CALLER_PERSON},
                         .starts = 3, .address = {.system = 1, .slot = 5}, .args_bytes = (uint32_t)strlen(arguments)};
    counts_ask_show request = {.call = call, .counter = 9};
    counts_answered answered = {.outcome = COUNTS_OUTCOME_BAD_ARGUMENTS};
    CHECK(test, counts_ask_bench_open());
    CHECK_EQ_I64(test, counts_ask_bench_send(&call, arguments, call.args_bytes, false), EVTEST_OK);
    CHECK(test, counts_ask_bench_only_request(COUNTS_ASK_SHOW, &request, sizeof request));
    call.args_bytes = (uint32_t)strlen(refused);
    CHECK_EQ_I64(test, counts_ask_bench_send(&call, refused, call.args_bytes, false), EVTEST_OK);
    CHECK(test, counts_ask_bench_only_answered(&call, &answered, "counter is required"));
}

static void t_a_call_asked_emits_one_record_and_never_the_other_kinds(ctest_t *test) {
    CHECK(test, counts_ask_bench_open());
    CHECK_EQ_I64(test, counts_ask_bench_ask(COUNTS_TOOL_ADD, "{\"counter\":3,\"amount\":1}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(counts_ask_bench_get()), 1);
    CHECK_EQ_I64(test, counts_ask_bench_ask(COUNTS_TOOL_SHOW, "{\"counter\":3}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(counts_ask_bench_get()), 1);
    CHECK_EQ_I64(test, counts_ask_bench_ask(COUNTS_TOOL_SHOW, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(counts_ask_bench_get()), 1);
}

CTEST_SUITE("counts_ask_emit",
            {"a_good_add_emits_ask_add", t_a_good_add_emits_ask_add},
            {"a_good_add_at_the_edges_emits_ask_add", t_a_good_add_at_the_edges_emits_ask_add},
            {"a_good_show_emits_ask_show", t_a_good_show_emits_ask_show},
            {"the_call_prefix_is_copied_whole", t_the_call_prefix_is_copied_whole},
            {"the_call_prefix_of_a_show_and_an_answer_is_copied_whole",
             t_the_call_prefix_of_a_show_and_an_answer_is_copied_whole},
            {"a_call_asked_emits_one_record_and_never_the_other_kinds",
             t_a_call_asked_emits_one_record_and_never_the_other_kinds})

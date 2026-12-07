#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counts_ask/tests/counts_ask_bench.h"

typedef struct argument_row {
    uint16_t tool;
    const char *arguments;
    const char *text;
} argument_row;

static const argument_row rows[] = {
    {COUNTS_TOOL_ADD, "{}", "counter is required"},
    {COUNTS_TOOL_ADD, "{\"counter\":3}", "amount is required"},
    {COUNTS_TOOL_ADD, "{\"amount\":3}", "counter is required"},
    {COUNTS_TOOL_ADD, "{\"counter\":0,\"amount\":1}", "counter must be an integer from 1 to 64"},
    {COUNTS_TOOL_ADD, "{\"counter\":65,\"amount\":1}", "counter must be an integer from 1 to 64"},
    {COUNTS_TOOL_ADD, "{\"counter\":-1,\"amount\":1}", "counter must be an integer from 1 to 64"},
    {COUNTS_TOOL_ADD, "{\"counter\":\"3\",\"amount\":1}", "counter must be an integer from 1 to 64"},
    {COUNTS_TOOL_ADD, "{\"counter\":1.5,\"amount\":1}", "counter must be an integer from 1 to 64"},
    {COUNTS_TOOL_ADD, "{\"counter\":null,\"amount\":1}", "counter must be an integer from 1 to 64"},
    {COUNTS_TOOL_ADD, "{\"counter\":3,\"amount\":1001}", "amount must be an integer from -1000 to 1000"},
    {COUNTS_TOOL_ADD, "{\"counter\":3,\"amount\":-1001}", "amount must be an integer from -1000 to 1000"},
    {COUNTS_TOOL_ADD, "{\"counter\":3,\"amount\":\"1\"}", "amount must be an integer from -1000 to 1000"},
    {COUNTS_TOOL_ADD, "{\"counter\":3,\"amount\":2.5}", "amount must be an integer from -1000 to 1000"},
    {COUNTS_TOOL_ADD, "{\"counter\":3,\"amount\":1,\"x\":1}", "unknown argument; the arguments are counter and amount"},
    {COUNTS_TOOL_ADD, "{\"x\":1,\"counter\":3}", "unknown argument; the arguments are counter and amount"},
    {COUNTS_TOOL_ADD, "{\"counter\":0,\"x\":1}", "unknown argument; the arguments are counter and amount"},
    {COUNTS_TOOL_ADD, "{\"counter\":0,\"amount\":5000}", "counter must be an integer from 1 to 64"},
    {COUNTS_TOOL_SHOW, "{}", "counter is required"},
    {COUNTS_TOOL_SHOW, "{\"counter\":65}", "counter must be an integer from 1 to 64"},
    {COUNTS_TOOL_SHOW, "{\"counter\":0}", "counter must be an integer from 1 to 64"},
    {COUNTS_TOOL_SHOW, "{\"counter\":\"3\"}", "counter must be an integer from 1 to 64"},
    {COUNTS_TOOL_SHOW, "{\"amount\":1}", "unknown argument; the argument is counter"},
    {COUNTS_TOOL_SHOW, "{\"counter\":3,\"amount\":1}", "unknown argument; the argument is counter"},
    {COUNTS_TOOL_SHOW, "{\"amount\":1,\"counter\":0}", "unknown argument; the argument is counter"},
};

static bool row_answers_its_text(const argument_row *row) {
    counts_answered answered = {.outcome = COUNTS_OUTCOME_BAD_ARGUMENTS};
    call_request call = counts_ask_bench_call(row->tool, (uint32_t)strlen(row->arguments));
    if (counts_ask_bench_ask(row->tool, row->arguments) != EVTEST_OK) return false;
    return counts_ask_bench_only_answered(&call, &answered, row->text);
}

static void t_every_argument_row_of_5_6_answers_its_text(ctest_t *test) {
    CHECK(test, counts_ask_bench_open());
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, row_answers_its_text(&rows[index]));
    }
}

static void t_an_unknown_key_with_control_bytes_shows_nothing_of_it(ctest_t *test) {
    CHECK(test, counts_ask_bench_open());
    CHECK(test, row_answers_its_text(&(argument_row){COUNTS_TOOL_SHOW, "{\"a\\nb\\u0001\":1}",
                                                    "unknown argument; the argument is counter"}));
}

static void t_a_key_of_the_largest_size_is_not_echoed(ctest_t *test) {
    static char arguments[ASK_BENCH_TAIL_MAX + 1];
    const uint32_t key_bytes = 65472 - 6;
    counts_answered answered = {.outcome = COUNTS_OUTCOME_BAD_ARGUMENTS};
    call_request call = counts_ask_bench_call(COUNTS_TOOL_SHOW, 65472);
    memcpy(arguments, "{\"", 2);
    memset(arguments + 2, 'k', key_bytes);
    memcpy(arguments + 2 + key_bytes, "\":1}", 4);
    CHECK(test, counts_ask_bench_open());
    CHECK_EQ_I64(test, counts_ask_bench_send(&call, arguments, 65472, false), EVTEST_OK);
    CHECK(test, counts_ask_bench_only_answered(&call, &answered, "unknown argument; the argument is counter"));
}

CTEST_SUITE("counts_ask_args",
            {"every_argument_row_of_5_6_answers_its_text", t_every_argument_row_of_5_6_answers_its_text},
            {"an_unknown_key_with_control_bytes_shows_nothing_of_it",
             t_an_unknown_key_with_control_bytes_shows_nothing_of_it},
            {"a_key_of_the_largest_size_is_not_echoed", t_a_key_of_the_largest_size_is_not_echoed})

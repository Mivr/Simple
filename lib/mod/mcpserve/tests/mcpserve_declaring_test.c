#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

static const char add_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                               "\"arguments\":{\"action\":\"add\",\"amount\":3}}}";
static const char list_body[] = "{\"jsonrpc\":\"2.0\",\"id\":\"list-1\",\"method\":\"tools/list\"}";
static const char known_email[] = "member@example.test";
static const declare_family owed_families[] = {{.name = "lamps", .title = "Lamps", .summary = "Lamps.", .order = 9}};
static const declare_table owing = {.families = owed_families, .family_count = 1};
static const declare_table settled;
static mcpserve_calls calls_before;

static void open_owing(ctest_t *test) {
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, bench_known(0, 41, known_email), EVTEST_OK);
    CHECK(test, bench_front(&owing));
    memcpy(&calls_before, bench_calls(), sizeof calls_before);
}

static void check_untouched(ctest_t *test) {
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_ASK), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 0);
    CHECK(test, memcmp(&calls_before, bench_calls(), sizeof calls_before) == 0);
}

static void t_nothing_is_routed_or_stored_as_a_call_before_complete(ctest_t *test) {
    bench_http call = mcpserve_bench_call(21, known_email, add_body);
    bench_http list = mcpserve_bench_call(22, known_email, list_body);
    open_owing(test);
    CHECK_EQ_I64(test, bench_step_http(&call), EVTEST_OK);
    check_untouched(test);
    CHECK_EQ_I64(test, bench_step_http(&list), EVTEST_OK);
    check_untouched(test);
    CHECK(test, bench_call_of(21) == NULL);
}

static void t_the_same_call_is_routed_once_complete(ctest_t *test) {
    bench_http call = mcpserve_bench_call(23, known_email, add_body);
    open_owing(test);
    CHECK_EQ_I64(test, bench_step_http(&call), EVTEST_OK);
    check_untouched(test);
    CHECK(test, bench_front(&settled));
    CHECK_EQ_I64(test, bench_step_http(&call), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 0);
    CHECK(test, bench_call_of(23) != NULL);
}

CTEST_SUITE("mcpserve_declaring",
            {"nothing_is_routed_or_stored_as_a_call_before_complete",
             t_nothing_is_routed_or_stored_as_a_call_before_complete},
            {"the_same_call_is_routed_once_complete", t_the_same_call_is_routed_once_complete})

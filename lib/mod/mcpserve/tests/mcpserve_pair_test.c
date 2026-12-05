#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_pair.h"

static uint32_t paths_of(ctest_t *test, pair_state *state) {
    uint32_t failed = 0;
    for (state->path = 0; state->path < PAIR_PATHS; state->path++) {
        for (state->verb = 0; state->verb < PAIR_VERBS; state->verb++) {
            for (state->time = 0; state->time < PAIR_TIMES; state->time++) {
                for (state->stored = 0; state->stored < PAIR_STORES; state->stored++) {
                    for (state->body = 0; state->body < PAIR_BODIES; state->body++) failed += !pair_exactly_one(state);
                }
            }
        }
    }
    (void)test;
    return failed;
}

static void t_the_two_modules_never_both_answer_nor_both_stay_silent(ctest_t *test) {
    pair_state state = {0};
    uint32_t failed = 0;
    for (state.front = 0; state.front < PAIR_FRONTS; state.front++) {
        for (state.table = 0; state.table < PAIR_TABLES; state.table++) {
            CHECK(test, pair_open(state.front, state.table));
            failed += paths_of(test, &state);
        }
    }
    CHECK_EQ_U64(test, failed, 0);
}

static void t_each_module_takes_its_own_share(ctest_t *test) {
    pair_state served = {.front = 0, .table = 0, .path = 0, .verb = 1, .time = 0, .stored = 0, .body = 0};
    pair_state declaring = served;
    pair_outcome outcome = {0, 0, EVTEST_OK, EVTEST_OK};
    declaring.front = 1;
    CHECK(test, pair_open(served.front, served.table));
    CHECK(test, pair_deliver(&served, &outcome));
    CHECK(test, outcome.served > 0u && outcome.routed == 0u);
    CHECK(test, pair_open(declaring.front, declaring.table));
    CHECK(test, pair_deliver(&declaring, &outcome));
    CHECK(test, outcome.served == 0u && outcome.routed == 1u);
}

CTEST_SUITE("mcpserve_pair",
            {"the_two_modules_never_both_answer_nor_both_stay_silent",
             t_the_two_modules_never_both_answer_nor_both_stay_silent},
            {"each_module_takes_its_own_share", t_each_module_takes_its_own_share})

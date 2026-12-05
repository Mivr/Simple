#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_pair.h"

static void t_the_two_modules_never_both_answer_nor_both_stay_silent(ctest_t *test) {
    pair_state state;
    uint32_t failed = 0;
    for (uint32_t index = 0; index < PAIR_STATES; index++) {
        state = pair_state_at(index);
        if (index % (PAIR_STATES / (PAIR_FRONTS * PAIR_TABLES)) == 0u) CHECK(test, pair_open(state.front, state.table));
        failed += !pair_exactly_one(&state);
        failed += !pair_direct_exactly_one(&state);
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

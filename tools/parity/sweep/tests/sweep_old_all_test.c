#include "ctest/ctest.h"
#include "tools/parity/sweep/tests/sweepkit.h"
#include "tools/parity/sweep/tests/sweepold.h"

enum { ACTIONS = 99, NAME_BYTES = 64 };

static char name_room[NAME_BYTES];

static bool runs_action(size_t index) {
    core_buf_t name;
    if (!core_buf_init(&name, name_room, sizeof name_room) || sweep_case_name(sweepkit_list(), index, &name) != SWEEP_OK) {
        return false;
    }
    if (sweepold_run(core_buf_cstr(&name)) != PARITY_OLD_OK) {
        return false;
    }
    return sweepold_lines() == sweepold_steps() + 1u;
}

static void t_every_action_runs_on_the_old_app(ctest_t *test) {
    size_t index;
    size_t ran = 0;
    for (index = 0; index < ACTIONS; index++) {
        ran += runs_action(index) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, ran, ACTIONS);
}

CTEST_SUITE("sweep_old_all", {"every_action_runs_on_the_old_app", t_every_action_runs_on_the_old_app})

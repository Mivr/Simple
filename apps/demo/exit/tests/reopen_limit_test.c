#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/reopen_steps.h"

static void t_a_pushed_answer_is_lost_when_dying_after_the_start_group_commit(ctest_t *test) {
    reopen_limit_points(test, EXIT_FIRST_CLEAN);
    reopen_limit_points(test, EXIT_FIRST_TORN);
}

CTEST_SUITE("reopen_limit", {"a_pushed_answer_is_lost_when_dying_after_the_start_group_commit",
                             t_a_pushed_answer_is_lost_when_dying_after_the_start_group_commit})

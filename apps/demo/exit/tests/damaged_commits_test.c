#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/damage_steps.h"

enum { COMMIT_CASES = 3 * 10, HEADER_CASES = 10, LAST_COMMIT_CASES = 11 };

static void commits_before_the_last(exit_case_list *list) {
    exit_cases_unsealed_commits(list, false);
}

static void header_unsealed(exit_case_list *list) {
    exit_cases_header(list, EXIT_NO_SEAL);
}

static void last_commit(exit_case_list *list) {
    exit_cases_unsealed_commits(list, true);
    exit_cases_last_commit_value(list);
}

static void t_damaged_commit_is_refused(ctest_t *test) {
    damage_expect_cases(test, commits_before_the_last, COMMIT_CASES);
}

static void t_damaged_header_is_refused(ctest_t *test) {
    damage_expect_cases(test, header_unsealed, HEADER_CASES);
}

static void t_damaged_last_commit_is_cut_as_a_torn_tail_a_stated_limit(ctest_t *test) {
    damage_expect_cases(test, last_commit, LAST_COMMIT_CASES);
}

CTEST_SUITE("damaged_commits", {"damaged_commit_is_refused", t_damaged_commit_is_refused},
            {"damaged_header_is_refused", t_damaged_header_is_refused},
            {"damaged_last_commit_is_cut_as_a_torn_tail_a_stated_limit",
             t_damaged_last_commit_is_cut_as_a_torn_tail_a_stated_limit})

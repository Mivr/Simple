#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/damage_steps.h"

enum { COMMIT_CASES = 3 * 4 + 3, HEADER_CASES = 6 + 3 };

static void header_resealed(exit_case_list *list) {
    exit_cases_header(list, EXIT_SEAL_HEADER);
}

static void t_resealed_commit_is_refused(ctest_t *test) {
    damage_expect_cases(test, exit_cases_resealed_commits, COMMIT_CASES);
}

static void t_resealed_header_answers_as_section_8_states(ctest_t *test) {
    damage_expect_cases(test, header_resealed, HEADER_CASES);
}

CTEST_SUITE("resealed_commits", {"resealed_commit_is_refused", t_resealed_commit_is_refused},
            {"resealed_header_answers_as_section_8_states", t_resealed_header_answers_as_section_8_states})

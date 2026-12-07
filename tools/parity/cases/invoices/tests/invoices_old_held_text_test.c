#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_old_check.h"

static void t_held_text_cases_match_the_old_golden(ctest_t *test) {
    ivcase_old_check_group(test, "held_text");
}

CTEST_SUITE("invoices_old_held_text", {"held_text_cases_match_the_old_golden", t_held_text_cases_match_the_old_golden})

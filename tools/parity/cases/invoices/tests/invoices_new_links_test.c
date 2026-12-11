#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

static void t_links_cases_pass_the_comparison(ctest_t *test) {
    ivcase_new_check_group(test, "links");
}

CTEST_SUITE("invoices_new_links", {"links_cases_pass_the_comparison", t_links_cases_pass_the_comparison})

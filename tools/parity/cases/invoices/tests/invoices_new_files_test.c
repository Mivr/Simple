#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

static void t_files_cases_pass_the_comparison(ctest_t *test) {
    ivcase_new_check_group(test, "files");
}

CTEST_SUITE("invoices_new_files", {"files_cases_pass_the_comparison", t_files_cases_pass_the_comparison})

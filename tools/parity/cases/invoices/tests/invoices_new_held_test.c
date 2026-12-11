#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

static void t_an_unpaid_raise_in_the_write_second_is_stamped_in_that_second(ctest_t *test) {
    ivcase_new_check_group(test, "held");
}

CTEST_SUITE("invoices_new_held",
            {"an_unpaid_raise_in_the_write_second_is_stamped_in_that_second", t_an_unpaid_raise_in_the_write_second_is_stamped_in_that_second})

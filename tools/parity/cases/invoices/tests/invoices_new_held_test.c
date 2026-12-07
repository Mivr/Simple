#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

static void t_an_unpaid_raise_in_the_write_second_is_held_two_seconds_late(ctest_t *test) {
    ivcase_new_check_held(test, "held", "old: notify.record id=2 kind=3585 state=1 raised=1796169603",
                          "new: notify.record id=2 kind=3585 state=1 raised=1796169605");
}

CTEST_SUITE("invoices_new_held",
            {"an_unpaid_raise_in_the_write_second_is_held_two_seconds_late", t_an_unpaid_raise_in_the_write_second_is_held_two_seconds_late})

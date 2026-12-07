#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_new_check.h"

static void t_a_labour_raise_in_the_write_second_is_held_two_seconds_late(ctest_t *test) {
    ntcase_new_check_held(test, "held",
                          "old: notify.record id=2 kind=1537 "
                          "state=1 raised=1801735200",
                          "new: notify.record id=2 kind=1537 "
                          "state=1 raised=1801735202");
}

CTEST_SUITE("notifications_new_held",
            {"a_labour_raise_in_the_write_second_is_held_two_seconds_late", t_a_labour_raise_in_the_write_second_is_held_two_seconds_late})

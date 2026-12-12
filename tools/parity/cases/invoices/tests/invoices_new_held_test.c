#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

static const ivcase_held_line held_lines[] = {
    {"old: 7 0 2 notifications, newest first.", "new: 7 0 1 notification, newest first."},
    {"old: notify.record id=2 kind=3585 state=1 raised=1796169603",
     "new: notify.record id=2 kind=3585 state=1 raised=1796169604"},
};

static void t_an_unpaid_raise_in_the_write_second_is_held_a_second_late(ctest_t *test) {
    ivcase_held held = {.group = "held", .lines = held_lines, .count = sizeof held_lines / sizeof held_lines[0]};
    ivcase_new_check_held(test, &held);
}

CTEST_SUITE("invoices_new_held",
            {"an_unpaid_raise_in_the_write_second_is_held_a_second_late", t_an_unpaid_raise_in_the_write_second_is_held_a_second_late})

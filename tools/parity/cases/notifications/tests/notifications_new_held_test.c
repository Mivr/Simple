#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_new_check.h"

static const ntcase_held_line held_lines[] = {
    {"old: notify.record id=2 kind=1537 state=1 raised=1801735200",
     "new: notify.record id=2 kind=1537 state=1 raised=1801735202"},
    {"old: notify.record id=3 kind=1537 state=1 raised=1801735201",
     "new: notify.record id=3 kind=1537 state=1 raised=1801735203"},
};

static void t_two_labour_raises_in_the_write_second_are_held_two_seconds_late(ctest_t *test) {
    ntcase_held held = {.group = "held", .lines = held_lines, .count = sizeof held_lines / sizeof held_lines[0]};
    ntcase_new_check_held(test, &held);
}

CTEST_SUITE("notifications_new_held",
            {"two_labour_raises_in_the_write_second_are_held_two_seconds_late",
             t_two_labour_raises_in_the_write_second_are_held_two_seconds_late})

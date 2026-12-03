#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/new/golden/rich_dump.h"
#include "tools/dump/new/tests/dumpkit.h"

static void t_old_and_new_dumps_of_a_rich_log_are_equal(ctest_t *test) {
    dump_new_report report;
    size_t difference;
    CHECK(test, dumpkit_prepare_rich());
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    difference = dumpkit_first_difference(golden_rich_dump, golden_rich_dump_len);
    if (difference != dumpkit_no_difference()) {
        CHECK_EQ_STR(test, dumpkit_new_line(difference), dumpkit_golden_line(golden_rich_dump, golden_rich_dump_len, difference));
    }
    CHECK_EQ_U64(test, dumpkit_new_count(), dumpkit_golden_count(golden_rich_dump, golden_rich_dump_len));
    CHECK_EQ_U64(test, dumpkit_initial_equal_count(), dumpkit_initial_count());
}

static void t_the_rich_log_fills_every_kind_of_line(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumpkit_prepare_rich());
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, dumpkit_count_prefix("calendar.brand "), 2);
    CHECK_EQ_U64(test, dumpkit_count_prefix("calendar.event "), 4);
    CHECK_EQ_U64(test, dumpkit_count_prefix("calendar.series "), 2);
    CHECK_EQ_U64(test, dumpkit_count_prefix("people.person "), 4);
    CHECK_EQ_U64(test, dumpkit_count_prefix("reservations.record "), 4);
    CHECK_EQ_U64(test, dumpkit_count_prefix("reservations.change "), 4);
    CHECK_EQ_U64(test, dumpkit_count_prefix("reservations.counts "), 1);
}

CTEST_SUITE("dump_new_rich", {"old_and_new_dumps_of_a_rich_log_are_equal", t_old_and_new_dumps_of_a_rich_log_are_equal},
            {"the_rich_log_fills_every_kind_of_line", t_the_rich_log_fills_every_kind_of_line})

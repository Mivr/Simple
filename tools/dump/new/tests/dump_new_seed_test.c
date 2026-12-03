#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/new/golden/seed_dump.h"
#include "tools/dump/new/golden/seed_log.h"
#include "tools/dump/new/tests/dumpkit.h"

enum { SEED_EVENTS = 20, SEED_PEOPLE = 128, SEED_RESERVATIONS = 2000 };

static convert_report converted;

static bool convert_the_seed(void) {
    return dumpkit_reset() && dumpkit_write_seed(golden_seed_log, golden_seed_log_len) &&
           dumpkit_convert(&converted) == CONVERT_OK;
}

static void t_old_and_new_dumps_of_the_phase3_seed_are_equal(ctest_t *test) {
    dump_new_report report;
    size_t difference;
    CHECK(test, convert_the_seed());
    CHECK_EQ_I64(test, converted.result, CONVERT_OK);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    difference = dumpkit_first_difference(golden_seed_dump, golden_seed_dump_len);
    if (difference != dumpkit_no_difference()) {
        CHECK_EQ_STR(test, dumpkit_new_line(difference), dumpkit_golden_line(golden_seed_dump, golden_seed_dump_len, difference));
    }
    CHECK_EQ_U64(test, dumpkit_new_count(), dumpkit_golden_count(golden_seed_dump, golden_seed_dump_len));
}

static void t_the_seed_has_its_counts_and_every_start_is_initial(ctest_t *test) {
    dump_new_report report;
    CHECK(test, convert_the_seed());
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, dumpkit_count_prefix("calendar.event "), SEED_EVENTS);
    CHECK_EQ_U64(test, dumpkit_count_prefix("people.person "), SEED_PEOPLE);
    CHECK_EQ_U64(test, dumpkit_count_prefix("reservations.record "), SEED_RESERVATIONS);
    CHECK_EQ_U64(test, dumpkit_count_prefix("reservations.change "), 0);
    CHECK_EQ_U64(test, dumpkit_initial_equal_count(), dumpkit_initial_count());
    CHECK(test, dumpkit_initial_count() > 0);
}

CTEST_SUITE("dump_new_seed",
            {"old_and_new_dumps_of_the_phase3_seed_are_equal", t_old_and_new_dumps_of_the_phase3_seed_are_equal},
            {"the_seed_has_its_counts_and_every_start_is_initial", t_the_seed_has_its_counts_and_every_start_is_initial})

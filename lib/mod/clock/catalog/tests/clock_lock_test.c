#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/clock/catalog/clock_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= clock_lock_len; position++) {
        bool starts_line = position == 0 || clock_lock[position - 1] == '\n';
        if (starts_line && memcmp(clock_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_clock_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&clock_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_clock_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&clock_library, clock_lock, clock_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_clock_lock_names_the_library_and_its_two_entries_once(ctest_t *test) {
    CHECK_EQ_STR(test, clock_library.name, "clock");
    CHECK_EQ_U64(test, clock_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, clock_library.entry_count, 2);
    CHECK_EQ_U64(test, clock_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 clock library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 clock.tick "), 1);
    CHECK_EQ_U64(test, count_lines("1 clock.wake "), 1);
    CHECK_EQ_U64(test, count_lines("head 2 "), 1);
}

static void t_clock_lock_holds_no_range_line_because_neither_entry_has_a_range(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range "), 0);
}

static void t_clock_lock_head_is_the_chain_of_its_hash(ctest_t *test) {
    uint8_t first[EVCAT_HASH_BYTES];
    uint8_t beyond[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&clock_library, 2, first));
    CHECK(test, !evcat_head(&clock_library, 3, beyond));
}

CTEST_SUITE("clock_lock",
            {"clock_catalog_layout_holds", t_clock_catalog_layout_holds},
            {"clock_lock_matches_catalog", t_clock_lock_matches_catalog},
            {"clock_lock_names_the_library_and_its_two_entries_once", t_clock_lock_names_the_library_and_its_two_entries_once},
            {"clock_lock_holds_no_range_line_because_neither_entry_has_a_range",
             t_clock_lock_holds_no_range_line_because_neither_entry_has_a_range},
            {"clock_lock_head_is_the_chain_of_its_hash", t_clock_lock_head_is_the_chain_of_its_hash})

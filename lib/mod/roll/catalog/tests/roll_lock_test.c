#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/mod/roll/catalog/roll_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= roll_lock_len; position++) {
        bool starts_line = position == 0 || roll_lock[position - 1] == '\n';
        if (starts_line && memcmp(roll_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_roll_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&roll_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_roll_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&roll_library, roll_lock, roll_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_roll_lock_names_the_library_and_its_one_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, roll_library.name, "roll");
    CHECK_EQ_U64(test, roll_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, roll_library.entry_count, 1);
    CHECK_EQ_U64(test, roll_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 roll library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 roll.present "), 1);
    CHECK_EQ_U64(test, count_lines("head 1 "), 1);
}

static void t_roll_lock_holds_the_hash_and_head_of_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("0 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83\n"), 1);
    CHECK_EQ_U64(test, count_lines("head 1 ab4c676b8b295fb4d01d96cf03a2390f975944b4c6a7950389a44e20fc9b4b78\n"), 1);
}

static void t_roll_lock_holds_the_two_ranges_of_the_entry(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range "), 2);
    CHECK_EQ_U64(test, count_lines("range field system 1 16\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field label_bytes 0 32\n"), 1);
}

static void t_roll_lock_head_is_the_chain_of_its_hash(ctest_t *test) {
    uint8_t first[EVCAT_HASH_BYTES];
    uint8_t beyond[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&roll_library, 1, first));
    CHECK(test, !evcat_head(&roll_library, 2, beyond));
}

CTEST_SUITE("roll_lock",
            {"roll_catalog_layout_holds", t_roll_catalog_layout_holds},
            {"roll_lock_matches_catalog", t_roll_lock_matches_catalog},
            {"roll_lock_names_the_library_and_its_one_entry_once", t_roll_lock_names_the_library_and_its_one_entry_once},
            {"roll_lock_holds_the_hash_and_head_of_the_plan", t_roll_lock_holds_the_hash_and_head_of_the_plan},
            {"roll_lock_holds_the_two_ranges_of_the_entry", t_roll_lock_holds_the_two_ranges_of_the_entry},
            {"roll_lock_head_is_the_chain_of_its_hash", t_roll_lock_head_is_the_chain_of_its_hash})

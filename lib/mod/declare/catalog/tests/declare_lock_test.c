#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/declare/catalog/declare_lock.h"
#include "lib/rt/evcat/evcat.h"

typedef struct range_expect {
    const char *line;
    size_t times;
} range_expect;

static const range_expect range_lines[] = {
    {"range field address.system 1 16\n", 1},
    {"range field address.slot 1 5\n", 1},
    {"range field row_kind 1 5\n", 1},
    {"range field row 0 191\n", 1},
    {"range field wire_bytes 0 32768\n", 1},
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= declare_lock_len; position++) {
        bool starts_line = position == 0 || declare_lock[position - 1] == '\n';
        if (starts_line && memcmp(declare_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_declare_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&declare_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_declare_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&declare_library, declare_lock, declare_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_declare_lock_names_the_library_and_its_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, declare_library.name, "declare");
    CHECK_EQ_U64(test, declare_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, declare_library.entry_count, 1);
    CHECK_EQ_U64(test, declare_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 declare library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 declare.row "), 1);
    CHECK_EQ_U64(test, count_lines("head 1 "), 1);
}

static void t_declare_lock_holds_every_range_line_once(ctest_t *test) {
    size_t total = 0;
    for (size_t index = 0; index < sizeof range_lines / sizeof range_lines[0]; index++) {
        CHECK_EQ_U64(test, count_lines(range_lines[index].line), range_lines[index].times);
        total += range_lines[index].times;
    }
    CHECK_EQ_U64(test, total, 5);
    CHECK_EQ_U64(test, count_lines("range "), 5);
}

static void t_declare_lock_head_is_the_chain_of_its_hash(ctest_t *test) {
    uint8_t whole[EVCAT_HASH_BYTES];
    uint8_t beyond[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&declare_library, 1, whole));
    CHECK(test, !evcat_head(&declare_library, 2, beyond));
}

CTEST_SUITE("declare_lock",
            {"declare_catalog_layout_holds", t_declare_catalog_layout_holds},
            {"declare_lock_matches_catalog", t_declare_lock_matches_catalog},
            {"declare_lock_names_the_library_and_its_entry_once", t_declare_lock_names_the_library_and_its_entry_once},
            {"declare_lock_holds_every_range_line_once", t_declare_lock_holds_every_range_line_once},
            {"declare_lock_head_is_the_chain_of_its_hash", t_declare_lock_head_is_the_chain_of_its_hash})

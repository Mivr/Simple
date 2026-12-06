#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/io/catalog/io_lock.h"
#include "lib/rt/evcat/evcat.h"

typedef struct range_expect {
    const char *line;
    size_t times;
} range_expect;

static const range_expect range_lines[] = {
    {"range field bytes 0 1024\n", 1},
    {"range field stream 1 2\n", 1},
    {"range field bytes 1 65480\n", 1},
    {"range field system 1 16\n", 1},
    {"range field source 1 2\n", 1},
    {"range field outcome 0 4\n", 1},
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= io_lock_len; position++) {
        bool starts_line = position == 0 || io_lock[position - 1] == '\n';
        if (starts_line && memcmp(io_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_io_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&io_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_io_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&io_library, io_lock, io_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_io_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, io_library.name, "io");
    CHECK_EQ_U64(test, io_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, io_library.entry_count, 4);
    CHECK_EQ_U64(test, io_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 io library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 io.line "), 1);
    CHECK_EQ_U64(test, count_lines("1 io.blob_part "), 1);
    CHECK_EQ_U64(test, count_lines("2 io.blob_close "), 1);
    CHECK_EQ_U64(test, count_lines("3 io.blob_stored "), 1);
    CHECK_EQ_U64(test, count_lines("head 4 "), 1);
}

static void t_io_lock_holds_every_range_line_as_often_as_it_applies(ctest_t *test) {
    size_t total = 0;
    for (size_t index = 0; index < sizeof range_lines / sizeof range_lines[0]; index++) {
        CHECK_EQ_U64(test, count_lines(range_lines[index].line), range_lines[index].times);
        total += range_lines[index].times;
    }
    CHECK_EQ_U64(test, total, 6);
}

static void t_io_lock_head_is_the_chain_of_its_hashes(ctest_t *test) {
    uint8_t first[EVCAT_HASH_BYTES];
    uint8_t whole[EVCAT_HASH_BYTES];
    uint8_t beyond[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&io_library, 0, first));
    CHECK(test, evcat_head(&io_library, 4, whole));
    CHECK(test, !evcat_head(&io_library, 5, beyond));
    CHECK(test, memcmp(first, whole, sizeof first) != 0);
}

CTEST_SUITE("io_lock",
            {"io_catalog_layout_holds", t_io_catalog_layout_holds},
            {"io_lock_matches_catalog", t_io_lock_matches_catalog},
            {"io_lock_names_the_library_and_each_entry_once", t_io_lock_names_the_library_and_each_entry_once},
            {"io_lock_holds_every_range_line_as_often_as_it_applies", t_io_lock_holds_every_range_line_as_often_as_it_applies},
            {"io_lock_head_is_the_chain_of_its_hashes", t_io_lock_head_is_the_chain_of_its_hashes})

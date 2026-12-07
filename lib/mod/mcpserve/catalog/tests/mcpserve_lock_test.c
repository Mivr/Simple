#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
#include "lib/mod/mcpserve/catalog/mcpserve_lock.h"
#include "lib/rt/evcat/evcat.h"

typedef struct range_expect {
    const char *line;
    size_t times;
} range_expect;

static const range_expect range_lines[] = {
    {"range field family 0 23\n", 1},
    {"range field action 0 191\n", 1},
    {"range field tool 0 159\n", 1},
    {"range field state 1 2\n", 1},
    {"range field reader 0 1\n", 1},
    {"range field id_bytes 0 256\n", 1},
    {"range field version_bytes 0 3328\n", 1},
    {"range field method_bytes 0 3328\n", 1},
    {"range field name_bytes 0 3328\n", 1},
    {"range field email_bytes 0 254\n", 1},
    {"range field headers 0 7\n", 1},
    {"range field args_bytes 0 65464\n", 1},
    {"range field outcome 1 2\n", 1},
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= mcpserve_lock_len; position++) {
        bool starts_line = position == 0 || mcpserve_lock[position - 1] == '\n';
        if (starts_line && memcmp(mcpserve_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_mcpserve_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&mcpserve_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_mcpserve_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&mcpserve_library, mcpserve_lock, mcpserve_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_mcpserve_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, mcpserve_library.name, "mcpserve");
    CHECK_EQ_U64(test, mcpserve_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, mcpserve_library.entry_count, 2);
    CHECK_EQ_U64(test, mcpserve_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 mcpserve library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 mcpserve.pending "), 1);
    CHECK_EQ_U64(test, count_lines("1 mcpserve.resumed "), 1);
    CHECK_EQ_U64(test, count_lines("head 2 "), 1);
}

static void t_mcpserve_lock_holds_every_range_line_as_often_as_it_applies(ctest_t *test) {
    size_t total = 0;
    for (size_t index = 0; index < sizeof range_lines / sizeof range_lines[0]; index++) {
        CHECK_EQ_U64(test, count_lines(range_lines[index].line), range_lines[index].times);
        total += range_lines[index].times;
    }
    CHECK_EQ_U64(test, total, 13);
}

static void t_mcpserve_lock_head_is_the_chain_of_its_hashes(ctest_t *test) {
    uint8_t first[EVCAT_HASH_BYTES];
    uint8_t whole[EVCAT_HASH_BYTES];
    uint8_t beyond[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&mcpserve_library, 0, first));
    CHECK(test, evcat_head(&mcpserve_library, 2, whole));
    CHECK(test, !evcat_head(&mcpserve_library, 3, beyond));
    CHECK(test, memcmp(first, whole, sizeof first) != 0);
}

CTEST_SUITE("mcpserve_lock",
            {"mcpserve_catalog_layout_holds", t_mcpserve_catalog_layout_holds},
            {"mcpserve_lock_matches_catalog", t_mcpserve_lock_matches_catalog},
            {"mcpserve_lock_names_the_library_and_each_entry_once", t_mcpserve_lock_names_the_library_and_each_entry_once},
            {"mcpserve_lock_holds_every_range_line_as_often_as_it_applies", t_mcpserve_lock_holds_every_range_line_as_often_as_it_applies},
            {"mcpserve_lock_head_is_the_chain_of_its_hashes", t_mcpserve_lock_head_is_the_chain_of_its_hashes})

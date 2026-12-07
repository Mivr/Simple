#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/http/catalog/http_lock.h"
#include "lib/rt/evcat/evcat.h"

typedef struct range_expect {
    const char *line;
    size_t times;
} range_expect;

static const range_expect range_lines[] = {
    {"range field check.present 0 1\n", 2},
    {"range field check.checked 0 1\n", 2},
    {"range field check.verdict 0 15\n", 2},
    {"range field check.verdict_class 0 4\n", 2},
    {"range field check.mode 0 2\n", 2},
    {"range field check.identity 0 3\n", 2},
    {"range field check.times 0 3\n", 2},
    {"range field path_bytes 0 256\n", 2},
    {"range field kid_bytes 0 128\n", 2},
    {"range field email_bytes 0 254\n", 1},
    {"range field claim_bytes 0 254\n", 1},
    {"range field version_bytes 0 3328\n", 1},
    {"range field method_bytes 0 3328\n", 1},
    {"range field name_bytes 0 3328\n", 1},
    {"range field verb 1 8\n", 1},
    {"range field body_bytes 0 61440\n", 1},
    {"range field status 0 599\n", 1},
    {"range field reason 1 5\n", 2},
    {"range field verb 0 8\n", 1},
    {"range field bytes 0 65480\n", 1},
    {"range field last 0 1\n", 1},
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= http_lock_len; position++) {
        bool starts_line = position == 0 || http_lock[position - 1] == '\n';
        if (starts_line && memcmp(http_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_http_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&http_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_http_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&http_library, http_lock, http_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_http_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, http_library.name, "http");
    CHECK_EQ_U64(test, http_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, http_library.entry_count, 4);
    CHECK_EQ_U64(test, http_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 http library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 http.received "), 1);
    CHECK_EQ_U64(test, count_lines("1 http.refused "), 1);
    CHECK_EQ_U64(test, count_lines("2 http.closed "), 1);
    CHECK_EQ_U64(test, count_lines("3 http.send "), 1);
    CHECK_EQ_U64(test, count_lines("head 4 "), 1);
}

static void t_http_lock_holds_every_range_line_as_often_as_it_applies(ctest_t *test) {
    size_t total = 0;
    for (size_t index = 0; index < sizeof range_lines / sizeof range_lines[0]; index++) {
        CHECK_EQ_U64(test, count_lines(range_lines[index].line), range_lines[index].times);
        total += range_lines[index].times;
    }
    CHECK_EQ_U64(test, total, 31);
}

static void t_http_lock_head_is_the_chain_of_its_hashes(ctest_t *test) {
    uint8_t first[EVCAT_HASH_BYTES];
    uint8_t whole[EVCAT_HASH_BYTES];
    uint8_t beyond[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&http_library, 0, first));
    CHECK(test, evcat_head(&http_library, 4, whole));
    CHECK(test, !evcat_head(&http_library, 5, beyond));
    CHECK(test, memcmp(first, whole, sizeof first) != 0);
}

CTEST_SUITE("http_lock",
            {"http_catalog_layout_holds", t_http_catalog_layout_holds},
            {"http_lock_matches_catalog", t_http_lock_matches_catalog},
            {"http_lock_names_the_library_and_each_entry_once", t_http_lock_names_the_library_and_each_entry_once},
            {"http_lock_holds_every_range_line_as_often_as_it_applies", t_http_lock_holds_every_range_line_as_often_as_it_applies},
            {"http_lock_head_is_the_chain_of_its_hashes", t_http_lock_head_is_the_chain_of_its_hashes})

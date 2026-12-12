#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/mod/signin/catalog/signin_lock.h"
#include "lib/rt/evcat/evcat.h"

typedef struct range_expect {
    const char *line;
    size_t times;
} range_expect;

static const range_expect range_lines[] = {
    {"range field host_bytes 0 253\n", 1},
    {"range field reason 3 4\n", 1},
    {"range field reason 5 5\n", 1},
    {"range field phase 1 2\n", 1},
    {"range field reason 1 5\n", 1},
    {"range field outcome 0 10\n", 1},
    {"range field keys 0 4\n", 1},
    {"range field http_status 0 599\n", 1},
    {"range field retry_after_s 0 3600\n", 1},
    {"range field issuer_bytes 0 253\n", 1},
    {"range field keys_bytes 0 2624\n", 1},
    {"range field slots 0 4\n", 1},
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= signin_lock_len; position++) {
        bool starts_line = position == 0 || signin_lock[position - 1] == '\n';
        if (starts_line && memcmp(signin_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_signin_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&signin_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_signin_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&signin_library, signin_lock, signin_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_signin_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, signin_library.name, "signin");
    CHECK_EQ_U64(test, signin_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, signin_library.entry_count, 6);
    CHECK_EQ_U64(test, signin_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 signin library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 signin.issuer "), 1);
    CHECK_EQ_U64(test, count_lines("1 signin.keys_wanted "), 1);
    CHECK_EQ_U64(test, count_lines("2 signin.fetch_now "), 1);
    CHECK_EQ_U64(test, count_lines("3 signin.fetch_status "), 1);
    CHECK_EQ_U64(test, count_lines("4 signin.keys_fetched "), 1);
    CHECK_EQ_U64(test, count_lines("5 signin.hold "), 1);
    CHECK_EQ_U64(test, count_lines("head 6 "), 1);
}

static void t_signin_lock_holds_every_range_line_as_often_as_it_applies(ctest_t *test) {
    size_t total = 0;
    for (size_t index = 0; index < sizeof range_lines / sizeof range_lines[0]; index++) {
        CHECK_EQ_U64(test, count_lines(range_lines[index].line), range_lines[index].times);
        total += range_lines[index].times;
    }
    CHECK_EQ_U64(test, total, 12);
}

static void t_signin_lock_head_is_the_chain_of_its_hashes(ctest_t *test) {
    uint8_t first[EVCAT_HASH_BYTES];
    uint8_t whole[EVCAT_HASH_BYTES];
    uint8_t beyond[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&signin_library, 0, first));
    CHECK(test, evcat_head(&signin_library, 6, whole));
    CHECK(test, !evcat_head(&signin_library, 7, beyond));
    CHECK(test, memcmp(first, whole, sizeof first) != 0);
}

CTEST_SUITE("signin_lock",
            {"signin_catalog_layout_holds", t_signin_catalog_layout_holds},
            {"signin_lock_matches_catalog", t_signin_lock_matches_catalog},
            {"signin_lock_names_the_library_and_each_entry_once", t_signin_lock_names_the_library_and_each_entry_once},
            {"signin_lock_holds_every_range_line_as_often_as_it_applies", t_signin_lock_holds_every_range_line_as_often_as_it_applies},
            {"signin_lock_head_is_the_chain_of_its_hashes", t_signin_lock_head_is_the_chain_of_its_hashes})

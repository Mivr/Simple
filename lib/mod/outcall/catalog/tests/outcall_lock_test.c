#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/catalog/outcall_lock.h"
#include "lib/rt/evcat/evcat.h"

typedef struct range_expect {
    const char *line;
    size_t times;
} range_expect;

static const range_expect range_lines[] = {
    {"range field budget_ms 0 15000\n", 3},
    {"range field attempts_max 1 8\n", 1},
    {"range field attempt 1 8\n", 1},
    {"range field http_status 0 599\n", 2},
    {"range field outcome 0 10\n", 2},
    {"range field exchanged 0 1\n", 2},
    {"range field retry_after_s 0 3600\n", 1},
    {"range field attempts 0 8\n", 1},
    {"range field answer_max 0 1048576\n", 1},
    {"range field method_bytes 1 16\n", 1},
    {"range field host_bytes 1 253\n", 1},
    {"range field to_blob 0 1\n", 1},
    {"range field body_bytes 0 65400\n", 1},
    {"range field captured 0 4\n", 1},
    {"range field status 0 599\n", 1},
    {"range field outcome 0 9\n", 1},
    {"range field in_blob 0 1\n", 1},
    {"range field plain_count 0 4\n", 1},
    {"range field plain_state 0 3\n", 1},
    {"range field plain_bytes_1 0 256\n", 1},
    {"range field plain_bytes_2 0 256\n", 1},
    {"range field plain_bytes_3 0 256\n", 1},
    {"range field plain_bytes_4 0 256\n", 1},
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= outcall_lock_len; position++) {
        bool starts_line = position == 0 || outcall_lock[position - 1] == '\n';
        if (starts_line && memcmp(outcall_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_outcall_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&outcall_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_outcall_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&outcall_library, outcall_lock, outcall_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_outcall_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, outcall_library.name, "outcall");
    CHECK_EQ_U64(test, outcall_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, outcall_library.entry_count, 6);
    CHECK_EQ_U64(test, outcall_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 outcall library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 outcall.want "), 1);
    CHECK_EQ_U64(test, count_lines("1 outcall.go "), 1);
    CHECK_EQ_U64(test, count_lines("2 outcall.result "), 1);
    CHECK_EQ_U64(test, count_lines("3 outcall.done "), 1);
    CHECK_EQ_U64(test, count_lines("4 outcall.request "), 1);
    CHECK_EQ_U64(test, count_lines("5 outcall.answered "), 1);
    CHECK_EQ_U64(test, count_lines("head 6 "), 1);
}

static void t_outcall_lock_holds_every_range_line_as_often_as_it_applies(ctest_t *test) {
    size_t total = 0;
    for (size_t index = 0; index < sizeof range_lines / sizeof range_lines[0]; index++) {
        CHECK_EQ_U64(test, count_lines(range_lines[index].line), range_lines[index].times);
        total += range_lines[index].times;
    }
    CHECK_EQ_U64(test, total, 28);
}

static void t_outcall_lock_head_is_the_chain_of_its_hashes(ctest_t *test) {
    uint8_t first[EVCAT_HASH_BYTES];
    uint8_t whole[EVCAT_HASH_BYTES];
    uint8_t beyond[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&outcall_library, 0, first));
    CHECK(test, evcat_head(&outcall_library, 6, whole));
    CHECK(test, !evcat_head(&outcall_library, 7, beyond));
    CHECK(test, memcmp(first, whole, sizeof first) != 0);
}

CTEST_SUITE("outcall_lock",
            {"outcall_catalog_layout_holds", t_outcall_catalog_layout_holds},
            {"outcall_lock_matches_catalog", t_outcall_lock_matches_catalog},
            {"outcall_lock_names_the_library_and_each_entry_once", t_outcall_lock_names_the_library_and_each_entry_once},
            {"outcall_lock_holds_every_range_line_as_often_as_it_applies", t_outcall_lock_holds_every_range_line_as_often_as_it_applies},
            {"outcall_lock_head_is_the_chain_of_its_hashes", t_outcall_lock_head_is_the_chain_of_its_hashes})

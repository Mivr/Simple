#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/call/catalog/call_lock.h"
#include "lib/rt/evcat/evcat.h"

typedef struct range_expect {
    const char *line;
    size_t times;
} range_expect;

static const range_expect range_lines[] = {
    {"range field ticket.tool 0 159\n", 17},
    {"range field ticket.caller 1 3\n", 17},
    {"range field address.system 1 16\n", 17},
    {"range field address.slot 1 5\n", 17},
    {"range field args_bytes 0 65472\n", 17},
    {"range field is_error 0 1\n", 1},
    {"range field overflow 0 1\n", 1},
    {"range field bytes 0 65488\n", 1},
};

static const char *const names[] = {
    "call.request_1",
    "call.request_2",
    "call.request_3",
    "call.request_4",
    "call.request_5",
    "call.request_6",
    "call.request_7",
    "call.request_8",
    "call.request_9",
    "call.request_10",
    "call.request_11",
    "call.request_12",
    "call.request_13",
    "call.request_14",
    "call.request_15",
    "call.request_16",
    "call.asked",
    "call.reply",
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= call_lock_len; position++) {
        bool starts_line = position == 0 || call_lock[position - 1] == '\n';
        if (starts_line && memcmp(call_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_call_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&call_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_call_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&call_library, call_lock, call_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_call_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_STR(test, call_library.name, "call");
    CHECK_EQ_U64(test, call_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, call_library.entry_count, 18);
    CHECK_EQ_U64(test, call_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 call library\n"), 1);
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, snprintf(line, sizeof line, "%zu %s ", index, names[index]) > 0);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("head 18 "), 1);
}

static void t_call_lock_holds_every_range_line_as_often_as_it_applies(ctest_t *test) {
    size_t total = 0;
    for (size_t index = 0; index < sizeof range_lines / sizeof range_lines[0]; index++) {
        CHECK_EQ_U64(test, count_lines(range_lines[index].line), range_lines[index].times);
        total += range_lines[index].times;
    }
    CHECK_EQ_U64(test, total, 88);
}

static void t_call_lock_head_is_the_chain_of_its_hashes(ctest_t *test) {
    uint8_t first[EVCAT_HASH_BYTES];
    uint8_t whole[EVCAT_HASH_BYTES];
    uint8_t beyond[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&call_library, 0, first));
    CHECK(test, evcat_head(&call_library, 18, whole));
    CHECK(test, !evcat_head(&call_library, 19, beyond));
    CHECK(test, memcmp(first, whole, sizeof first) != 0);
}

CTEST_SUITE("call_lock",
            {"call_catalog_layout_holds", t_call_catalog_layout_holds},
            {"call_lock_matches_catalog", t_call_lock_matches_catalog},
            {"call_lock_names_the_library_and_each_entry_once", t_call_lock_names_the_library_and_each_entry_once},
            {"call_lock_holds_every_range_line_as_often_as_it_applies", t_call_lock_holds_every_range_line_as_often_as_it_applies},
            {"call_lock_head_is_the_chain_of_its_hashes", t_call_lock_head_is_the_chain_of_its_hashes})

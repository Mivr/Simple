#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/calendar/calcase_cases.h"

enum { HEADER_BYTES = 32, RECORD_BYTES = 104 };

static size_t records_of(calcase_seed seed) {
    core_str_t log;
    if (!calcase_seed_log(seed, &log) || log.len < HEADER_BYTES || (log.len - HEADER_BYTES) % RECORD_BYTES != 0) {
        return 0;
    }
    return (log.len - HEADER_BYTES) / RECORD_BYTES;
}

static void t_the_empty_seed_has_no_log(ctest_t *test) {
    core_str_t log;
    CHECK(test, !calcase_seed_log(CALCASE_SEED_EMPTY, &log));
}

static void t_every_seed_log_is_a_header_and_whole_records(ctest_t *test) {
    for (int seed = CALCASE_SEED_TYPICAL; seed <= CALCASE_SEED_CONFORMANCE; seed++) {
        CHECK(test, records_of((calcase_seed)seed) > 0);
    }
}

static void t_the_typical_seed_is_the_first_six_hundred_records(ctest_t *test) {
    CHECK_EQ_U64(test, records_of(CALCASE_SEED_TYPICAL), CALCASE_SEED_RECORDS);
}

static void t_a_seed_is_built_again_to_the_same_bytes(ctest_t *test) {
    static char first[65536];
    core_str_t log;
    for (int seed = CALCASE_SEED_NIGHTS; seed <= CALCASE_SEED_CONFORMANCE; seed++) {
        CHECK(test, calcase_seed_log((calcase_seed)seed, &log));
        memcpy(first, log.ptr, log.len);
        CHECK(test, calcase_seed_log(CALCASE_SEED_TYPICAL, &log));
        CHECK(test, calcase_seed_log((calcase_seed)seed, &log));
        CHECK(test, memcmp(first, log.ptr, log.len) == 0);
    }
}

CTEST_SUITE("calcase_seeds",
            {"the_empty_seed_has_no_log", t_the_empty_seed_has_no_log},
            {"every_seed_log_is_a_header_and_whole_records", t_every_seed_log_is_a_header_and_whole_records},
            {"the_typical_seed_is_the_first_six_hundred_records", t_the_typical_seed_is_the_first_six_hundred_records},
            {"a_seed_is_built_again_to_the_same_bytes", t_a_seed_is_built_again_to_the_same_bytes})

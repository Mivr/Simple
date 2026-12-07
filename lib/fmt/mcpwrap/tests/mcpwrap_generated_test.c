#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/fmt/mcpwrap/tests/wrapgen.h"
#include "lib/fmt/mcpwrap/tests/wrapkit.h"

enum { CASES_PER_TEST = 3000 };

typedef struct tally {
    uint64_t compared;
    uint64_t different;
    uint64_t first_different;
    uint64_t routes[3];
    uint64_t bad_ids;
} tally;

static wrapgen generator;

static tally run_cases(uint64_t first_seed) {
    tally counts = {0, 0, UINT64_MAX, {0, 0, 0}, 0};
    wrapkit_section_sizes();
    for (uint64_t seed = first_seed; seed < first_seed + CASES_PER_TEST; seed++) {
        wrapgen_make(&generator, seed);
        wrapkit_verdict verdict = wrapkit_compare(&generator.request);
        counts.compared++;
        counts.routes[wrapkit_routed()]++;
        counts.bad_ids += verdict == WRAPKIT_SAME_BUT_BAD_ID ? 1u : 0u;
        if (verdict == WRAPKIT_DIFFERENT) {
            counts.different++;
            counts.first_different = counts.first_different == UINT64_MAX ? seed : counts.first_different;
        }
    }
    return counts;
}

static void check_tally(ctest_t *test, tally counts, uint64_t calls, uint64_t bad_ids) {
    CHECK_EQ_U64(test, counts.compared, CASES_PER_TEST);
    CHECK_EQ_U64(test, counts.different, 0);
    CHECK_EQ_U64(test, counts.first_different, UINT64_MAX);
    CHECK_EQ_U64(test, counts.routes[MCPWRAP_CALL], calls);
    CHECK_EQ_U64(test, counts.routes[MCPWRAP_ANSWERED], CASES_PER_TEST - calls);
    CHECK_EQ_U64(test, counts.routes[MCPWRAP_FAILED], 0);
    CHECK_EQ_U64(test, counts.bad_ids, bad_ids);
}

static void t_requests_from_seed_1_answer_alike_in_one_and_two_passes(ctest_t *test) {
    check_tally(test, run_cases(1), 396, 84);
}

static void t_requests_from_seed_3001_answer_alike_in_one_and_two_passes(ctest_t *test) {
    check_tally(test, run_cases(3001), 401, 92);
}

static void t_requests_from_seed_6001_answer_alike_in_one_and_two_passes(ctest_t *test) {
    check_tally(test, run_cases(6001), 425, 76);
}

static void t_requests_from_seed_9001_answer_alike_in_one_and_two_passes(ctest_t *test) {
    check_tally(test, run_cases(9001), 423, 70);
}

static void t_requests_from_seed_13001_answer_alike_in_one_and_two_passes(ctest_t *test) {
    check_tally(test, run_cases(13001), 394, 77);
}

CTEST_SUITE("mcpwrap_generated",
            {"requests_from_seed_1_answer_alike_in_one_and_two_passes",
             t_requests_from_seed_1_answer_alike_in_one_and_two_passes},
            {"requests_from_seed_3001_answer_alike_in_one_and_two_passes",
             t_requests_from_seed_3001_answer_alike_in_one_and_two_passes},
            {"requests_from_seed_6001_answer_alike_in_one_and_two_passes",
             t_requests_from_seed_6001_answer_alike_in_one_and_two_passes},
            {"requests_from_seed_9001_answer_alike_in_one_and_two_passes",
             t_requests_from_seed_9001_answer_alike_in_one_and_two_passes},
            {"requests_from_seed_13001_answer_alike_in_one_and_two_passes",
             t_requests_from_seed_13001_answer_alike_in_one_and_two_passes})

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/tests/declare_bench.h"

enum { WAIT_TICKS = 60, TOOLS = 3, BEYOND_TICKS = 130 };

static declare_progress edited;

static void accept_all(ctest_t *test) {
    for (uint16_t row = 0; row < TOOLS; row++) CHECK_EQ_I64(test, bench_verdict(DECLARE_TOOL, row, ENDPOINTS_ACCEPTED), EVTEST_OK);
}

static void t_an_accepted_verdict_marks_the_row_accepted(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK_EQ_I64(test, bench_verdict(DECLARE_TOOL, 1, ENDPOINTS_ACCEPTED), EVTEST_OK);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 1)->accepted, 1);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 1)->seen, 1);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->accepted, 0);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->seen, 0);
}

static void t_a_verdict_it_does_not_know_leaves_the_row_unaccepted(ctest_t *test) {
    const uint8_t unknown[] = {0, 7, 100, UINT8_MAX};
    for (uint32_t pick = 0; pick < sizeof unknown; pick++) {
        CHECK(test, bench_begin(BENCH_SMALL));
        for (uint16_t row = 0; row < TOOLS; row++) CHECK_EQ_I64(test, bench_verdict(DECLARE_TOOL, row, unknown[pick]), EVTEST_OK);
        CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->accepted, 0);
        CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->seen, 1);
        CHECK(test, bench_silent(BEYOND_TICKS));
        CHECK_EQ_I64(test, declare_bench_start(2), EVTEST_OK);
        CHECK_EQ_U64(test, bench_sent(), TOOLS);
        CHECK(test, bench_row_matches(0, DECLARE_TOOL, 0));
    }
}

static void t_a_verdict_that_refuses_is_not_sent_again_before_a_start(ctest_t *test) {
    for (uint8_t verdict = ENDPOINTS_NOT_FRONT; verdict <= ENDPOINTS_MALFORMED; verdict++) {
        CHECK(test, bench_begin(BENCH_SMALL));
        CHECK_EQ_I64(test, bench_verdict(DECLARE_TOOL, 2, verdict), EVTEST_OK);
        CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 2)->accepted, 0);
        CHECK(test, bench_silent(1));
    }
}

static void t_an_accepted_row_is_not_sent_after_a_start(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    accept_all(test);
    CHECK_EQ_I64(test, declare_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), 0);
    CHECK(test, bench_silent(BEYOND_TICKS));
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->accepted, 1);
}

static void t_a_row_not_accepted_is_sent_again_after_every_start(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK_EQ_U64(test, bench_sent(), TOOLS);
    CHECK_EQ_I64(test, bench_verdict(DECLARE_TOOL, 1, ENDPOINTS_ACCEPTED), EVTEST_OK);
    for (uint64_t starts = 2; starts <= 4; starts++) {
        CHECK_EQ_I64(test, declare_bench_start(starts), EVTEST_OK);
        CHECK_EQ_U64(test, bench_sent(), 2);
        CHECK(test, bench_row_is(0, DECLARE_TOOL, 0));
        CHECK(test, bench_row_is(1, DECLARE_TOOL, 2));
    }
}

static void t_an_accepted_row_whose_hash_changed_is_sent_again(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    accept_all(test);
    memcpy(&edited, bench_progress(), sizeof edited);
    edited.rows[1].hash[0] = (uint8_t)(edited.rows[1].hash[0] ^ 1u);
    CHECK_EQ_I64(test, evtest_kit_preset(declare_bench_kit(), "declare.progress", &edited, sizeof edited), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), 1);
    CHECK(test, bench_row_matches(0, DECLARE_TOOL, 1));
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 1)->accepted, 0);
}

static void t_the_start_clears_every_wait_and_keeps_what_was_accepted(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK_EQ_I64(test, bench_verdict(DECLARE_TOOL, 0, ENDPOINTS_ACCEPTED), EVTEST_OK);
    CHECK_EQ_I64(test, bench_verdict(DECLARE_TOOL, 1, ENDPOINTS_NAME_TAKEN), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->seen, 0);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 1)->accepted, 0);
    CHECK_EQ_U64(test, bench_waiting(), 2);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->current, 0);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->accepted, 1);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->sent, 1);
}

CTEST_SUITE("declare_verdict",
            {"an_accepted_verdict_marks_the_row_accepted", t_an_accepted_verdict_marks_the_row_accepted},
            {"a_verdict_it_does_not_know_leaves_the_row_unaccepted", t_a_verdict_it_does_not_know_leaves_the_row_unaccepted},
            {"a_verdict_that_refuses_is_not_sent_again_before_a_start", t_a_verdict_that_refuses_is_not_sent_again_before_a_start},
            {"an_accepted_row_is_not_sent_after_a_start", t_an_accepted_row_is_not_sent_after_a_start},
            {"a_row_not_accepted_is_sent_again_after_every_start", t_a_row_not_accepted_is_sent_again_after_every_start},
            {"an_accepted_row_whose_hash_changed_is_sent_again", t_an_accepted_row_whose_hash_changed_is_sent_again},
            {"the_start_clears_every_wait_and_keeps_what_was_accepted", t_the_start_clears_every_wait_and_keeps_what_was_accepted})

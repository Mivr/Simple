#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/tests/outcall_bench.h"

static outcall_calls before;

static bool preset_blobs(const outcall_blobs *image) {
    return evtest_kit_preset(outcall_bench_kit(), "outcall.blobs", image, sizeof *image) == EVTEST_OK;
}

static uint32_t total_blobs(void) {
    uint32_t total = 0;
    for (uint32_t outcome = 0; outcome < OUTCALL_BLOB_OUTCOMES; outcome++) total += outcall_bench_blobs()->by_outcome[outcome];
    return total;
}

static void stored_in(ctest_t *test, uint16_t system, uint8_t source, uint8_t outcome) {
    io_blob_stored stored = outcall_bench_stored_of(system, source, outcome);
    CHECK_EQ_I64(test, outcall_bench_stored(&stored, outcall_bench_t0), EVTEST_OK);
}

static void stored_raw(ctest_t *test, uint16_t system, uint8_t source, uint8_t outcome) {
    io_blob_stored stored = outcall_bench_stored_of(system, source, outcome);
    CHECK_EQ_I64(test, outcall_bench_step_stored(OUTCALL_BENCH_STORED, &stored, sizeof stored, outcall_bench_t0), EVTEST_OK);
}

static void fold_stored(ctest_t *test, const io_blob_stored *stored) {
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_STORED, stored, sizeof *stored, INT64_MIN), EVTEST_OK);
}

static void t_the_blob_count_follows_each_outcome(ctest_t *test) {
    CHECK(test, outcall_bench_open());
    CHECK_EQ_U64(test, outcall_bench_blobs()->system, OUTCALL_BENCH_SYSTEM);
    for (uint8_t outcome = 0; outcome < OUTCALL_BLOB_OUTCOMES; outcome++) {
        for (uint8_t again = 0; again <= outcome; again++) stored_in(test, OUTCALL_BENCH_SYSTEM, 1, outcome);
    }
    for (uint32_t outcome = 0; outcome < OUTCALL_BLOB_OUTCOMES; outcome++) {
        CHECK_EQ_U64(test, outcall_bench_blobs()->by_outcome[outcome], outcome + 1u);
    }
    CHECK_EQ_U64(test, outcall_bench_blobs()->system, OUTCALL_BENCH_SYSTEM);
}

static void t_a_blob_of_another_system_or_source_changes_nothing(ctest_t *test) {
    CHECK(test, outcall_bench_open());
    stored_in(test, OUTCALL_BENCH_SYSTEM + 1u, 1, 0);
    stored_in(test, OUTCALL_BENCH_SYSTEM, 2, 0);
    stored_raw(test, OUTCALL_BENCH_SYSTEM, 0, 1);
    stored_raw(test, 0, 1, 0);
    CHECK_EQ_U64(test, total_blobs(), 0);
    stored_in(test, OUTCALL_BENCH_SYSTEM, 1, 0);
    CHECK_EQ_U64(test, total_blobs(), 1);
}

static void t_stored_blob_counts_saturate(ctest_t *test) {
    outcall_blobs image;
    CHECK(test, outcall_bench_open());
    memset(&image, 0, sizeof image);
    image.system = OUTCALL_BENCH_SYSTEM;
    for (uint32_t outcome = 0; outcome < OUTCALL_BLOB_OUTCOMES; outcome++) image.by_outcome[outcome] = UINT32_MAX - 1u;
    CHECK(test, preset_blobs(&image));
    for (uint8_t outcome = 0; outcome < OUTCALL_BLOB_OUTCOMES; outcome++) {
        stored_in(test, OUTCALL_BENCH_SYSTEM, 1, outcome);
        stored_in(test, OUTCALL_BENCH_SYSTEM, 1, outcome);
        stored_in(test, OUTCALL_BENCH_SYSTEM, 1, outcome);
        CHECK_EQ_U64(test, outcall_bench_blobs()->by_outcome[outcome], UINT32_MAX);
    }
}

static void t_a_stored_blob_with_extreme_fields_is_counted_or_ignored(ctest_t *test) {
    io_blob_stored stored = outcall_bench_stored_of(OUTCALL_BENCH_SYSTEM, 1, 0);
    CHECK(test, outcall_bench_open());
    CHECK_EQ_I64(test, outcall_bench_start(1, outcall_bench_t0), EVTEST_OK);
    stored.stream = UINT64_MAX;
    stored.bytes = UINT64_MAX;
    memset(stored.reserved, UINT8_MAX, sizeof stored.reserved);
    fold_stored(test, &stored);
    CHECK_EQ_U64(test, outcall_bench_blobs()->by_outcome[0], 1);
    stored.outcome = OUTCALL_BLOB_OUTCOMES;
    fold_stored(test, &stored);
    stored.outcome = UINT8_MAX;
    fold_stored(test, &stored);
    stored.outcome = 0;
    stored.system = UINT16_MAX;
    fold_stored(test, &stored);
    stored.system = OUTCALL_BENCH_SYSTEM;
    stored.source = UINT8_MAX;
    fold_stored(test, &stored);
    CHECK_EQ_U64(test, total_blobs(), 1);
}

static void t_a_blob_answer_emits_nothing_and_leaves_the_calls_alone(ctest_t *test) {
    CHECK(test, outcall_bench_open());
    CHECK_EQ_I64(test, outcall_bench_want(1, 1), EVTEST_OK);
    before = *outcall_bench_calls();
    stored_in(test, OUTCALL_BENCH_SYSTEM, 1, 0);
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 0);
    CHECK(test, memcmp(&before, outcall_bench_calls(), sizeof before) == 0);
}

static void t_an_unset_system_counts_no_blob(ctest_t *test) {
    outcall_blobs image;
    CHECK(test, outcall_bench_open());
    memset(&image, 0, sizeof image);
    CHECK(test, preset_blobs(&image));
    stored_in(test, 1, 1, 0);
    stored_raw(test, 0, 1, 0);
    CHECK_EQ_U64(test, total_blobs(), 0);
}

CTEST_SUITE("outcall_blobs", {"the_blob_count_follows_each_outcome", t_the_blob_count_follows_each_outcome},
            {"a_blob_of_another_system_or_source_changes_nothing",
             t_a_blob_of_another_system_or_source_changes_nothing},
            {"stored_blob_counts_saturate", t_stored_blob_counts_saturate},
            {"a_stored_blob_with_extreme_fields_is_counted_or_ignored",
             t_a_stored_blob_with_extreme_fields_is_counted_or_ignored},
            {"a_blob_answer_emits_nothing_and_leaves_the_calls_alone",
             t_a_blob_answer_emits_nothing_and_leaves_the_calls_alone},
            {"an_unset_system_counts_no_blob", t_an_unset_system_counts_no_blob})

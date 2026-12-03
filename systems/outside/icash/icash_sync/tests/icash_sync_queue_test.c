#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

static icash_sync_sync image;

static const icash_sync_sync *state(void) {
    return bench_sync();
}

static void load(void) {
    image = *bench_sync();
}

static bool save(void) {
    return bench_preset(&image);
}

static void t_a_fetched_receipt_leaves_the_queue_and_is_remembered(ctest_t *test) {
    const uint32_t ids[] = {610, 611};
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    icash_done done = bench_done(ICASH_ANSWER_DATA, 0, 0);
    arg.item_id = 610;
    CHECK(test, bench_reset() && bench_queued(ICASH_LISTING_COMPLETED, ids, 2, 0));
    CHECK(test, bench_in_flight(ICASH_OP_RECEIPT, &arg));
    load();
    image.head_attempts = 2;
    done.status = MONEY_RECEIPT_COMPLETE;
    CHECK(test, save() && bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), 1);
    CHECK_EQ_U64(test, icash_sync_queue_head(state()), 611);
    CHECK_EQ_U64(test, state()->fetched[0].receipt, 610);
    CHECK_EQ_U64(test, state()->fetched[0].status, MONEY_RECEIPT_COMPLETE);
    CHECK_EQ_U64(test, state()->head_attempts, 0);
}

static void t_queued_appends_new_ids_only(ctest_t *test) {
    const uint32_t first[] = {501, 502};
    const uint32_t again[] = {502, 503};
    CHECK(test, bench_reset() && bench_queued(ICASH_LISTING_OPEN, first, 2, 0));
    CHECK(test, bench_queued(ICASH_LISTING_OPEN, again, 2, 0));
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), 3);
    CHECK_EQ_U64(test, icash_sync_queue_head(state()), 501);
    CHECK_EQ_U64(test, state()->pass_overflow, 0);
}

static void t_an_overflow_of_a_completed_pass_marks_the_pass(ctest_t *test) {
    const uint32_t ids[] = {901};
    CHECK(test, bench_reset() && bench_queued(ICASH_LISTING_OPEN, ids, 1, 1));
    CHECK_EQ_U64(test, state()->pass_overflow, 0);
    CHECK(test, bench_queued(ICASH_LISTING_COMPLETED, ids, 1, 1));
    CHECK_EQ_U64(test, state()->pass_overflow, 1);
}

static void t_a_full_queue_drops_ids_and_marks_the_pass(ctest_t *test) {
    const uint32_t ids[] = {70001, 70002};
    bool all = true;
    CHECK(test, bench_reset());
    for (uint32_t index = 0; index < ICASH_SYNC_QUEUE_CAP - 1u; index++) {
        uint32_t receipt = index + 1u;
        all = bench_queued(ICASH_LISTING_OPEN, &receipt, 1, 0) && all;
    }
    CHECK(test, all);
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), ICASH_SYNC_QUEUE_CAP - 1u);
    CHECK(test, bench_queued(ICASH_LISTING_COMPLETED, ids, 2, 0));
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), ICASH_SYNC_QUEUE_CAP);
    CHECK(test, !icash_sync_needs_fetch(state(), bench_money(), 70001, MONEY_RECEIPT_COMPLETE));
    CHECK(test, icash_sync_needs_fetch(state(), bench_money(), 70002, MONEY_RECEIPT_COMPLETE));
    CHECK_EQ_U64(test, state()->pass_overflow, 1);
}

CTEST_SUITE("icash_sync_queue",
            {"a_fetched_receipt_leaves_the_queue_and_is_remembered", t_a_fetched_receipt_leaves_the_queue_and_is_remembered},
            {"queued_appends_new_ids_only", t_queued_appends_new_ids_only},
            {"an_overflow_of_a_completed_pass_marks_the_pass", t_an_overflow_of_a_completed_pass_marks_the_pass},
            {"a_full_queue_drops_ids_and_marks_the_pass", t_a_full_queue_drops_ids_and_marks_the_pass})

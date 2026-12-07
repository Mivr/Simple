#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_bench.h"

static labourwatch_raises before;
static uint8_t finding[NOTIFY_SUBJECT_BYTES];

static bool short_rest_open(void) {
    bench_finding(BENCH_BEN, "2026-11-21", CONTRACTS_RULE_REST_SHORT, finding);
    return labourwatch_bench_scene() && bench_short_rest();
}

static int64_t later(void) {
    return bench_noon("2026-11-24");
}

static void keep_before(void) {
    memcpy(&before, bench_raises(), sizeof before);
}

static bool unchanged(void) {
    return memcmp(&before, bench_raises(), sizeof before) == 0;
}

static void t_a_first_reply_for_an_open_request_is_answered(ctest_t *test) {
    CHECK(test, short_rest_open());
    CHECK_EQ_I64(test, labourwatch_bench_tick(later()), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK(test, labourwatch_raised(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK(test, !labourwatch_waiting(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK_EQ_U64(test, labourwatch_raised_count(bench_raises()), 1);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    CHECK(test, short_rest_open());
    CHECK_EQ_I64(test, labourwatch_bench_tick(later()), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    keep_before();
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_rejected(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK_EQ_I64(test, bench_fold_refused(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK(test, unchanged());
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    uint8_t night[NOTIFY_SUBJECT_BYTES];
    bench_day_of("2026-11-12", night);
    CHECK(test, short_rest_open());
    keep_before();
    CHECK_EQ_I64(test, labourwatch_bench_rejected(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK_EQ_I64(test, bench_fold_refused(NOTIFY_KIND_COVERAGE, night), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_COVERAGE, night), EVTEST_OK);
    CHECK(test, labourwatch_raised(bench_raises(), NOTIFY_KIND_COVERAGE, night));
    CHECK_EQ_I64(test, labourwatch_bench_tick(later()), EVTEST_OK);
    CHECK(test, labourwatch_bench_raised_about(NOTIFY_KIND_LABOUR_FINDING, finding));
}

static void t_a_reply_it_does_not_know_still_completes_the_conversation(ctest_t *test) {
    uint8_t stray[NOTIFY_SUBJECT_BYTES];
    CHECK(test, short_rest_open());
    memcpy(stray, finding, sizeof stray);
    stray[NOTIFY_SUBJECT_BYTES - 1u] = 1;
    CHECK_EQ_I64(test, labourwatch_bench_tick(later()), EVTEST_OK);
    keep_before();
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_PAYMENT_OVERDUE, finding), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_rejected(NOTIFY_KIND_INVOICE_UNPAID, finding), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_LABOUR_FINDING, stray), EVTEST_OK);
    CHECK_EQ_U64(test, bench_raises()->n_ignored, 1);
    CHECK_EQ_U64(test, labourwatch_raised_count(bench_raises()), 0);
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK(test, labourwatch_raised(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK(test, !labourwatch_waiting(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
}

static void t_a_reply_after_a_stored_answer_is_not_answered(ctest_t *test) {
    _Alignas(8) unsigned char packed[sizeof(notify_opened) + 4];
    notify_opened opened = {.kind = NOTIFY_KIND_LABOUR_FINDING, .title_bytes = 4};
    CHECK(test, short_rest_open());
    memcpy(opened.subject, finding, sizeof finding);
    memcpy(packed, &opened, sizeof opened);
    memcpy(packed + sizeof opened, "Done", 4);
    CHECK_EQ_I64(test, labourwatch_bench_fold(VENUE_FOREIGN_NOTIFY_OPENED, packed, sizeof packed, true), EVTEST_OK);
    keep_before();
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, labourwatch_bench_tick(later()), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
}

static void t_a_full_pending_table_raises_nothing_more(ctest_t *test) {
    uint8_t night[NOTIFY_SUBJECT_BYTES];
    CHECK(test, short_rest_open());
    for (uint32_t slot = 0; slot < LABOURWATCH_PENDING_CAP; slot++) {
        labourwatch_day_subject(labourwatch_bench_day("2026-01-01") + (int32_t)slot, night);
        CHECK_EQ_I64(test, bench_fold_raise(NOTIFY_KIND_COVERAGE, night), EVTEST_OK);
    }
    CHECK_EQ_I64(test, labourwatch_bench_tick(later()), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
    CHECK_EQ_I64(test, bench_fold_raise(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK_EQ_U64(test, bench_raises()->n_pending_full, 1);
    labourwatch_day_subject(labourwatch_bench_day("2026-01-01"), night);
    CHECK_EQ_I64(test, labourwatch_bench_rejected(NOTIFY_KIND_COVERAGE, night), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_tick(later() + 60), EVTEST_OK);
    CHECK(test, labourwatch_bench_raised_about(NOTIFY_KIND_LABOUR_FINDING, finding));
}

CTEST_SUITE("labourwatch_reply",
            {"a_first_reply_for_an_open_request_is_answered", t_a_first_reply_for_an_open_request_is_answered},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"a_reply_it_does_not_know_still_completes_the_conversation",
             t_a_reply_it_does_not_know_still_completes_the_conversation},
            {"a_reply_after_a_stored_answer_is_not_answered", t_a_reply_after_a_stored_answer_is_not_answered},
            {"a_full_pending_table_raises_nothing_more", t_a_full_pending_table_raises_nothing_more})

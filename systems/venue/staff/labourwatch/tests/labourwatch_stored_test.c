#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_bench.h"

enum { STRAY_SEQ = 777 };

static labourwatch_raises kept;
static labourwatch_raises world;
static uint8_t finding[NOTIFY_SUBJECT_BYTES];

static bool short_rest_open(void) {
    bench_finding(BENCH_BEN, "2026-11-21", CONTRACTS_RULE_REST_SHORT, finding);
    return labourwatch_bench_scene() && bench_short_rest();
}

static int64_t later(void) {
    return bench_noon("2026-11-24");
}

static void keep(void) {
    memcpy(&kept, bench_raises(), sizeof kept);
}

static bool same_as_kept(void) {
    return memcmp(&kept, bench_raises(), sizeof kept) == 0;
}

static bool preset_world(void) {
    return evtest_kit_preset(labourwatch_bench_kit(), "staff.labourwatch_raises", &world, sizeof world) == EVTEST_OK;
}

static void fill_world(uint32_t count) {
    memset(&world, 0, sizeof world);
    for (uint32_t index = 0; index < LABOURWATCH_RAISED_CAP; index++) {
        world.raised[index].kind = NOTIFY_KIND_COVERAGE;
        labourwatch_day_subject((int32_t)(index + 1u), world.raised[index].subject);
    }
    for (uint32_t slot = 0; slot < LABOURWATCH_PENDING_CAP; slot++) {
        world.pending[slot] = (labourwatch_pending){.seq = slot + 1u, .used = 1};
        world.pending[slot].pair.kind = NOTIFY_KIND_SCHEDULE_UNAPPROVED;
        labourwatch_day_subject((int32_t)(slot + 1u), world.pending[slot].pair.subject);
    }
    world.n_raised = count;
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    uint8_t night[NOTIFY_SUBJECT_BYTES];
    bench_day_of("2026-11-19", night);
    CHECK(test, short_rest_open() && bench_unstaffed_final_night());
    CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-11-25")), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-11-25") + 60), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_rejected(NOTIFY_KIND_COVERAGE, night), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-11-25") + 120), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_refusal(bench_seq_of(VENUE_FOREIGN_NOTIFY_RAISE), BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_I64(test, bench_fold_raise(NOTIFY_KIND_COVERAGE, night), EVTEST_OK);
    keep();
    CHECK_EQ_I64(test, evtest_kit_refold(labourwatch_bench_kit()), EVTEST_OK);
    CHECK(test, same_as_kept());
    CHECK(test, labourwatch_raised(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK(test, labourwatch_waiting(bench_raises(), NOTIFY_KIND_COVERAGE, night));
}

static bool fold_strays(void) {
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    bool folded = true;
    memcpy(subject, finding, sizeof subject);
    subject[LABOURWATCH_FINDING_BYTES] = 1;
    folded = bench_fold_raise(NOTIFY_KIND_LABOUR_FINDING, subject) == EVTEST_OK && folded;
    folded = labourwatch_bench_opened(NOTIFY_KIND_LABOUR_FINDING, subject) == EVTEST_OK && folded;
    bench_day_of("2026-11-19", subject);
    subject[LABOURWATCH_DAY_BYTES] = 0xFF;
    folded = labourwatch_bench_rejected(NOTIFY_KIND_COVERAGE, subject) == EVTEST_OK && folded;
    folded = bench_fold_refused(NOTIFY_KIND_SCHEDULE_UNAPPROVED, subject) == EVTEST_OK && folded;
    return labourwatch_bench_opened(NOTIFY_KIND_CARD_GAP, finding) == EVTEST_OK && folded;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    CHECK(test, short_rest_open());
    fill_world(LABOURWATCH_RAISED_CAP);
    CHECK(test, preset_world());
    keep();
    CHECK(test, fold_strays());
    CHECK_EQ_U64(test, bench_raises()->n_ignored, 4);
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK_EQ_U64(test, bench_raises()->n_raised_full, 1);
    CHECK_EQ_I64(test, bench_fold_raise(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK_EQ_U64(test, bench_raises()->n_pending_full, 1);
    kept.n_ignored = 4;
    kept.n_raised_full = 1;
    kept.n_pending_full = 1;
    CHECK(test, same_as_kept());
    CHECK_EQ_I64(test, labourwatch_bench_tick(later()), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
}

static void t_append_on_a_stored_raised_count_past_the_limit_is_refused(ctest_t *test) {
    CHECK(test, short_rest_open());
    fill_world(UINT32_MAX);
    memset(world.pending, 0, sizeof world.pending);
    world.raised[LABOURWATCH_RAISED_CAP - 1u].kind = NOTIFY_KIND_LABOUR_FINDING;
    memcpy(world.raised[LABOURWATCH_RAISED_CAP - 1u].subject, finding, sizeof finding);
    CHECK(test, preset_world());
    CHECK_EQ_U64(test, labourwatch_raised_count(bench_raises()), LABOURWATCH_RAISED_CAP);
    CHECK(test, labourwatch_raised(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK_EQ_I64(test, labourwatch_bench_tick(later()), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
    keep();
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_SCHEDULE_UNAPPROVED, world.raised[0].subject), EVTEST_OK);
    kept.n_raised_full = 1;
    CHECK(test, same_as_kept());
}

static void t_counts_saturate_at_the_top_of_their_type(ctest_t *test) {
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    CHECK(test, short_rest_open());
    fill_world(LABOURWATCH_RAISED_CAP);
    world.n_ignored = UINT32_MAX;
    world.n_raised_full = UINT32_MAX;
    world.n_pending_full = UINT32_MAX;
    CHECK(test, preset_world());
    memset(subject, 0xFF, sizeof subject);
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_COVERAGE, subject), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK_EQ_I64(test, bench_fold_raise(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK(test, memcmp(&world, bench_raises(), sizeof world) == 0);
}

static void t_a_stored_pending_of_a_bad_pair_answers_no_refusal(ctest_t *test) {
    CHECK(test, short_rest_open());
    memset(&world, 0, sizeof world);
    world.pending[3] = (labourwatch_pending){.seq = STRAY_SEQ, .used = 1};
    world.pending[3].pair.kind = NOTIFY_KIND_COVERAGE;
    memset(world.pending[3].pair.subject, 0xFF, NOTIFY_SUBJECT_BYTES);
    world.pending[4] = (labourwatch_pending){.seq = STRAY_SEQ + 1u, .used = 1};
    world.pending[4].pair.kind = NOTIFY_KIND_PAYMENT_OVERDUE;
    world.pending[5] = (labourwatch_pending){.seq = STRAY_SEQ + 2u, .used = 0};
    world.pending[5].pair.kind = NOTIFY_KIND_COVERAGE;
    CHECK(test, preset_world());
    for (uint64_t seq = STRAY_SEQ; seq <= STRAY_SEQ + 2u; seq++) {
        CHECK_EQ_I64(test, labourwatch_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
        CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
    }
}

static void t_a_stored_used_mark_of_any_value_holds_its_slot(ctest_t *test) {
    CHECK(test, short_rest_open());
    memset(&world, 0, sizeof world);
    world.pending[0] = (labourwatch_pending){.seq = STRAY_SEQ, .used = UINT32_MAX};
    world.pending[0].pair.kind = NOTIFY_KIND_LABOUR_FINDING;
    memcpy(world.pending[0].pair.subject, finding, sizeof finding);
    CHECK(test, preset_world());
    CHECK(test, labourwatch_waiting(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK_EQ_I64(test, labourwatch_bench_tick(later()), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
    CHECK_EQ_I64(test, labourwatch_bench_refusal(STRAY_SEQ, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_count(STAFF_RAISE_REFUSED), 1);
    CHECK(test, !labourwatch_waiting(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
}

static void t_a_refusal_naming_seq_zero_answers_nothing(ctest_t *test) {
    CHECK(test, short_rest_open());
    memset(&world, 0, sizeof world);
    world.pending[0] = (labourwatch_pending){.seq = 0, .used = 1};
    world.pending[0].pair.kind = NOTIFY_KIND_LABOUR_FINDING;
    memcpy(world.pending[0].pair.subject, finding, sizeof finding);
    CHECK(test, preset_world());
    CHECK_EQ_I64(test, labourwatch_bench_refusal(0, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
    CHECK(test, labourwatch_waiting(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
}

CTEST_SUITE("labourwatch_stored",
            {"refold_gives_the_same_state", t_refold_gives_the_same_state},
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"append_on_a_stored_raised_count_past_the_limit_is_refused",
             t_append_on_a_stored_raised_count_past_the_limit_is_refused},
            {"counts_saturate_at_the_top_of_their_type", t_counts_saturate_at_the_top_of_their_type},
            {"a_stored_pending_of_a_bad_pair_answers_no_refusal", t_a_stored_pending_of_a_bad_pair_answers_no_refusal},
            {"a_stored_used_mark_of_any_value_holds_its_slot", t_a_stored_used_mark_of_any_value_holds_its_slot},
            {"a_refusal_naming_seq_zero_answers_nothing", t_a_refusal_naming_seq_zero_answers_nothing})

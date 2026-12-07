#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_bench.h"

enum { NEVER_SEQ = 999999 };

static labourwatch_raises before;
static uint8_t finding[NOTIFY_SUBJECT_BYTES];

static bool short_rest_open(void) {
    bench_finding(BENCH_BEN, "2026-11-21", CONTRACTS_RULE_REST_SHORT, finding);
    return labourwatch_bench_scene() && bench_short_rest();
}

static int64_t later(void) {
    return bench_noon("2026-11-24");
}

static uint64_t raise_seq_at(int64_t now_s) {
    if (labourwatch_bench_tick(now_s) != EVTEST_OK) return 0;
    return bench_seq_of(VENUE_FOREIGN_NOTIFY_RAISE);
}

static bool only_refused_about(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    staff_raise_refusal refused;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t zero[sizeof refused.reserved] = {0};
    if (labourwatch_bench_total() != 1 || !labourwatch_bench_output(STAFF_RAISE_REFUSED, 0, &head, &payload)) return false;
    memcpy(&refused, payload, sizeof refused);
    if (memcmp(refused.reserved, zero, sizeof zero) != 0) return false;
    return refused.kind == kind && memcmp(refused.subject, subject, NOTIFY_SUBJECT_BYTES) == 0;
}

static void keep_before(void) {
    memcpy(&before, bench_raises(), sizeof before);
}

static bool unchanged(void) {
    return memcmp(&before, bench_raises(), sizeof before) == 0;
}

static void t_raises_at_most_one_per_tick(ctest_t *test) {
    CHECK(test, short_rest_open() && bench_unstaffed_final_night());
    CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-11-25")), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 1);
    CHECK(test, labourwatch_bench_raised_about(NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-11-25") + 60), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 1);
    CHECK_EQ_U64(test, labourwatch_bench_count(VENUE_FOREIGN_NOTIFY_RAISE), 1);
    CHECK(test, bench_titled("Schedule 2026-12 not approved"));
}

static void t_pending_raise_is_not_repeated(ctest_t *test) {
    CHECK(test, short_rest_open());
    CHECK_EQ_I64(test, labourwatch_bench_tick(later()), EVTEST_OK);
    CHECK(test, labourwatch_waiting(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK(test, !labourwatch_raised(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK_EQ_I64(test, labourwatch_bench_tick(later() + 60), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
}

static void t_a_rejected_raise_is_raised_again_later_while_the_finding_holds(ctest_t *test) {
    CHECK(test, short_rest_open());
    CHECK_EQ_I64(test, labourwatch_bench_tick(later()), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_rejected(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK(test, !labourwatch_waiting(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK(test, !labourwatch_raised(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK_EQ_I64(test, labourwatch_bench_tick(later() + 60), EVTEST_OK);
    CHECK(test, labourwatch_bench_raised_about(NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK_EQ_I64(test, labourwatch_bench_rejected(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-12-06")), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    uint64_t seq;
    CHECK(test, short_rest_open());
    seq = raise_seq_at(later());
    CHECK(test, seq != 0);
    CHECK_EQ_I64(test, labourwatch_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, only_refused_about(NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK_EQ_U64(test, labourwatch_bench_count(VENUE_FOREIGN_NOTIFY_RAISE), 0);
    CHECK(test, !labourwatch_waiting(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK_EQ_I64(test, labourwatch_bench_tick(later() + 60), EVTEST_OK);
    CHECK(test, labourwatch_bench_raised_about(NOTIFY_KIND_LABOUR_FINDING, finding));
}

static void t_a_refusal_routed_back_forwards_nothing(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, short_rest_open());
    CHECK_EQ_I64(test, labourwatch_bench_refusal(raise_seq_at(later()), BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 1);
    CHECK(test, evtest_output(&labourwatch_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, STAFF_RAISE_REFUSED);
    CHECK(test, head.kind / EV_SCOPE_KINDS == STAFF_SCOPE);
    CHECK(test, staff_raise_refused_entry.border == EV_INTERNAL);
}

static void t_the_book_remembers_the_seq_of_its_own_notify_raise(ctest_t *test) {
    uint64_t seq;
    const labourwatch_pending *pending = NULL;
    CHECK(test, short_rest_open());
    seq = raise_seq_at(later());
    CHECK(test, seq != 0);
    for (uint32_t slot = 0; slot < LABOURWATCH_PENDING_CAP; slot++) {
        if (bench_raises()->pending[slot].used != 0) pending = &bench_raises()->pending[slot];
    }
    CHECK(test, pending != NULL);
    if (pending == NULL) return;
    CHECK_EQ_U64(test, pending->seq, seq);
    CHECK_EQ_U64(test, pending->pair.kind, NOTIFY_KIND_LABOUR_FINDING);
    CHECK(test, memcmp(pending->pair.subject, finding, sizeof finding) == 0);
}

static void t_a_second_refusal_for_the_same_forward_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, short_rest_open());
    seq = raise_seq_at(later());
    CHECK_EQ_I64(test, labourwatch_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 1);
    CHECK_EQ_I64(test, labourwatch_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
}

static void t_a_refusal_for_a_request_never_forwarded_answers_nothing(ctest_t *test) {
    CHECK(test, short_rest_open());
    CHECK(test, raise_seq_at(later()) != 0);
    keep_before();
    CHECK_EQ_I64(test, labourwatch_bench_refusal(NEVER_SEQ, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
    CHECK_EQ_I64(test, labourwatch_bench_refusal(0, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
    CHECK(test, unchanged());
}

static void t_a_refusal_from_another_system_number_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, short_rest_open());
    seq = raise_seq_at(later());
    keep_before();
    CHECK_EQ_I64(test, labourwatch_bench_refusal(seq, BENCH_OTHER_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
    CHECK(test, unchanged());
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, short_rest_open());
    keep_before();
    labourwatch_bench_refusing(true);
    CHECK_EQ_I64(test, labourwatch_bench_tick(later()), EVTEST_REFUSED);
    labourwatch_bench_refusing(false);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 1);
    CHECK(test, evtest_output(&labourwatch_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, EV_KIND_STEP_REFUSED);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, labourwatch_bench_tick(later() + 60), EVTEST_OK);
    CHECK(test, labourwatch_bench_raised_about(NOTIFY_KIND_LABOUR_FINDING, finding));
}

CTEST_SUITE("labourwatch_raise",
            {"raises_at_most_one_per_tick", t_raises_at_most_one_per_tick},
            {"pending_raise_is_not_repeated", t_pending_raise_is_not_repeated},
            {"a_rejected_raise_is_raised_again_later_while_the_finding_holds",
             t_a_rejected_raise_is_raised_again_later_while_the_finding_holds},
            {"a_refusal_routed_back_is_answered", t_a_refusal_routed_back_is_answered},
            {"a_refusal_routed_back_forwards_nothing", t_a_refusal_routed_back_forwards_nothing},
            {"the_book_remembers_the_seq_of_its_own_notify_raise", t_the_book_remembers_the_seq_of_its_own_notify_raise},
            {"a_second_refusal_for_the_same_forward_answers_nothing",
             t_a_second_refusal_for_the_same_forward_answers_nothing},
            {"a_refusal_for_a_request_never_forwarded_answers_nothing",
             t_a_refusal_for_a_request_never_forwarded_answers_nothing},
            {"a_refusal_from_another_system_number_answers_nothing",
             t_a_refusal_from_another_system_number_answers_nothing},
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open})

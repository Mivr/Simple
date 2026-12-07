#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum {
    NOON = BENCH_NOON,
    HOUR = BENCH_HOUR,
    DAY = BENCH_DAY,
    MINUTE = BENCH_MINUTE,
    NEVER_SEQ = 999999,
    OTHER_SYSTEM = BENCH_SYSTEM + 1,
    QUIET = 100000
};

typedef struct trouble {
    uint32_t calls;
    uint32_t raises;
    uint32_t refused;
    int64_t first_raise_utc;
    uint64_t raise_seq;
} trouble;

static trouble seen;
static uint8_t answer_outcome = OUTCALL_OUTCOME_UNREACHABLE;
static viva_sync_sync image;
static viva_sync_sync before;

static const viva_sync_sync *state(void) {
    return viva_sync_bench_sync();
}

static bool open_failing(uint8_t outcome) {
    memset(&seen, 0, sizeof seen);
    answer_outcome = outcome;
    return viva_sync_bench_reset();
}

static void note_raise(void) {
    uint64_t seq = viva_sync_bench_output_seq(OUTSIDE_FOREIGN_NOTIFY_RAISE);
    if (seq == 0) return;
    seen.raises++;
    seen.raise_seq = seq;
    if (seen.first_raise_utc == 0) seen.first_raise_utc = bench_now();
    (void)viva_sync_bench_opened(state()->failing_night);
}

static bool answer_if_asked(void) {
    viva_done done = viva_sync_bench_done(VIVA_ANSWER_END, 0, 0);
    viva_done_token token = bench_token(BENCH_LIFE_S);
    uint16_t operation = bench_chosen().operation;
    bool shaped = operation == VIVA_OP_TOKEN && answer_outcome == OUTCALL_OUTCOME_OK;
    if (operation == VIVA_OP_NONE) return true;
    seen.calls++;
    done.from_utc = 1;
    if (bench_answer(answer_outcome, shaped ? (const void *)&token : (const void *)&done) != EVTEST_OK) return false;
    note_raise();
    return true;
}

static bool run(int64_t from_utc, int64_t to_utc, uint32_t step_s) {
    bool all = true;
    for (int64_t now = from_utc; now < to_utc && all; now += step_s) {
        viva_sync_bench_at(now);
        all = bench_tick(step_s - 1u) && answer_if_asked();
    }
    return all;
}

static void t_failing_for_a_day_raises_once(ctest_t *test) {
    CHECK(test, open_failing(OUTCALL_OUTCOME_UNREACHABLE));
    CHECK(test, run(NOON, NOON + DAY, MINUTE));
    CHECK_EQ_U64(test, seen.raises, 0);
    CHECK(test, state()->failing_age_s < VIVA_SYNC_FAILING_S);
    CHECK(test, run(NOON + DAY, NOON + DAY + 3 * HOUR, MINUTE));
    CHECK_EQ_U64(test, seen.raises, 1);
    CHECK(test, seen.first_raise_utc >= NOON + DAY && seen.first_raise_utc <= NOON + DAY + 16 * MINUTE);
    CHECK(test, viva_sync_raised(state(), bench_night(NOON)));
    CHECK(test, seen.calls > 90);
}

static void t_a_day_of_failures_raises_once_through_notify(ctest_t *test) {
    CHECK(test, open_failing(OUTCALL_OUTCOME_BAD_ANSWER));
    CHECK(test, run(NOON, NOON + DAY + 3 * HOUR, 2 * MINUTE));
    CHECK_EQ_U64(test, seen.raises, 1);
    CHECK_EQ_I64(test, state()->failing_night, bench_night(NOON));
    CHECK_EQ_U64(test, state()->n_raised, 1);
    CHECK_EQ_U64(test, state()->pending[0].used, 0);
}

static void t_a_new_episode_after_a_success_raises_again(ctest_t *test) {
    int32_t again;
    CHECK(test, open_failing(OUTCALL_OUTCOME_BAD_ANSWER));
    CHECK(test, run(NOON, NOON + DAY + HOUR, 2 * MINUTE));
    CHECK_EQ_U64(test, seen.raises, 1);
    answer_outcome = OUTCALL_OUTCOME_OK;
    CHECK(test, run(NOON + DAY + HOUR, NOON + DAY + 2 * HOUR, 2 * MINUTE));
    CHECK_EQ_U64(test, state()->failing, 0);
    answer_outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    CHECK(test, run(NOON + DAY + 2 * HOUR, NOON + 2 * DAY + 2 * HOUR, 2 * MINUTE));
    again = state()->failing_night;
    CHECK_EQ_I64(test, again, bench_night(NOON + DAY + 2 * HOUR));
    CHECK_EQ_U64(test, seen.raises, 1);
    CHECK(test, run(NOON + 2 * DAY + 2 * HOUR, NOON + 2 * DAY + 4 * HOUR, 2 * MINUTE));
    CHECK_EQ_U64(test, seen.raises, 2);
    CHECK(test, viva_sync_raised(state(), bench_night(NOON)) && viva_sync_raised(state(), again));
}

static bool failing_a_day(void) {
    image = *state();
    image.failing = 1;
    image.night_known = 1;
    image.failing_night = bench_night(NOON);
    image.failing_age_s = DAY;
    return viva_sync_bench_preset(&image);
}

static void t_a_stale_done_gives_nothing(ctest_t *test) {
    outcall_done done;
    CHECK(test, open_failing(OUTCALL_OUTCOME_UNREACHABLE) && failing_a_day() && bench_call(VIVA_OP_WALLETS));
    done = bench_outcall_done(OUTCALL_OUTCOME_UNREACHABLE, NULL);
    done.call = state()->call + 1u;
    CHECK_EQ_I64(test, viva_sync_bench_step(VIVA_OUTCALL_DONE, &done, sizeof done, false), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 0);
    CHECK(test, state()->operation != VIVA_OP_NONE);
    done.call = state()->call;
    done.service = VIVA_SYNC_SERVICE + 1u;
    CHECK_EQ_I64(test, viva_sync_bench_step(VIVA_OUTCALL_DONE, &done, sizeof done, false), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 0);
    done.service = VIVA_SYNC_SERVICE;
    done.done_arg[0] = 1;
    CHECK_EQ_I64(test, viva_sync_bench_step(VIVA_OUTCALL_DONE, &done, sizeof done, false), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 2);
    CHECK_EQ_U64(test, bench_output_kind(1), OUTSIDE_FOREIGN_NOTIFY_RAISE);
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_NONE);
}

static void t_a_call_without_an_answer_is_given_up_after_a_minute(ctest_t *test) {
    CHECK(test, open_failing(OUTCALL_OUTCOME_UNREACHABLE));
    viva_sync_bench_at(NOON);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_WALLETS);
    viva_sync_bench_at(NOON + VIVA_SYNC_GIVE_UP_S - 1);
    CHECK(test, bench_tick(VIVA_SYNC_GIVE_UP_S - 2u));
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_WALLETS);
    viva_sync_bench_at(NOON + VIVA_SYNC_GIVE_UP_S);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_NONE);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], VIVA_SYNC_RETRY_BASE_S);
}

static uint64_t raise_seq(void) {
    outcall_done done;
    if (!failing_a_day() || !bench_call(VIVA_OP_WALLETS)) return 0;
    done = bench_outcall_done(OUTCALL_OUTCOME_UNREACHABLE, NULL);
    done.done_arg[0] = 1;
    if (viva_sync_bench_step(VIVA_OUTCALL_DONE, &done, sizeof done, false) != EVTEST_OK) return 0;
    return viva_sync_bench_output_seq(OUTSIDE_FOREIGN_NOTIFY_RAISE);
}

static bool only_refused_about(int32_t night) {
    viva_raise_refused refused;
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    viva_sync_failing_subject(night, subject);
    if (viva_sync_bench_outputs() != 1 || !viva_sync_bench_output(VIVA_RAISE_REFUSED, &refused, sizeof refused)) return false;
    return refused.kind == VIVA_NOTIFY_ADAPTER_FAILING && memcmp(refused.subject, subject, sizeof subject) == 0;
}

static bool pending_used(void) {
    for (uint32_t slot = 0; slot < VIVA_SYNC_PENDING_CAP; slot++) {
        if (state()->pending[slot].used != 0) return true;
    }
    return false;
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    uint64_t seq;
    CHECK(test, open_failing(OUTCALL_OUTCOME_UNREACHABLE));
    seq = raise_seq();
    CHECK(test, seq != 0 && pending_used());
    CHECK_EQ_I64(test, viva_sync_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, only_refused_about(bench_night(NOON)));
    CHECK(test, !pending_used());
    CHECK(test, !viva_sync_raised(state(), bench_night(NOON)));
    CHECK(test, raise_seq() != 0);
}

static void t_a_refusal_routed_back_forwards_nothing(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, open_failing(OUTCALL_OUTCOME_UNREACHABLE));
    CHECK_EQ_I64(test, viva_sync_bench_refusal(raise_seq(), BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 1);
    CHECK(test, evtest_output(&viva_sync_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, VIVA_RAISE_REFUSED);
    CHECK(test, head.kind / EV_SCOPE_KINDS == VIVA_SCOPE);
    CHECK(test, viva_raise_refused_entry.border == EV_INTERNAL);
}

static void t_the_book_remembers_the_seq_of_its_own_notify_raise(ctest_t *test) {
    uint64_t seq;
    CHECK(test, open_failing(OUTCALL_OUTCOME_UNREACHABLE));
    seq = raise_seq();
    CHECK(test, seq != 0);
    CHECK_EQ_U64(test, state()->pending[0].used, 1);
    CHECK_EQ_U64(test, state()->pending[0].seq, seq);
    CHECK_EQ_I64(test, state()->pending[0].night, bench_night(NOON));
    CHECK_EQ_U64(test, state()->n_ignored, 0);
}

static void t_a_second_refusal_for_the_same_forward_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, open_failing(OUTCALL_OUTCOME_UNREACHABLE));
    seq = raise_seq();
    CHECK_EQ_I64(test, viva_sync_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 1);
    CHECK_EQ_I64(test, viva_sync_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 0);
}

static void t_a_refusal_for_a_request_never_forwarded_answers_nothing(ctest_t *test) {
    CHECK(test, open_failing(OUTCALL_OUTCOME_UNREACHABLE) && raise_seq() != 0);
    before = *state();
    CHECK_EQ_I64(test, viva_sync_bench_refusal(NEVER_SEQ, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 0);
    CHECK_EQ_I64(test, viva_sync_bench_refusal(0, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 0);
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
}

static void t_a_refusal_from_another_system_number_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, open_failing(OUTCALL_OUTCOME_UNREACHABLE));
    seq = raise_seq();
    before = *state();
    CHECK_EQ_I64(test, viva_sync_bench_refusal(seq, OTHER_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 0);
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    outcall_done done;
    CHECK(test, open_failing(OUTCALL_OUTCOME_UNREACHABLE) && failing_a_day() && bench_call(VIVA_OP_WALLETS));
    before = *state();
    done = bench_outcall_done(OUTCALL_OUTCOME_UNREACHABLE, NULL);
    done.done_arg[0] = 1;
    viva_sync_bench_refusing(true);
    CHECK_EQ_I64(test, bench_kit_step(VIVA_OUTCALL_DONE, &done, sizeof done), EVTEST_REFUSED);
    viva_sync_bench_refusing(false);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_output_kind(0), EV_KIND_STEP_REFUSED);
    CHECK_EQ_U64(test, viva_sync_in_flight(state()), 0);
    memcpy(before.asked, state()->asked, sizeof before.asked);
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
    CHECK_EQ_I64(test, bench_kit_step(VIVA_OUTCALL_DONE, &done, sizeof done), EVTEST_OK);
    CHECK(test, viva_sync_bench_output_seq(OUTSIDE_FOREIGN_NOTIFY_RAISE) != 0);
    CHECK(test, pending_used());
}

static void t_a_rejected_raise_is_raised_again_by_the_next_failure(ctest_t *test) {
    CHECK(test, open_failing(OUTCALL_OUTCOME_UNREACHABLE) && raise_seq() != 0);
    CHECK(test, raise_seq() == 0);
    CHECK_EQ_I64(test, viva_sync_bench_rejected(bench_night(NOON)), EVTEST_OK);
    CHECK(test, !pending_used());
    CHECK(test, raise_seq() != 0);
    CHECK_EQ_I64(test, viva_sync_bench_opened(bench_night(NOON)), EVTEST_OK);
    CHECK(test, raise_seq() == 0);
}

CTEST_SUITE("viva_sync_raise",
            {"failing_for_a_day_raises_once", t_failing_for_a_day_raises_once},
            {"a_day_of_failures_raises_once_through_notify", t_a_day_of_failures_raises_once_through_notify},
            {"a_new_episode_after_a_success_raises_again", t_a_new_episode_after_a_success_raises_again},
            {"a_stale_done_gives_nothing", t_a_stale_done_gives_nothing},
            {"a_call_without_an_answer_is_given_up_after_a_minute",
             t_a_call_without_an_answer_is_given_up_after_a_minute},
            {"a_refusal_routed_back_is_answered", t_a_refusal_routed_back_is_answered},
            {"a_refusal_routed_back_forwards_nothing", t_a_refusal_routed_back_forwards_nothing},
            {"the_book_remembers_the_seq_of_its_own_notify_raise", t_the_book_remembers_the_seq_of_its_own_notify_raise},
            {"a_second_refusal_for_the_same_forward_answers_nothing",
             t_a_second_refusal_for_the_same_forward_answers_nothing},
            {"a_refusal_for_a_request_never_forwarded_answers_nothing",
             t_a_refusal_for_a_request_never_forwarded_answers_nothing},
            {"a_refusal_from_another_system_number_answers_nothing",
             t_a_refusal_from_another_system_number_answers_nothing},
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_rejected_raise_is_raised_again_by_the_next_failure",
             t_a_rejected_raise_is_raised_again_by_the_next_failure})

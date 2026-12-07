#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_request/tests/icash_request_bench.h"

static bool asked(void) {
    icash_arg arg = icash_request_bench_arg();
    return icash_request_bench_go(ICASH_OP_ITEMS, &arg) == EVTEST_OK && icash_request_bench_outputs() == 2 && bench_session()->login_open == 1;
}

static bool done_with(uint32_t call, uint8_t outcome, uint8_t answer) {
    outcall_done done = bench_done_of(call, ICASH_OP_LOGIN, outcome, answer);
    return bench_step_done(&done) == EVTEST_OK && icash_request_bench_outputs() == 0;
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    icash_request_session before;
    CHECK(test, icash_request_bench_open());
    before = *bench_session();
    icash_request_bench_refusing(true);
    CHECK(test, icash_request_bench_go(ICASH_OP_ITEMS, &arg) == EVTEST_REFUSED);
    CHECK(test, memcmp(&before, bench_session(), sizeof before) == 0);
    icash_request_bench_refusing(false);
    CHECK(test, asked());
    CHECK_EQ_U64(test, bench_session()->login_call, 1);
    CHECK(test, done_with(1, OUTCALL_OUTCOME_OK, ICASH_ANSWER_LOGGED_IN));
    CHECK_EQ_U64(test, bench_session()->session, ICASH_REQUEST_SESSION_OPEN);
}

static void t_a_refused_request_step_still_uses_its_nonce(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    bench_sent sent;
    CHECK(test, icash_request_bench_open() && bench_session_open());
    icash_request_bench_refusing(true);
    CHECK(test, icash_request_bench_go(ICASH_OP_ITEMS, &arg) == EVTEST_REFUSED);
    CHECK_EQ_I64(test, bench_session()->last_nonce, BENCH_NOW);
    icash_request_bench_refusing(false);
    CHECK(test, bench_built(ICASH_OP_ITEMS, &arg, &sent));
    CHECK_EQ_I64(test, bench_session()->last_nonce, BENCH_NOW + 1);
}

static void t_a_wait_open_at_a_restart_is_settled(ctest_t *test) {
    CHECK(test, icash_request_bench_open() && asked());
    CHECK(test, icash_request_bench_start() == EVTEST_OK);
    CHECK_EQ_U64(test, bench_session()->login_open, 1);
    CHECK(test, done_with(1, OUTCALL_OUTCOME_UNKNOWN, ICASH_ANSWER_NONE));
    CHECK_EQ_U64(test, bench_session()->login_open, 0);
    CHECK_EQ_U64(test, bench_session()->failed, 0);
    CHECK_EQ_U64(test, bench_session()->session, ICASH_REQUEST_SESSION_NONE);
}

static void t_a_want_queued_at_a_restart_is_matched_to_its_done(ctest_t *test) {
    CHECK(test, icash_request_bench_open() && asked());
    CHECK(test, icash_request_bench_start() == EVTEST_OK);
    CHECK(test, done_with(1, OUTCALL_OUTCOME_OK, ICASH_ANSWER_LOGGED_IN));
    CHECK_EQ_U64(test, bench_session()->session, ICASH_REQUEST_SESSION_OPEN);
}

static void t_a_wait_with_no_answer_ends_at_its_deadline(ctest_t *test) {
    CHECK(test, icash_request_bench_open() && asked());
    CHECK(test, done_with(1, OUTCALL_OUTCOME_LOST, ICASH_ANSWER_NONE));
    CHECK_EQ_U64(test, bench_session()->login_open, 0);
    CHECK_EQ_U64(test, bench_session()->failed, 0);
    CHECK(test, asked());
    CHECK_EQ_U64(test, bench_session()->login_call, 2);
}

static void t_an_answer_after_the_wait_ended_changes_nothing(ctest_t *test) {
    icash_request_session settled;
    CHECK(test, icash_request_bench_open() && asked());
    CHECK(test, done_with(1, OUTCALL_OUTCOME_OK, ICASH_ANSWER_LOGGED_IN));
    settled = *bench_session();
    CHECK(test, done_with(1, OUTCALL_OUTCOME_UNKNOWN, ICASH_ANSWER_NONE));
    CHECK(test, done_with(1, OUTCALL_OUTCOME_LOST, ICASH_ANSWER_NONE));
    CHECK(test, done_with(1, OUTCALL_OUTCOME_UNAUTHORIZED, ICASH_ANSWER_ACCESS_DENIED));
    CHECK(test, memcmp(&settled, bench_session(), sizeof settled) == 0);
}

static void t_a_done_for_a_login_never_asked_changes_nothing(ctest_t *test) {
    icash_request_session before;
    outcall_done other = bench_done_of(1, ICASH_OP_LOGIN, OUTCALL_OUTCOME_OK, ICASH_ANSWER_LOGGED_IN);
    CHECK(test, icash_request_bench_open());
    before = *bench_session();
    CHECK(test, done_with(1, OUTCALL_OUTCOME_OK, ICASH_ANSWER_LOGGED_IN));
    CHECK(test, memcmp(&before, bench_session(), sizeof before) == 0);
    CHECK(test, asked());
    before = *bench_session();
    CHECK(test, done_with(7, OUTCALL_OUTCOME_OK, ICASH_ANSWER_LOGGED_IN));
    other.service = 2;
    CHECK(test, bench_step_done(&other) == EVTEST_OK);
    CHECK(test, memcmp(&before, bench_session(), sizeof before) == 0);
}

static void t_an_outcome_this_module_does_not_know_is_handled_as_unknown(ctest_t *test) {
    outcall_done stored = bench_done_of(1, ICASH_OP_LOGIN, 200, ICASH_ANSWER_ACCESS_DENIED);
    CHECK(test, icash_request_bench_open() && asked());
    CHECK(test, icash_request_bench_fold(ICASH_OUTCALL_DONE, &stored, sizeof stored) == EVTEST_OK);
    CHECK_EQ_U64(test, bench_session()->login_open, 0);
    CHECK_EQ_U64(test, bench_session()->failed, 0);
    CHECK_EQ_U64(test, bench_session()->session, ICASH_REQUEST_SESSION_NONE);
}

static void t_an_unknown_effect_is_never_repeated_on_its_own(ctest_t *test) {
    CHECK(test, icash_request_bench_open() && asked());
    CHECK(test, done_with(1, OUTCALL_OUTCOME_UNKNOWN, ICASH_ANSWER_NONE));
    CHECK(test, icash_request_bench_start() == EVTEST_OK);
    CHECK_EQ_U64(test, icash_request_bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_session()->login_open, 0);
}

static bool items_built(void) {
    icash_arg arg = icash_request_bench_arg();
    bench_sent sent;
    return bench_built(ICASH_OP_ITEMS, &arg, &sent);
}

static bool bad_signature_stepped(void) {
    outcall_done bad = bench_done_of(BENCH_CALL, ICASH_OP_ITEMS, OUTCALL_OUTCOME_UNAUTHORIZED, ICASH_ANSWER_BAD_SIGNATURE);
    return bench_step_done(&bad) == EVTEST_OK;
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    icash_request_session folded;
    CHECK(test, icash_request_bench_open() && asked());
    CHECK(test, done_with(1, OUTCALL_OUTCOME_OK, ICASH_ANSWER_LOGGED_IN));
    CHECK(test, items_built());
    CHECK(test, bad_signature_stepped());
    folded = *bench_session();
    CHECK_EQ_I64(test, folded.last_nonce, BENCH_NOW + ICASH_REQUEST_NONCE_BUMP_S);
    CHECK(test, evtest_kit_refold(icash_request_bench_kit()) == EVTEST_OK);
    CHECK(test, memcmp(&folded, bench_session(), sizeof folded) == 0);
}

CTEST_SUITE("icash_request_conversation",
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_refused_request_step_still_uses_its_nonce", t_a_refused_request_step_still_uses_its_nonce},
            {"a_wait_open_at_a_restart_is_settled", t_a_wait_open_at_a_restart_is_settled},
            {"a_want_queued_at_a_restart_is_matched_to_its_done", t_a_want_queued_at_a_restart_is_matched_to_its_done},
            {"a_wait_with_no_answer_ends_at_its_deadline", t_a_wait_with_no_answer_ends_at_its_deadline},
            {"an_answer_after_the_wait_ended_changes_nothing", t_an_answer_after_the_wait_ended_changes_nothing},
            {"a_done_for_a_login_never_asked_changes_nothing", t_a_done_for_a_login_never_asked_changes_nothing},
            {"an_outcome_this_module_does_not_know_is_handled_as_unknown",
             t_an_outcome_this_module_does_not_know_is_handled_as_unknown},
            {"an_unknown_effect_is_never_repeated_on_its_own", t_an_unknown_effect_is_never_repeated_on_its_own},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state})

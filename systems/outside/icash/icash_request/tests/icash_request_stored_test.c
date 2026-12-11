#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_request/tests/icash_request_direct.h"

static const direct_setup full = {.scratch_bytes = sizeof(icash_request_scratch), .reads = 2};

static bool go_with(uint16_t operation, const icash_request_session *image, const direct_setup *setup) {
    icash_arg arg = icash_request_bench_arg();
    outcall_go outgoing = bench_go_of(operation, &arg);
    icash_request_direct_open();
    if (image != NULL) *direct_session() = *image;
    return icash_request_direct_go(&outgoing, setup);
}

static icash_request_session open_at(int64_t last_nonce) {
    icash_request_session image;
    memset(&image, 0, sizeof image);
    image.session = ICASH_REQUEST_SESSION_OPEN;
    image.last_nonce = last_nonce;
    return image;
}

static void t_nonce_on_a_stored_nonce_past_the_limit_is_refused(ctest_t *test) {
    icash_request_session image = open_at(INT64_MAX);
    int64_t nonce = 0;
    CHECK(test, !icash_request_next_nonce(INT64_MAX, BENCH_NOW, &nonce));
    CHECK(test, icash_request_next_nonce(INT64_MAX - 1, BENCH_NOW, &nonce));
    CHECK_EQ_I64(test, nonce, INT64_MAX);
    CHECK(test, icash_request_next_nonce(INT64_MIN, BENCH_NOW, &nonce));
    CHECK_EQ_I64(test, nonce, BENCH_NOW);
    CHECK(test, !icash_request_next_nonce(0, 0, &nonce));
    CHECK(test, go_with(ICASH_OP_ITEMS, &image, &full) && icash_request_direct_refused());
    CHECK(test, go_with(ICASH_OP_LOGIN, &image, &full) && icash_request_direct_refused());
}

static void t_bump_on_a_stored_nonce_past_the_limit_saturates(ctest_t *test) {
    icash_request_session image = open_at(INT64_MAX - 1);
    outcall_done done = bench_done_of(BENCH_CALL, ICASH_OP_ITEMS, OUTCALL_OUTCOME_UNAUTHORIZED, ICASH_ANSWER_BAD_SIGNATURE);
    CHECK_EQ_I64(test, icash_request_bumped_nonce(INT64_MAX - ICASH_REQUEST_NONCE_BUMP_S), INT64_MAX);
    CHECK_EQ_I64(test, icash_request_bumped_nonce(INT64_MAX - ICASH_REQUEST_NONCE_BUMP_S + 1), INT64_MAX);
    CHECK_EQ_I64(test, icash_request_bumped_nonce(INT64_MIN), INT64_MIN + ICASH_REQUEST_NONCE_BUMP_S);
    icash_request_direct_open();
    *direct_session() = image;
    direct_fold_session(ICASH_OUTCALL_DONE, &done, sizeof done);
    CHECK_EQ_I64(test, direct_session()->last_nonce, INT64_MAX);
}

static void t_a_stored_session_byte_other_than_open_reads_as_none(ctest_t *test) {
    icash_request_session image = open_at(0);
    image.session = 7;
    CHECK(test, go_with(ICASH_OP_ITEMS, &image, &full));
    CHECK_EQ_U64(test, direct_outputs(), 2);
    CHECK_EQ_U64(test, direct_output_at(0).kind, ICASH_OUTCALL_WANT);
    CHECK_EQ_U64(test, direct_output_at(1).kind, ICASH_OUTCALL_RESULT);
}

static void t_a_stored_failure_past_the_limits_is_reported_in_range(ctest_t *test) {
    icash_request_session image = open_at(0);
    outcall_result result;
    image.session = ICASH_REQUEST_SESSION_NONE;
    image.failed = 200;
    image.asked_utc = BENCH_NOW;
    image.failure_outcome = UINT8_MAX;
    image.failure_status = UINT16_MAX;
    memset(image.failure_done, 0xFF, sizeof image.failure_done);
    CHECK(test, go_with(ICASH_OP_ITEMS, &image, &full));
    CHECK_EQ_U64(test, direct_outputs(), 1);
    memcpy(&result, direct_output_at(0).payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result.http_status, 0);
    CHECK_EQ_U64(test, result.exchanged, 0);
    CHECK_EQ_U64(test, result.go_seq, DIRECT_GO_SEQ);
}

static void t_a_stored_last_login_call_wraps_to_one(ctest_t *test) {
    icash_request_session image = open_at(0);
    outcall_want want;
    image.session = ICASH_REQUEST_SESSION_NONE;
    image.login_call = UINT32_MAX;
    CHECK(test, go_with(ICASH_OP_ITEMS, &image, &full));
    CHECK_EQ_U64(test, direct_output_at(0).kind, ICASH_OUTCALL_WANT);
    memcpy(&want, direct_output_at(0).payload, sizeof want);
    CHECK_EQ_U64(test, want.call, 1);
}

static bool items_go_with_open(const direct_setup *setup) {
    icash_request_session image = open_at(0);
    return go_with(ICASH_OP_ITEMS, &image, setup);
}

static bool items_sent_with_full(void) {
    bench_sent sent;
    return items_go_with_open(&full) && icash_request_direct_sent(&sent);
}

static void t_a_missing_read_or_a_short_scratch_is_refused(ctest_t *test) {
    direct_setup no_money = {.scratch_bytes = sizeof(icash_request_scratch), .reads = 1};
    direct_setup no_reads = {.scratch_bytes = sizeof(icash_request_scratch), .reads = 0};
    direct_setup short_scratch = {.scratch_bytes = icash_request_module.scratch_bytes - 1, .reads = 2};
    direct_setup no_room = {.scratch_bytes = sizeof(icash_request_scratch), .reads = 2, .no_room = true};
    CHECK(test, items_go_with_open(&no_money) && icash_request_direct_refused());
    CHECK(test, items_go_with_open(&no_reads) && icash_request_direct_refused());
    CHECK(test, items_go_with_open(&short_scratch) && icash_request_direct_refused());
    CHECK(test, items_go_with_open(&no_room));
    CHECK_EQ_U64(test, direct_outputs(), 0);
    CHECK(test, items_sent_with_full());
}

static void t_a_stored_budget_past_the_limit_is_capped(ctest_t *test) {
    icash_request_session image = open_at(0);
    icash_arg arg = icash_request_bench_arg();
    outcall_go outgoing = bench_go_of(ICASH_OP_ITEMS, &arg);
    bench_sent sent;
    outgoing.budget_ms = UINT32_MAX;
    icash_request_direct_open();
    *direct_session() = image;
    CHECK(test, icash_request_direct_go(&outgoing, &full) && icash_request_direct_sent(&sent));
    CHECK_EQ_U64(test, sent.fixed.budget_ms, OUTCALL_BUDGET_MAX_MS);
    outgoing.budget_ms = OUTCALL_BUDGET_MAX_MS;
    CHECK(test, icash_request_direct_go(&outgoing, &full) && icash_request_direct_sent(&sent));
    CHECK_EQ_U64(test, sent.fixed.budget_ms, OUTCALL_BUDGET_MAX_MS);
}

static void t_stored_fold_of_extreme_records_stays_in_range(ctest_t *test) {
    icash_request_session image = open_at(INT64_MIN);
    outcall_done done = bench_done_of(UINT32_MAX, ICASH_OP_LOGIN, UINT8_MAX, ICASH_ANSWER_BAD_SIGNATURE);
    outcall_want want = {.call = UINT32_MAX, .service = ICASH_REQUEST_SERVICE, .operation = ICASH_OP_LOGIN};
    icash_request_direct_open();
    *direct_session() = image;
    direct_fold_session(ICASH_OUTCALL_WANT, &want, sizeof want);
    direct_fold_session(ICASH_OUTCALL_DONE, &done, sizeof done);
    CHECK_EQ_U64(test, direct_session()->login_open, 0);
    CHECK_EQ_U64(test, direct_session()->failed, 0);
    CHECK_EQ_I64(test, direct_session()->last_nonce, INT64_MIN + ICASH_REQUEST_NONCE_BUMP_S);
}

static icash_request_session failed_asked_at(int64_t asked_utc) {
    icash_request_session image = open_at(0);
    image.session = ICASH_REQUEST_SESSION_NONE;
    image.failed = 1;
    image.failure_outcome = OUTCALL_OUTCOME_UNREACHABLE;
    image.asked_utc = asked_utc;
    return image;
}

static uint8_t outcome_at(uint32_t place) {
    outcall_result result;
    memcpy(&result, direct_output_at(place).payload, sizeof result);
    return result.outcome;
}

static void t_a_failure_a_step_old_is_reported_with_a_new_login(ctest_t *test) {
    icash_request_session image = failed_asked_at(BENCH_NOW - ICASH_REQUEST_STEP_S);
    icash_arg arg = icash_request_bench_arg();
    outcall_go outgoing = bench_go_of(ICASH_OP_ITEMS, &arg);
    CHECK(test, go_with(ICASH_OP_ITEMS, &image, &full));
    CHECK_EQ_U64(test, direct_outputs(), 2);
    CHECK_EQ_U64(test, direct_output_at(0).kind, ICASH_OUTCALL_WANT);
    CHECK_EQ_U64(test, direct_output_at(1).kind, ICASH_OUTCALL_RESULT);
    CHECK_EQ_U64(test, outcome_at(1), OUTCALL_OUTCOME_UNREACHABLE);
    direct_fold_session(ICASH_OUTCALL_GO, &outgoing, sizeof outgoing);
    CHECK_EQ_U64(test, direct_session()->failed, 0);
    direct_fold_session(ICASH_OUTCALL_WANT, direct_output_at(0).payload, sizeof(outcall_want));
    CHECK_EQ_I64(test, direct_session()->asked_utc, BENCH_NOW);
}

static void t_a_failure_within_its_step_is_only_reported(ctest_t *test) {
    icash_request_session image = failed_asked_at(BENCH_NOW - ICASH_REQUEST_STEP_S + 1);
    CHECK(test, go_with(ICASH_OP_ITEMS, &image, &full));
    CHECK_EQ_U64(test, direct_outputs(), 1);
    CHECK_EQ_U64(test, outcome_at(0), OUTCALL_OUTCOME_UNREACHABLE);
    image = failed_asked_at(0);
    image.login_open = 1;
    CHECK(test, go_with(ICASH_OP_ITEMS, &image, &full));
    CHECK_EQ_U64(test, direct_outputs(), 1);
}

static void t_the_step_is_the_old_first_retry(ctest_t *test) {
    CHECK_EQ_I64(test, ICASH_REQUEST_STEP_S, 60);
}

CTEST_SUITE("icash_request_stored",
            {"the_step_is_the_old_first_retry", t_the_step_is_the_old_first_retry},
            {"a_failure_a_step_old_is_reported_with_a_new_login",
             t_a_failure_a_step_old_is_reported_with_a_new_login},
            {"a_failure_within_its_step_is_only_reported", t_a_failure_within_its_step_is_only_reported},
            {"nonce_on_a_stored_nonce_past_the_limit_is_refused", t_nonce_on_a_stored_nonce_past_the_limit_is_refused},
            {"bump_on_a_stored_nonce_past_the_limit_saturates", t_bump_on_a_stored_nonce_past_the_limit_saturates},
            {"a_stored_session_byte_other_than_open_reads_as_none",
             t_a_stored_session_byte_other_than_open_reads_as_none},
            {"a_stored_failure_past_the_limits_is_reported_in_range",
             t_a_stored_failure_past_the_limits_is_reported_in_range},
            {"a_stored_last_login_call_wraps_to_one", t_a_stored_last_login_call_wraps_to_one},
            {"a_missing_read_or_a_short_scratch_is_refused", t_a_missing_read_or_a_short_scratch_is_refused},
            {"a_stored_budget_past_the_limit_is_capped", t_a_stored_budget_past_the_limit_is_capped},
            {"stored_fold_of_extreme_records_stays_in_range", t_stored_fold_of_extreme_records_stays_in_range})

#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_request/tests/icash_request_bench.h"

static bool login_want_is(const outcall_want *want, uint32_t call) {
    icash_arg arg;
    memcpy(&arg, want->arg, sizeof arg);
    if (want->call != call || want->service != ICASH_REQUEST_SERVICE || want->operation != ICASH_OP_LOGIN) return false;
    return want->budget_ms == ICASH_REQUEST_LOGIN_BUDGET_MS && want->attempts_max == 1 && arg.now_utc == BENCH_NOW;
}

static bool session_lost(const outcall_result *result) {
    icash_done done;
    memcpy(&done, result->done_arg, sizeof done);
    return result->outcome == OUTCALL_OUTCOME_REFUSED && result->exchanged == 0 && done.answer == ICASH_ANSWER_SESSION_LOST;
}

static bool asked_for_a_login(uint32_t call, outcall_want *want) {
    outcall_result result;
    if (icash_request_bench_outputs() != 2 || !bench_output_of(ICASH_OUTCALL_WANT, want, sizeof *want)) return false;
    return icash_request_bench_result(&result) && login_want_is(want, call) && session_lost(&result);
}

static bool logged_in(uint32_t call) {
    outcall_done done = bench_done_of(call, ICASH_OP_LOGIN, OUTCALL_OUTCOME_OK, ICASH_ANSWER_LOGGED_IN);
    return bench_step_done(&done) == EVTEST_OK && icash_request_bench_outputs() == 0;
}

static void t_a_go_without_a_session_asks_for_a_login(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    outcall_want want;
    CHECK(test, icash_request_bench_open());
    CHECK(test, icash_request_bench_go(ICASH_OP_ITEMS, &arg) == EVTEST_OK);
    CHECK(test, asked_for_a_login(1, &want));
    CHECK_EQ_U64(test, bench_session()->login_open, 1);
    CHECK_EQ_U64(test, bench_session()->login_call, 1);
    CHECK_EQ_U64(test, bench_session()->session, ICASH_REQUEST_SESSION_NONE);
    CHECK_EQ_I64(test, bench_session()->last_nonce, 0);
}

static void t_a_logged_in_done_opens_the_session(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    bench_sent sent;
    outcall_want want;
    CHECK(test, icash_request_bench_open() && icash_request_bench_go(ICASH_OP_OPEN, &arg) == EVTEST_OK && asked_for_a_login(1, &want));
    CHECK(test, bench_built(ICASH_OP_LOGIN, &arg, &sent));
    CHECK(test, logged_in(1));
    CHECK_EQ_U64(test, bench_session()->session, ICASH_REQUEST_SESSION_OPEN);
    CHECK_EQ_U64(test, bench_session()->login_open, 0);
    arg.now_utc = BENCH_NOW + 1;
    CHECK(test, bench_built(ICASH_OP_OPEN, &arg, &sent));
    CHECK(test, icash_request_bench_is(sent.path, "/clientapi/v1/operations-list"));
}

static void t_a_second_go_without_a_session_asks_again(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    outcall_want want;
    CHECK(test, icash_request_bench_open());
    CHECK(test, icash_request_bench_go(ICASH_OP_ITEMS, &arg) == EVTEST_OK && asked_for_a_login(1, &want));
    CHECK(test, icash_request_bench_go(ICASH_OP_ITEMS, &arg) == EVTEST_OK && asked_for_a_login(2, &want));
    CHECK_EQ_U64(test, bench_session()->login_call, 2);
}

static bool login_failed(uint8_t outcome, uint8_t answer, uint16_t status) {
    icash_arg arg = icash_request_bench_arg();
    outcall_want want;
    outcall_done done = bench_done_of(1, ICASH_OP_LOGIN, outcome, answer);
    done.http_status = status;
    if (!icash_request_bench_open() || icash_request_bench_go(ICASH_OP_ITEMS, &arg) != EVTEST_OK || !asked_for_a_login(1, &want)) return false;
    return bench_step_done(&done) == EVTEST_OK && icash_request_bench_go(ICASH_OP_ITEMS, &arg) == EVTEST_OK;
}

static void t_a_failed_login_is_reported_on_the_next_go_once(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    outcall_result result;
    outcall_want want;
    icash_done done;
    CHECK(test, login_failed(OUTCALL_OUTCOME_UNAUTHORIZED, ICASH_ANSWER_ACCESS_DENIED, 200));
    CHECK_EQ_U64(test, icash_request_bench_outputs(), 1);
    CHECK(test, icash_request_bench_result(&result));
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, result.http_status, 200);
    CHECK_EQ_U64(test, result.exchanged, 0);
    CHECK_EQ_U64(test, done.answer, ICASH_ANSWER_ACCESS_DENIED);
    CHECK_EQ_U64(test, bench_session()->failed, 0);
    CHECK(test, icash_request_bench_go(ICASH_OP_ITEMS, &arg) == EVTEST_OK && asked_for_a_login(2, &want));
}

static void t_a_login_answered_ok_without_a_session_is_a_bad_answer(ctest_t *test) {
    outcall_result result;
    CHECK(test, login_failed(OUTCALL_OUTCOME_OK, ICASH_ANSWER_MALFORMED, 200));
    CHECK(test, icash_request_bench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, bench_session()->session, ICASH_REQUEST_SESSION_NONE);
}

static void t_a_lost_or_unknown_login_is_not_reported(ctest_t *test) {
    outcall_want want;
    CHECK(test, login_failed(OUTCALL_OUTCOME_LOST, ICASH_ANSWER_NONE, 0));
    CHECK(test, asked_for_a_login(2, &want));
    CHECK(test, login_failed(OUTCALL_OUTCOME_UNKNOWN, ICASH_ANSWER_NONE, 0));
    CHECK(test, asked_for_a_login(2, &want));
}

static bool open_then_done(uint8_t outcome, uint8_t answer) {
    outcall_done done = bench_done_of(BENCH_CALL, ICASH_OP_ITEMS, outcome, answer);
    return icash_request_bench_open() && bench_session_open() && bench_step_done(&done) == EVTEST_OK && icash_request_bench_outputs() == 0;
}

static void t_a_session_lost_answer_ends_the_session(ctest_t *test) {
    CHECK(test, open_then_done(OUTCALL_OUTCOME_REFUSED, ICASH_ANSWER_SESSION_LOST));
    CHECK_EQ_U64(test, bench_session()->session, ICASH_REQUEST_SESSION_NONE);
    CHECK(test, open_then_done(OUTCALL_OUTCOME_REFUSED, ICASH_ANSWER_API_ERROR));
    CHECK_EQ_U64(test, bench_session()->session, ICASH_REQUEST_SESSION_OPEN);
}

static void t_a_call_the_driver_could_not_fill_ends_the_session(ctest_t *test) {
    CHECK(test, open_then_done(OUTCALL_OUTCOME_NOT_CONFIGURED, ICASH_ANSWER_NONE));
    CHECK_EQ_U64(test, bench_session()->session, ICASH_REQUEST_SESSION_NONE);
    CHECK(test, open_then_done(OUTCALL_OUTCOME_UNREACHABLE, ICASH_ANSWER_NONE));
    CHECK_EQ_U64(test, bench_session()->session, ICASH_REQUEST_SESSION_OPEN);
}

static void t_a_restart_ends_the_session(ctest_t *test) {
    icash_request_session image;
    memset(&image, 0, sizeof image);
    image.session = ICASH_REQUEST_SESSION_OPEN;
    image.failed = 1;
    image.last_nonce = BENCH_NOW + 9;
    CHECK(test, icash_request_bench_open() && icash_request_bench_preset(&image));
    CHECK(test, icash_request_bench_start() == EVTEST_OK);
    CHECK_EQ_U64(test, bench_session()->session, ICASH_REQUEST_SESSION_NONE);
    CHECK_EQ_U64(test, bench_session()->failed, 0);
    CHECK_EQ_I64(test, bench_session()->last_nonce, BENCH_NOW + 9);
}

static void t_nonce_is_the_tick_second_or_one_past_the_last(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    icash_request_session image;
    bench_sent sent;
    CHECK(test, icash_request_bench_open() && bench_session_open());
    CHECK(test, bench_built(ICASH_OP_OPEN, &arg, &sent));
    CHECK_EQ_I64(test, bench_session()->last_nonce, BENCH_NOW);
    CHECK(test, bench_built(ICASH_OP_OPEN, &arg, &sent));
    CHECK_EQ_I64(test, bench_session()->last_nonce, BENCH_NOW + 1);
    CHECK(test, core_str_find(sent.body, core_str_from_cstr("&nonce=1764964801&signature=E48E018F81E6F0F5912431BB83E8"
                                                            "03EE807D66F5579A111DA4A4B7ADAB57E2EE&")) != CORE_NPOS);
    image = *bench_session();
    image.last_nonce = BENCH_NOW + 40;
    CHECK(test, icash_request_bench_preset(&image) && bench_built(ICASH_OP_OPEN, &arg, &sent));
    CHECK_EQ_I64(test, bench_session()->last_nonce, BENCH_NOW + 41);
}

static void t_bad_signature_bumps_the_next_nonce_by_an_hour(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    bench_sent sent;
    outcall_done done = bench_done_of(BENCH_CALL, ICASH_OP_OPEN, OUTCALL_OUTCOME_UNAUTHORIZED, ICASH_ANSWER_BAD_SIGNATURE);
    CHECK(test, icash_request_bench_open() && bench_session_open());
    CHECK(test, bench_built(ICASH_OP_OPEN, &arg, &sent));
    CHECK(test, bench_step_done(&done) == EVTEST_OK);
    arg.now_utc = BENCH_NOW + 1;
    CHECK(test, bench_built(ICASH_OP_OPEN, &arg, &sent));
    CHECK_EQ_I64(test, bench_session()->last_nonce, BENCH_NOW + 3601);
    CHECK(test, core_str_find(sent.body, core_str_from_cstr("&nonce=1764968401&signature=41635509238F43A8128583296A64"
                                                            "FAB272ABE374924E7F6DF49D34154E47F285&")) != CORE_NPOS);
}

static void t_a_bad_signature_login_bumps_once_and_its_report_does_not(ctest_t *test) {
    outcall_done report = bench_done_of(BENCH_CALL, ICASH_OP_ITEMS, OUTCALL_OUTCOME_UNAUTHORIZED, ICASH_ANSWER_BAD_SIGNATURE);
    CHECK(test, login_failed(OUTCALL_OUTCOME_UNAUTHORIZED, ICASH_ANSWER_BAD_SIGNATURE, 200));
    CHECK_EQ_I64(test, bench_session()->last_nonce, ICASH_REQUEST_NONCE_BUMP_S);
    CHECK(test, bench_step_done(&report) == EVTEST_OK);
    CHECK_EQ_I64(test, bench_session()->last_nonce, ICASH_REQUEST_NONCE_BUMP_S);
}

CTEST_SUITE("icash_request_session",
            {"a_go_without_a_session_asks_for_a_login", t_a_go_without_a_session_asks_for_a_login},
            {"a_logged_in_done_opens_the_session", t_a_logged_in_done_opens_the_session},
            {"a_second_go_without_a_session_asks_again", t_a_second_go_without_a_session_asks_again},
            {"a_failed_login_is_reported_on_the_next_go_once", t_a_failed_login_is_reported_on_the_next_go_once},
            {"a_login_answered_ok_without_a_session_is_a_bad_answer",
             t_a_login_answered_ok_without_a_session_is_a_bad_answer},
            {"a_lost_or_unknown_login_is_not_reported", t_a_lost_or_unknown_login_is_not_reported},
            {"a_session_lost_answer_ends_the_session", t_a_session_lost_answer_ends_the_session},
            {"a_call_the_driver_could_not_fill_ends_the_session", t_a_call_the_driver_could_not_fill_ends_the_session},
            {"a_restart_ends_the_session", t_a_restart_ends_the_session},
            {"nonce_is_the_tick_second_or_one_past_the_last", t_nonce_is_the_tick_second_or_one_past_the_last},
            {"bad_signature_bumps_the_next_nonce_by_an_hour", t_bad_signature_bumps_the_next_nonce_by_an_hour},
            {"a_bad_signature_login_bumps_once_and_its_report_does_not",
             t_a_bad_signature_login_bumps_once_and_its_report_does_not})

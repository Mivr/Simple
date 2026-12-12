#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_bench.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_doc.h"

static signin_fetch_doc doc;
static signin_pace before;
static const char *const two_kids[] = {"key-one", "key-two"};

static const signin_fetch_bench_ledger *book(void) {
    return signin_fetch_bench_book();
}

static void check_refused_alone(ctest_t *test) {
    ev_head head;
    CHECK_EQ_U64(test, evtest_output_count(&signin_fetch_bench_kit()->bench), 1);
    CHECK(test, evtest_output(&signin_fetch_bench_kit()->bench, 0, &head, NULL));
    CHECK_EQ_U64(test, head.kind, EV_KIND_STEP_REFUSED);
    CHECK_EQ_I64(test, evtest_kit_refusal(signin_fetch_bench_kit()).reason, EV_REFUSED_UNDECLARED_EMIT);
}

static void t_a_wait_open_at_a_restart_is_settled(ctest_t *test) {
    CHECK(test, signin_fetch_bench_begin());
    CHECK_EQ_I64(test, signin_fetch_bench_fetch_now(), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, book()->dones, 1);
    CHECK_EQ_U64(test, book()->last_done.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, book()->ended, 1);
    CHECK_EQ_U64(test, book()->last_ended.call, 1);
    CHECK_EQ_U64(test, book()->last_ended.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->go_seq, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->asked, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failures, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_calls()->count, 0);
    CHECK_EQ_I64(test, signin_fetch_bench_issuer(signin_fetch_bench_host), EVTEST_OK);
    CHECK_EQ_U64(test, book()->started, 2);
    CHECK_EQ_U64(test, book()->last_started.call, 2);
}

static void t_a_call_in_flight_at_a_restart_ends_on_its_unknown_done(ctest_t *test) {
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_issuer(signin_fetch_bench_host), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, book()->dones, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 1);
    CHECK_EQ_I64(test, signin_fetch_bench_issuer(signin_fetch_bench_host), EVTEST_OK);
    CHECK_EQ_U64(test, book()->started, 1);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, book()->gos, 1);
    CHECK_EQ_U64(test, book()->last_request.starts, 2);
    CHECK_EQ_I64(test, signin_fetch_bench_start(3), EVTEST_OK);
    CHECK_EQ_U64(test, book()->ended, 1);
    CHECK_EQ_U64(test, book()->last_ended.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 0);
}

static void t_a_wait_with_no_answer_ends_at_its_deadline(ctest_t *test) {
    CHECK(test, signin_fetch_bench_begin());
    CHECK_EQ_U64(test, signin_fetch_bench_ticks_until_ended(40), 31);
    CHECK_EQ_U64(test, book()->ended, 1);
    CHECK_EQ_U64(test, book()->last_ended.outcome, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failures, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failure_age_s, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->start_age_s, 31);
    CHECK_EQ_U64(test, signin_fetch_bench_ticks_until_started(100), 29);
    CHECK_EQ_U64(test, book()->last_started.reason, SIGNIN_SCHEDULE);
    CHECK_EQ_U64(test, book()->last_started.call, 2);
}

static void t_an_answer_after_the_wait_ended_changes_nothing(ctest_t *test) {
    uint64_t go_seq;
    CHECK(test, signin_fetch_bench_begin());
    go_seq = book()->last_go_seq;
    CHECK_EQ_U64(test, signin_fetch_bench_ticks_until_ended(40), 31);
    memcpy(&before, signin_fetch_bench_pace(), sizeof before);
    signin_fetch_doc_of(&doc, two_kids, 2);
    CHECK_EQ_I64(test, signin_fetch_bench_answer(200, doc.text, doc.bytes), EVTEST_OK);
    CHECK_EQ_U64(test, book()->last_go_seq, go_seq);
    CHECK_EQ_U64(test, evtest_output_count(&signin_fetch_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, book()->fetched, 0);
    CHECK_EQ_U64(test, book()->results, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 0);
    CHECK_EQ_MEM(test, signin_fetch_bench_pace(), sizeof before, &before, sizeof before);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    CHECK(test, signin_fetch_bench_begin());
    signin_fetch_doc_of(&doc, two_kids, 2);
    CHECK_EQ_I64(test, signin_fetch_bench_answer(200, doc.text, doc.bytes), EVTEST_OK);
    CHECK_EQ_U64(test, book()->results, 1);
    memcpy(&before, signin_fetch_bench_pace(), sizeof before);
    CHECK_EQ_I64(test, signin_fetch_bench_answer(200, doc.text, doc.bytes), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_answer(500, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&signin_fetch_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, book()->results, 1);
    CHECK_EQ_U64(test, book()->fetched, 1);
    CHECK_EQ_U64(test, book()->ended, 1);
    CHECK_EQ_MEM(test, signin_fetch_bench_pace(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 2);
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    outcall_answered answered;
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_issuer(signin_fetch_bench_host), EVTEST_OK);
    signin_fetch_doc_of(&doc, two_kids, 2);
    answered = signin_fetch_bench_answered_of(0, 0, 200);
    CHECK_EQ_I64(test, signin_fetch_bench_answered(&answered, doc.text, doc.bytes), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&signin_fetch_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    answered.go_seq = book()->last_go_seq + 1u;
    CHECK_EQ_I64(test, signin_fetch_bench_answered(&answered, doc.text, doc.bytes), EVTEST_OK);
    answered.go_seq = book()->last_go_seq - 1u;
    CHECK_EQ_I64(test, signin_fetch_bench_answered(&answered, doc.text, doc.bytes), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&signin_fetch_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, book()->results + book()->fetched + book()->ended, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 0);
    CHECK_EQ_I64(test, signin_fetch_bench_answer(200, doc.text, doc.bytes), EVTEST_OK);
    CHECK_EQ_U64(test, book()->fetched, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 2);
}

static void t_an_outcome_it_does_not_know_ends_the_fetch(ctest_t *test) {
    outcall_done done;
    CHECK(test, signin_fetch_bench_begin());
    memset(&done, 0, sizeof done);
    done.call = 1;
    done.service = 1;
    done.operation = 1;
    done.attempts = 1;
    done.outcome = 200;
    done.http_status = 900;
    done.retry_after_s = UINT32_MAX;
    CHECK_EQ_I64(test, signin_fetch_bench_deliver(SIGNIN_FETCH_BENCH_DONE, &done, sizeof done, true), EVTEST_OK);
    CHECK_EQ_U64(test, book()->ended, 1);
    CHECK_EQ_U64(test, book()->last_ended.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, book()->last_ended.http_status, 0);
    CHECK_EQ_U64(test, book()->last_ended.retry_after_s, 3600);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failures, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->last_outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, signin_fetch_bench_calls()->count, 0);
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    CHECK(test, signin_fetch_bench_begin());
    memcpy(&before, signin_fetch_bench_pace(), sizeof before);
    signin_fetch_doc_of(&doc, two_kids, 2);
    signin_fetch_bench_refuse(true);
    CHECK_EQ_I64(test, signin_fetch_bench_answer(200, doc.text, doc.bytes), EVTEST_REFUSED);
    check_refused_alone(test);
    CHECK_EQ_MEM(test, signin_fetch_bench_pace(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_calls()->count, 1);
    signin_fetch_bench_refuse(false);
    CHECK_EQ_U64(test, signin_fetch_bench_ticks_until_ended(40), 31);
    CHECK_EQ_U64(test, book()->ended, 1);
    CHECK_EQ_U64(test, book()->dones, 1);
    CHECK_EQ_U64(test, book()->last_ended.outcome, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_ticks_until_started(100), 29);
    CHECK_EQ_U64(test, signin_fetch_bench_ticks_until_ended(3), 0);
    CHECK_EQ_U64(test, book()->ended, 1);
}

static void t_a_refused_start_step_starts_at_the_next_tick(ctest_t *test) {
    CHECK(test, signin_fetch_bench_open());
    signin_fetch_bench_refuse(true);
    CHECK_EQ_I64(test, signin_fetch_bench_issuer(signin_fetch_bench_host), EVTEST_REFUSED);
    check_refused_alone(test);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->last_call, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->issuer_bytes, strlen(signin_fetch_bench_host));
    CHECK_EQ_U64(test, signin_fetch_bench_calls()->count, 0);
    signin_fetch_bench_refuse(false);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, book()->started, 1);
    CHECK_EQ_U64(test, book()->last_started.reason, SIGNIN_SCHEDULE);
    CHECK_EQ_U64(test, book()->last_started.call, 1);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK(test, signin_fetch_bench_in_flight());
}

CTEST_SUITE("signin_fetch_wait", {"a_wait_open_at_a_restart_is_settled", t_a_wait_open_at_a_restart_is_settled},
            {"a_call_in_flight_at_a_restart_ends_on_its_unknown_done",
             t_a_call_in_flight_at_a_restart_ends_on_its_unknown_done},
            {"a_wait_with_no_answer_ends_at_its_deadline", t_a_wait_with_no_answer_ends_at_its_deadline},
            {"an_answer_after_the_wait_ended_changes_nothing", t_an_answer_after_the_wait_ended_changes_nothing},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"an_outcome_it_does_not_know_ends_the_fetch", t_an_outcome_it_does_not_know_ends_the_fetch},
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_refused_start_step_starts_at_the_next_tick", t_a_refused_start_step_starts_at_the_next_tick})

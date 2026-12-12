#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_bench.h"

static signin_pace before;
static signin_pace pace;
static _Alignas(8) unsigned char record[512];

static const signin_fetch_bench_ledger *book(void) {
    return signin_fetch_bench_book();
}

static signin_fetch_status status_of(uint32_t call, uint8_t phase, uint8_t outcome) {
    signin_fetch_status status;
    memset(&status, 0, sizeof status);
    status.call = call;
    status.phase = phase;
    status.reason = SIGNIN_SCHEDULE;
    status.outcome = outcome;
    return status;
}

static evtest_rc fold_status(const signin_fetch_status *status) {
    return signin_fetch_bench_fold(SIGNIN_FETCH_BENCH_STATUS, status, sizeof *status, true);
}

static evtest_rc fold_issuer(uint16_t host_bytes, const char *host, uint32_t tail_bytes) {
    signin_issuer fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.host_bytes = host_bytes;
    memcpy(record, &fixed, sizeof fixed);
    memcpy(record + sizeof fixed, host, tail_bytes);
    return signin_fetch_bench_fold(SIGNIN_FETCH_BENCH_ISSUER, record, (uint32_t)sizeof fixed + tail_bytes, true);
}

static void t_stored_extreme_statuses_are_folded_with_care(ctest_t *test) {
    signin_fetch_status started = status_of(UINT32_MAX, SIGNIN_STARTED, 0);
    signin_fetch_status ended = status_of(UINT32_MAX, SIGNIN_ENDED, 250);
    memset(&pace, 0, sizeof pace);
    pace.issuer_bytes = (uint16_t)strlen(signin_fetch_bench_host);
    memcpy(pace.issuer, signin_fetch_bench_host, pace.issuer_bytes);
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_preset(&pace), EVTEST_OK);
    ended.retry_after_s = UINT32_MAX;
    ended.http_status = UINT16_MAX;
    ended.keys = 200;
    CHECK_EQ_I64(test, fold_status(&started), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, UINT32_MAX);
    CHECK_EQ_I64(test, fold_status(&ended), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->retry_after_s, UINT32_MAX);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->last_outcome, 250);
    for (uint32_t tick = 0; tick < 3598u; tick += 1000u) CHECK_EQ_I64(test, signin_fetch_bench_tick(999), EVTEST_OK);
    CHECK_EQ_U64(test, book()->started, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->start_age_s, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->ok_age_s, 4000);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 1);
    CHECK_EQ_U64(test, book()->last_started.call, 1);
}

static evtest_rc fold_hold(uint8_t slots) {
    signin_hold hold;
    memset(&hold, 0, sizeof hold);
    hold.slots = slots;
    return signin_fetch_bench_fold(SIGNIN_FETCH_BENCH_HOLD, &hold, sizeof hold, false);
}

static void t_the_hold_setting_lands_in_the_pace(ctest_t *test) {
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->hold_slots, 0);
    CHECK_EQ_I64(test, fold_hold(1), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->hold_slots, 1);
    CHECK_EQ_I64(test, fold_hold(SIGNIN_HOLD_SLOTS_MAX), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->hold_slots, SIGNIN_HOLD_SLOTS_MAX);
    CHECK_EQ_I64(test, fold_hold(0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->hold_slots, 0);
    CHECK_EQ_U64(test, book()->started, 0);
}

static void t_stored_counts_saturate(ctest_t *test) {
    signin_fetch_status ended = status_of(9, SIGNIN_ENDED, OUTCALL_OUTCOME_REFUSED);
    CHECK(test, signin_fetch_bench_open());
    memset(&pace, 0, sizeof pace);
    pace.in_flight = 9;
    pace.failures = 255;
    pace.fetches = UINT32_MAX;
    pace.failed_fetches = UINT32_MAX;
    CHECK_EQ_I64(test, signin_fetch_bench_preset(&pace), EVTEST_OK);
    CHECK_EQ_I64(test, fold_status(&ended), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failures, 255);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->fetches, UINT32_MAX);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failed_fetches, UINT32_MAX);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 0);
}

static void t_stored_issuers_out_of_bounds_change_nothing(ctest_t *test) {
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_issuer(signin_fetch_bench_host), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_start(2), EVTEST_OK);
    memcpy(&before, signin_fetch_bench_pace(), sizeof before);
    CHECK_EQ_I64(test, fold_issuer(300, "keys.other.example", 18), EVTEST_INVALID);
    CHECK_EQ_I64(test, fold_issuer(19, "keys.other.example", 18), EVTEST_INVALID);
    CHECK_EQ_I64(test, fold_issuer(UINT16_MAX, "", 0), EVTEST_INVALID);
    CHECK_EQ_MEM(test, signin_fetch_bench_pace(), sizeof before, &before, sizeof before);
    CHECK_EQ_I64(test, fold_issuer(18, "keys.other.example", 18), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->issuer_bytes, 18);
    CHECK_EQ_I64(test, fold_issuer(0, "", 0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->issuer_bytes, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->issuer[0], 0);
}

static void t_a_held_issuer_out_of_bounds_starts_nothing(ctest_t *test) {
    CHECK(test, signin_fetch_bench_open());
    memset(&pace, 0, sizeof pace);
    pace.issuer_bytes = 400;
    memset(pace.issuer, 'k', sizeof pace.issuer);
    CHECK_EQ_I64(test, signin_fetch_bench_preset(&pace), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_token(5), EVTEST_OK);
    CHECK_EQ_U64(test, book()->started, 0);
    pace.issuer_bytes = SIGNIN_HOST_MAX;
    CHECK_EQ_I64(test, signin_fetch_bench_preset(&pace), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, book()->started, 1);
}

static outcall_go go_of(uint32_t call, uint16_t service) {
    outcall_go sent;
    memset(&sent, 0, sizeof sent);
    sent.call = call;
    sent.service = service;
    sent.operation = 1;
    sent.attempt = 1;
    sent.budget_ms = 70000;
    sent.start_by_us = INT64_MAX;
    sent.deadline_us = INT64_MIN;
    return sent;
}

static void t_stored_gos_of_others_are_not_served(ctest_t *test) {
    outcall_go other_call = go_of(2, 1);
    outcall_go other_service = go_of(1, 2);
    outcall_go own = go_of(1, 1);
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_issuer(signin_fetch_bench_host), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_deliver(SIGNIN_FETCH_BENCH_GO, &other_call, sizeof other_call, true),
                 EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_deliver(SIGNIN_FETCH_BENCH_GO, &other_service, sizeof other_service, true),
                 EVTEST_OK);
    CHECK_EQ_U64(test, book()->requests, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->go_seq, 0);
    CHECK_EQ_I64(test, signin_fetch_bench_deliver(SIGNIN_FETCH_BENCH_GO, &own, sizeof own, true), EVTEST_OK);
    CHECK_EQ_U64(test, book()->requests, 1);
    CHECK_EQ_U64(test, book()->last_request.budget_ms, 15000);
    CHECK_EQ_I64(test, book()->last_request.start_by_us, INT64_MAX);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->go_seq, book()->last_request.go_seq);
    own.operation = 2;
    CHECK_EQ_I64(test, signin_fetch_bench_deliver(SIGNIN_FETCH_BENCH_GO, &own, sizeof own, true), EVTEST_OK);
    CHECK_EQ_U64(test, book()->requests, 1);
}

static void t_stored_answers_out_of_bounds_are_read_safely(ctest_t *test) {
    outcall_answered answered;
    evtest_event event;
    CHECK(test, signin_fetch_bench_begin());
    answered = signin_fetch_bench_answered_of(book()->last_go_seq, 0, 700);
    answered.exchanged = 9;
    event = (evtest_event){.kind = SIGNIN_FETCH_BENCH_ANSWERED, .len = sizeof answered, .payload = &answered,
                           .time_us = signin_fetch_bench_now(), .stored = true};
    CHECK_EQ_I64(test, signin_fetch_bench_kit_step(&event), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->last_outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->last_http_status, 0);
    CHECK(test, signin_fetch_bench_begin());
    answered = signin_fetch_bench_answered_of(book()->last_go_seq, 0, 200);
    answered.in_blob = 5;
    event.payload = &answered;
    CHECK_EQ_I64(test, signin_fetch_bench_kit_step(&event), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->last_outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_stored_phases_and_gos_out_of_range_change_nothing(ctest_t *test) {
    signin_fetch_status odd = status_of(1, 7, 0);
    signin_fetch_status ended_other = status_of(2, SIGNIN_ENDED, 0);
    outcall_go stray = go_of(0, 1);
    CHECK(test, signin_fetch_bench_begin());
    memcpy(&before, signin_fetch_bench_pace(), sizeof before);
    CHECK_EQ_I64(test, fold_status(&odd), EVTEST_OK);
    CHECK_EQ_I64(test, fold_status(&ended_other), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_fold(SIGNIN_FETCH_BENCH_GO, &stray, sizeof stray, true), EVTEST_OK);
    CHECK_EQ_MEM(test, signin_fetch_bench_pace(), sizeof before, &before, sizeof before);
}

static void t_a_stored_start_over_an_open_fetch_drops_the_old_go(ctest_t *test) {
    signin_fetch_status started;
    CHECK(test, signin_fetch_bench_begin());
    CHECK(test, signin_fetch_bench_pace()->go_seq != 0u);
    started = status_of(signin_fetch_bench_pace()->in_flight + 1u, SIGNIN_STARTED, 0);
    CHECK_EQ_I64(test, fold_status(&started), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, started.call);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->go_seq, 0);
    CHECK_EQ_I64(test, signin_fetch_bench_answer(200, "{\"keys\":[]}", 11), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_count(SIGNIN_FETCH_BENCH_RESULT), 0);
    CHECK_EQ_U64(test, book()->results, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, started.call);
}

CTEST_SUITE("signin_fetch_stored",
            {"the_hold_setting_lands_in_the_pace", t_the_hold_setting_lands_in_the_pace},
            {"stored_extreme_statuses_are_folded_with_care", t_stored_extreme_statuses_are_folded_with_care},
            {"stored_counts_saturate", t_stored_counts_saturate},
            {"stored_issuers_out_of_bounds_change_nothing", t_stored_issuers_out_of_bounds_change_nothing},
            {"a_held_issuer_out_of_bounds_starts_nothing", t_a_held_issuer_out_of_bounds_starts_nothing},
            {"stored_gos_of_others_are_not_served", t_stored_gos_of_others_are_not_served},
            {"stored_answers_out_of_bounds_are_read_safely", t_stored_answers_out_of_bounds_are_read_safely},
            {"stored_phases_and_gos_out_of_range_change_nothing",
             t_stored_phases_and_gos_out_of_range_change_nothing},
            {"a_stored_start_over_an_open_fetch_drops_the_old_go", t_a_stored_start_over_an_open_fetch_drops_the_old_go})

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_bench.h"

typedef enum { FRESH, KEYS_NEW, KEYS_MINUTE_OLD, ASKED, BUSY, BACKING_OFF, STATES } state_kind;

typedef enum {
    TICK,
    FETCH_NOW,
    ISSUER,
    TOKEN_UNKNOWN_KEY,
    TOKEN_NO_KEYS,
    TOKEN_OTHER,
    DONE_MATCHING,
    DONE_OTHER_CALL,
    DONE_OTHER_SERVICE,
    INPUTS
} input_kind;

enum { BUSY_CALL = 7, NOTHING = 0, ENDED = 9, VERDICT_NO_KEYS = 5, VERDICT_KID_UNKNOWN = 7 };

static signin_pace pace;

static void state_of(state_kind which) {
    memset(&pace, 0, sizeof pace);
    pace.issuer_bytes = (uint16_t)strlen(signin_fetch_bench_host);
    memcpy(pace.issuer, signin_fetch_bench_host, pace.issuer_bytes);
    if (which == FRESH) return;
    pace.last_call = BUSY_CALL - 1;
    pace.fetches = 1;
    pace.start_age_s = which == KEYS_MINUTE_OLD ? 62u : 11u;
    pace.ok_age_s = which == KEYS_MINUTE_OLD ? 61u : 10u;
    pace.asked = which == ASKED ? 1u : 0u;
    if (which == BUSY) {
        pace.last_call = BUSY_CALL;
        pace.in_flight = BUSY_CALL;
        pace.ok_age_s = 4000;
    }
    if (which == BACKING_OFF) {
        pace.failures = 2;
        pace.start_age_s = 100;
        pace.failure_age_s = 99;
        pace.ok_age_s = 2000;
    }
}

static outcall_done done_of(uint32_t call, uint16_t service) {
    outcall_done done;
    memset(&done, 0, sizeof done);
    done.call = call;
    done.service = service;
    done.operation = 1;
    done.http_status = 200;
    done.attempts = 1;
    return done;
}

static evtest_rc apply(input_kind which) {
    outcall_done done = done_of(which == DONE_OTHER_CALL ? BUSY_CALL + 1 : BUSY_CALL,
                                which == DONE_OTHER_SERVICE ? 2u : 1u);
    if (which == TICK) return signin_fetch_bench_tick(0);
    if (which == FETCH_NOW) return signin_fetch_bench_fetch_now();
    if (which == ISSUER) return signin_fetch_bench_issuer(signin_fetch_bench_host);
    if (which == TOKEN_UNKNOWN_KEY) return signin_fetch_bench_token(VERDICT_KID_UNKNOWN);
    if (which == TOKEN_NO_KEYS) return signin_fetch_bench_token(VERDICT_NO_KEYS);
    if (which == TOKEN_OTHER) return signin_fetch_bench_token(0);
    return signin_fetch_bench_deliver(SIGNIN_FETCH_BENCH_DONE, &done, sizeof done, false);
}

static uint8_t tick_expected(state_kind state) {
    if (state == FRESH) return SIGNIN_SCHEDULE;
    return state == ASKED ? SIGNIN_MANUAL : NOTHING;
}

static uint8_t token_expected(state_kind state, input_kind input) {
    if (state != FRESH && state != KEYS_MINUTE_OLD) return NOTHING;
    return input == TOKEN_UNKNOWN_KEY ? SIGNIN_UNKNOWN_KEY : SIGNIN_NO_KEYS;
}

static uint8_t expected(state_kind state, input_kind input) {
    if (input == TICK) return tick_expected(state);
    if (input == ISSUER) return state == BUSY ? NOTHING : SIGNIN_START;
    if (input == TOKEN_UNKNOWN_KEY || input == TOKEN_NO_KEYS) return token_expected(state, input);
    if (input == DONE_MATCHING) return state == BUSY ? ENDED : NOTHING;
    return NOTHING;
}

static uint8_t observed(void) {
    const signin_fetch_bench_ledger *book = signin_fetch_bench_book();
    if (book->ended > 0u) return book->started == 0u && book->wants == 0u ? ENDED : 99u;
    if (book->started == 0u) return book->wants == 0u ? NOTHING : 98u;
    if (book->started != 1u || book->wants != 1u || book->last_want.call != book->last_started.call) return 97u;
    return book->last_started.reason;
}

static void check_cell(ctest_t *test, state_kind state, input_kind input) {
    uint64_t cell = (uint64_t)state * 100u + (uint64_t)input * 1000u;
    state_of(state);
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_preset(&pace), EVTEST_OK);
    CHECK_EQ_I64(test, (int64_t)cell + apply(input), (int64_t)cell + EVTEST_OK);
    CHECK_EQ_U64(test, cell + observed(), cell + expected(state, input));
}

static void t_every_state_and_input_gives_the_table_output(ctest_t *test) {
    for (int state = 0; state < STATES; state++) {
        for (int input = 0; input < INPUTS; input++) check_cell(test, (state_kind)state, (input_kind)input);
    }
}

static void t_start_emits_started_then_want(ctest_t *test) {
    ev_head first;
    ev_head second;
    state_of(KEYS_MINUTE_OLD);
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_preset(&pace), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_tick_at(signin_fetch_bench_now(), 3600), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&signin_fetch_bench_kit()->bench), 3);
    CHECK(test, evtest_output(&signin_fetch_bench_kit()->bench, 0, &first, NULL));
    CHECK(test, evtest_output(&signin_fetch_bench_kit()->bench, 1, &second, NULL));
    CHECK_EQ_U64(test, first.kind, SIGNIN_FETCH_BENCH_STATUS);
    CHECK_EQ_U64(test, second.kind, SIGNIN_FETCH_BENCH_WANT);
    CHECK(test, evtest_output(&signin_fetch_bench_kit()->bench, 2, &second, NULL));
    CHECK_EQ_U64(test, second.kind, SIGNIN_FETCH_BENCH_WAKE);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_started.call, BUSY_CALL);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_want.call, BUSY_CALL);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_started.phase, SIGNIN_STARTED);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_started.outcome, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, BUSY_CALL);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->start_age_s, 0);
}

static void t_call_numbers_skip_zero_after_the_last(ctest_t *test) {
    state_of(FRESH);
    pace.last_call = UINT32_MAX;
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_preset(&pace), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_started.call, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_want.call, 1);
    pace.last_call = UINT32_MAX - 1u;
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_preset(&pace), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_started.call, UINT32_MAX);
}

static void t_ended_carries_the_outcome_and_the_parse_result(ctest_t *test) {
    outcall_done done = done_of(BUSY_CALL, 1);
    keyset_done_t result = {1, 2, 3, KEYSET_E_SHAPE, {0}};
    const signin_fetch_status *ended = &signin_fetch_bench_book()->last_ended;
    done.outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    done.retry_after_s = 45;
    memcpy(done.done_arg, &result, sizeof result);
    state_of(BUSY);
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_preset(&pace), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_deliver(SIGNIN_FETCH_BENCH_DONE, &done, sizeof done, false), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->ended, 1);
    CHECK_EQ_U64(test, ended->call, BUSY_CALL);
    CHECK_EQ_U64(test, ended->phase, SIGNIN_ENDED);
    CHECK_EQ_U64(test, ended->outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, ended->keys, 1);
    CHECK_EQ_U64(test, ended->skipped, 2);
    CHECK_EQ_U64(test, ended->dropped, 3);
    CHECK_EQ_U64(test, ended->http_status, 200);
    CHECK_EQ_U64(test, ended->retry_after_s, 45);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failures, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failed_fetches, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->fetches, 2);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->last_outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->retry_after_s, 45);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failure_age_s, 0);
}

static void t_a_success_resets_the_failures(ctest_t *test) {
    outcall_done done = done_of(BUSY_CALL, 1);
    keyset_done_t result = {3, 1, 0, 0, {0}};
    memcpy(done.done_arg, &result, sizeof result);
    state_of(BUSY);
    pace.failures = 4;
    pace.ok_age_s = 9000;
    pace.last_outcome = OUTCALL_OUTCOME_LIMITED;
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_preset(&pace), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_deliver(SIGNIN_FETCH_BENCH_DONE, &done, sizeof done, false), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failures, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->ok_age_s, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->n_keys, 3);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->n_skipped, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->last_outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failed_fetches, 0);
}

CTEST_SUITE("signin_fetch_react",
            {"every_state_and_input_gives_the_table_output", t_every_state_and_input_gives_the_table_output},
            {"start_emits_started_then_want", t_start_emits_started_then_want},
            {"call_numbers_skip_zero_after_the_last", t_call_numbers_skip_zero_after_the_last},
            {"ended_carries_the_outcome_and_the_parse_result", t_ended_carries_the_outcome_and_the_parse_result},
            {"a_success_resets_the_failures", t_a_success_resets_the_failures})

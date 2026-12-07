#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum {
    NOON = BENCH_NOON,
    DAY = BENCH_DAY,
    QUIET = 100000,
    SHORT_LIFE = 300,
    HTTP_UNAUTHORIZED = 401,
    HTTP_FORBIDDEN = 403,
    SECRET_BYTE = 0x6B
};

static viva_sync_sync image;

static const viva_sync_sync *state(void) {
    return viva_sync_bench_sync();
}

static bool account_running(uint32_t token_left) {
    if (!viva_sync_bench_reset() || !viva_sync_bench_wallet(BENCH_WALLET, 1)) return false;
    viva_sync_bench_at(NOON);
    image = *state();
    for (uint32_t count = VIVA_SYNC_COUNT_WALLETS; count <= VIVA_SYNC_COUNT_PASS_IDLE; count++) image.left_s[count] = QUIET;
    image.left_s[VIVA_SYNC_COUNT_TOKEN] = token_left;
    image.account_active = 1;
    image.account_from_utc = NOON - DAY;
    image.account_page = 2;
    return viva_sync_bench_preset(&image);
}

static bool all_zero(const uint8_t *bytes, uint32_t length) {
    for (uint32_t index = 0; index < length; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static void t_token_never_in_an_event(ctest_t *test) {
    viva_done_token given = bench_token(BENCH_LIFE_S);
    viva_done_token kept;
    viva_started started;
    outcall_want want;
    outcall_done done;
    viva_ended ended;
    CHECK(test, account_running(0) && bench_tick(0));
    started = bench_chosen();
    CHECK_EQ_U64(test, started.operation, VIVA_OP_TOKEN);
    CHECK(test, viva_sync_bench_output(VIVA_OUTCALL_WANT, &want, sizeof want));
    CHECK_EQ_MEM(test, want.arg, sizeof want.arg, started.arg, sizeof started.arg);
    CHECK(test, all_zero(want.reserved, sizeof want.reserved));
    memset(given.reserved_gap, SECRET_BYTE, sizeof given.reserved_gap);
    memset(given.reserved, SECRET_BYTE, sizeof given.reserved);
    done = bench_outcall_done(OUTCALL_OUTCOME_OK, &given);
    CHECK_EQ_I64(test, viva_sync_bench_deliver(VIVA_OUTCALL_DONE, &done, sizeof done, true), EVTEST_OK);
    CHECK(test, viva_sync_bench_output(VIVA_ENDED, &ended, sizeof ended));
    memcpy(&kept, ended.done, sizeof kept);
    CHECK_EQ_U64(test, kept.expires_in_s, BENCH_LIFE_S);
    CHECK_EQ_U64(test, kept.answer, VIVA_ANSWER_TOKEN);
    CHECK(test, all_zero(kept.reserved_gap, sizeof kept.reserved_gap));
    CHECK(test, all_zero(kept.reserved, sizeof kept.reserved));
    CHECK(test, viva_done_token_valid(&kept));
}

static void t_the_token_is_renewed_when_its_seconds_left_reach_the_margin(ctest_t *test) {
    viva_started started;
    CHECK(test, account_running(VIVA_SYNC_TOKEN_MARGIN_S + 2u));
    CHECK(test, bench_pick_in(1, &started));
    CHECK_EQ_U64(test, started.operation, VIVA_OP_ACCOUNT_TXNS);
    CHECK(test, bench_pick_in(2, &started));
    CHECK_EQ_U64(test, started.operation, VIVA_OP_TOKEN);
    CHECK_EQ_U64(test, ((const viva_arg *)(const void *)started.arg)->page, 2);
}

static void back_to_page_two(viva_sync_sync *edited) {
    edited->account_page = 2;
}

static uint32_t calls_until_renewal(uint16_t *renewed_by) {
    viva_done done = viva_sync_bench_done(VIVA_ANSWER_DATA, 0, 0);
    uint32_t seconds = 0;
    *renewed_by = VIVA_OP_NONE;
    while (seconds < 2 * SHORT_LIFE && *renewed_by != VIVA_OP_TOKEN) {
        viva_sync_bench_at(bench_now() + 1);
        seconds++;
        if (!bench_tick(0)) return UINT32_MAX;
        *renewed_by = bench_chosen().operation;
        if (*renewed_by == VIVA_OP_ACCOUNT_TXNS && bench_answer(OUTCALL_OUTCOME_OK, &done) != EVTEST_OK) return 0;
        if (*renewed_by == VIVA_OP_ACCOUNT_TXNS && !bench_edit(back_to_page_two)) return 0;
    }
    return seconds;
}

static void t_a_short_token_is_renewed_before_it_expires(ctest_t *test) {
    viva_done_token token = bench_token(SHORT_LIFE);
    uint16_t renewed_by;
    uint32_t seconds;
    CHECK(test, account_running(0) && bench_tick(0));
    CHECK_EQ_U64(test, bench_chosen().operation, VIVA_OP_TOKEN);
    CHECK_EQ_I64(test, bench_answer(OUTCALL_OUTCOME_OK, &token), EVTEST_OK);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_TOKEN], SHORT_LIFE);
    CHECK_EQ_U64(test, state()->account_page, 2);
    seconds = calls_until_renewal(&renewed_by);
    CHECK_EQ_U64(test, renewed_by, VIVA_OP_TOKEN);
    CHECK(test, seconds >= SHORT_LIFE - VIVA_SYNC_TOKEN_MARGIN_S && seconds <= SHORT_LIFE - VIVA_SYNC_TOKEN_MARGIN_S + 3u);
}

static void t_a_search_without_a_token_asks_for_the_token(ctest_t *test) {
    viva_started started;
    viva_arg arg;
    CHECK(test, account_running(0) && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_U64(test, started.operation, VIVA_OP_TOKEN);
    CHECK_EQ_I64(test, arg.from_utc, NOON - DAY);
    CHECK_EQ_U64(test, arg.page, 2);
    CHECK_EQ_U64(test, arg.wallet, BENCH_WALLET);
}

static void t_an_expired_token_or_one_inside_the_margin_is_replaced(ctest_t *test) {
    viva_started started;
    CHECK(test, account_running(VIVA_SYNC_TOKEN_MARGIN_S + 1u) && bench_pick_in(1, &started));
    CHECK_EQ_U64(test, started.operation, VIVA_OP_TOKEN);
    CHECK(test, account_running(1) && bench_pick_in(1, &started));
    CHECK_EQ_U64(test, started.operation, VIVA_OP_TOKEN);
    CHECK(test, account_running(VIVA_SYNC_TOKEN_MARGIN_S + 2u) && bench_pick_in(1, &started));
    CHECK_EQ_U64(test, started.operation, VIVA_OP_ACCOUNT_TXNS);
}

static uint32_t token_after(uint16_t operation, uint8_t outcome, uint16_t http_status) {
    viva_ended ended;
    if (!account_running(BENCH_LIFE_S)) return UINT32_MAX;
    image = *state();
    if (!bench_call(operation)) return UINT32_MAX;
    ended = bench_ending(VIVA_NOTE_NONE, outcome, NULL);
    ended.http_status = http_status;
    if (!bench_ended(&ended)) return UINT32_MAX;
    return state()->left_s[VIVA_SYNC_COUNT_TOKEN];
}

static void t_a_401_on_the_search_drops_the_token_and_a_403_keeps_it(ctest_t *test) {
    CHECK_EQ_U64(test, token_after(VIVA_OP_ACCOUNT_TXNS, OUTCALL_OUTCOME_UNAUTHORIZED, HTTP_UNAUTHORIZED), 0);
    CHECK_EQ_U64(test, token_after(VIVA_OP_ACCOUNT_TXNS, OUTCALL_OUTCOME_UNAUTHORIZED, HTTP_FORBIDDEN), BENCH_LIFE_S);
    CHECK_EQ_U64(test, token_after(VIVA_OP_WALLETS, OUTCALL_OUTCOME_UNAUTHORIZED, HTTP_UNAUTHORIZED), BENCH_LIFE_S);
}

static void t_a_limited_token_call_is_limited_and_drops_the_token(ctest_t *test) {
    CHECK_EQ_U64(test, token_after(VIVA_OP_TOKEN, OUTCALL_OUTCOME_LIMITED, 429), 0);
    CHECK_EQ_U64(test, state()->limited_streak, 1);
    CHECK_EQ_U64(test, token_after(VIVA_OP_TOKEN, OUTCALL_OUTCOME_UNAUTHORIZED, HTTP_UNAUTHORIZED), 0);
    CHECK_EQ_U64(test, state()->fail_streak, 1);
    CHECK_EQ_U64(test, state()->account_page, 2);
}

static void t_a_token_answer_out_of_range_is_a_failure(ctest_t *test) {
    viva_done_token token = bench_token(VIVA_TOKEN_LIFE_MAX_S + 1u);
    viva_ended ended;
    CHECK(test, account_running(0) && bench_call(VIVA_OP_TOKEN));
    ended = bench_ending(VIVA_NOTE_NONE, OUTCALL_OUTCOME_OK, &token);
    CHECK(test, bench_ended(&ended));
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_TOKEN], 0);
    CHECK_EQ_U64(test, state()->fail_streak, 1);
    CHECK_EQ_U64(test, state()->failing, 1);
}

static void t_a_restart_forgets_the_token(ctest_t *test) {
    CHECK(test, account_running(BENCH_LIFE_S));
    CHECK_EQ_I64(test, viva_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_TOKEN], 0);
}

CTEST_SUITE("viva_sync_token",
            {"token_never_in_an_event", t_token_never_in_an_event},
            {"the_token_is_renewed_when_its_seconds_left_reach_the_margin",
             t_the_token_is_renewed_when_its_seconds_left_reach_the_margin},
            {"a_short_token_is_renewed_before_it_expires", t_a_short_token_is_renewed_before_it_expires},
            {"a_search_without_a_token_asks_for_the_token", t_a_search_without_a_token_asks_for_the_token},
            {"an_expired_token_or_one_inside_the_margin_is_replaced",
             t_an_expired_token_or_one_inside_the_margin_is_replaced},
            {"a_401_on_the_search_drops_the_token_and_a_403_keeps_it",
             t_a_401_on_the_search_drops_the_token_and_a_403_keeps_it},
            {"a_limited_token_call_is_limited_and_drops_the_token",
             t_a_limited_token_call_is_limited_and_drops_the_token},
            {"a_token_answer_out_of_range_is_a_failure", t_a_token_answer_out_of_range_is_a_failure},
            {"a_restart_forgets_the_token", t_a_restart_forgets_the_token})

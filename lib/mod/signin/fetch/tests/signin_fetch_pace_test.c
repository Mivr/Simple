#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_bench.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_doc.h"

enum { VERDICT_NO_KEYS = 5, VERDICT_KID_UNKNOWN = 7 };

static signin_fetch_doc doc;
static signin_pace first;
static signin_pace second;

static signin_pace *known(signin_pace *pace) {
    memset(pace, 0, sizeof *pace);
    pace->issuer_bytes = (uint16_t)strlen(signin_fetch_bench_host);
    memcpy(pace->issuer, signin_fetch_bench_host, pace->issuer_bytes);
    return pace;
}

static signin_pace *fresh_keys(signin_pace *pace, uint32_t ok_age_s) {
    known(pace);
    pace->last_call = 6;
    pace->fetches = 1;
    pace->start_age_s = ok_age_s + 1u;
    pace->ok_age_s = ok_age_s;
    return pace;
}

static signin_pace *failing(signin_pace *pace, uint8_t failures, uint32_t start_age_s, uint32_t retry_after_s) {
    fresh_keys(pace, start_age_s + 5000u);
    pace->failures = failures;
    pace->fetches = failures;
    pace->start_age_s = start_age_s;
    pace->failure_age_s = start_age_s;
    pace->retry_after_s = retry_after_s;
    return pace;
}

static uint8_t tick_starts(const signin_pace *pace, uint32_t missed) {
    if (!signin_fetch_bench_open() || signin_fetch_bench_preset(pace) != EVTEST_OK) return 99;
    if (signin_fetch_bench_tick(missed) != EVTEST_OK) return 98;
    if (signin_fetch_bench_book()->started == 0u) return 0;
    return signin_fetch_bench_book()->last_started.reason;
}

static uint8_t token_starts(const signin_pace *pace, uint8_t verdict) {
    if (!signin_fetch_bench_open() || signin_fetch_bench_preset(pace) != EVTEST_OK) return 99;
    if (signin_fetch_bench_token(verdict) != EVTEST_OK) return 98;
    if (signin_fetch_bench_book()->started == 0u) return 0;
    return signin_fetch_bench_book()->last_started.reason;
}

static void expect_wait(ctest_t *test, uint8_t failures, uint32_t retry_after_s, uint32_t wait_s) {
    uint64_t row = (uint64_t)wait_s * 1000u;
    CHECK_EQ_U64(test, row + tick_starts(failing(&first, failures, wait_s - 2u, retry_after_s), 0), row);
    CHECK_EQ_U64(test, row + tick_starts(failing(&first, failures, wait_s - 1u, retry_after_s), 0),
                 row + SIGNIN_SCHEDULE);
}

static void t_backoff_doubles_to_900(ctest_t *test) {
    expect_wait(test, 1, 0, 60);
    expect_wait(test, 2, 0, 120);
    expect_wait(test, 3, 0, 240);
    expect_wait(test, 4, 0, 480);
    expect_wait(test, 5, 0, 900);
    expect_wait(test, 6, 0, 900);
    expect_wait(test, 64, 0, 900);
    expect_wait(test, 255, 0, 900);
}

static void t_retry_after_capped_at_3600(ctest_t *test) {
    expect_wait(test, 1, 30, 60);
    expect_wait(test, 1, 1800, 1800);
    expect_wait(test, 1, 3600, 3600);
    expect_wait(test, 1, 7200, 3600);
    expect_wait(test, 1, UINT32_MAX, 3600);
    expect_wait(test, 9, 0, 900);
}

static void t_never_fetched_is_due_at_the_first_tick(ctest_t *test) {
    CHECK_EQ_U64(test, tick_starts(known(&first), 0), SIGNIN_SCHEDULE);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_started.call, 1);
    first.ok_age_s = UINT32_MAX;
    CHECK_EQ_U64(test, tick_starts(&first, 0), SIGNIN_SCHEDULE);
}

static void t_keys_are_due_again_after_an_hour(ctest_t *test) {
    CHECK_EQ_U64(test, tick_starts(fresh_keys(&first, 3598), 0), 0);
    CHECK_EQ_U64(test, tick_starts(fresh_keys(&first, 3599), 0), SIGNIN_SCHEDULE);
    CHECK_EQ_U64(test, tick_starts(fresh_keys(&first, 0), 0), 0);
}

static void t_after_failures_the_fetch_waits_for_the_backoff(ctest_t *test) {
    CHECK_EQ_U64(test, tick_starts(failing(&first, 1, 58, 0), 0), 0);
    CHECK_EQ_U64(test, tick_starts(failing(&first, 1, 59, 0), 0), SIGNIN_SCHEDULE);
    CHECK_EQ_U64(test, tick_starts(failing(&first, 3, 238, 0), 0), 0);
    CHECK_EQ_U64(test, tick_starts(failing(&first, 3, 239, 0), 0), SIGNIN_SCHEDULE);
}

static void t_asked_is_due_at_once(ctest_t *test) {
    fresh_keys(&first, 1)->asked = 1;
    failing(&second, 5, 1, 3600)->asked = 1;
    CHECK_EQ_U64(test, tick_starts(&first, 0), SIGNIN_MANUAL);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->asked, 0);
    CHECK_EQ_U64(test, tick_starts(&second, 0), SIGNIN_MANUAL);
}

static void t_trigger_waits_a_minute_after_the_last_start(ctest_t *test) {
    CHECK_EQ_U64(test, token_starts(known(&first), VERDICT_NO_KEYS), SIGNIN_NO_KEYS);
    fresh_keys(&second, 10)->start_age_s = 59;
    CHECK_EQ_U64(test, token_starts(&second, VERDICT_NO_KEYS), 0);
    second.start_age_s = 60;
    CHECK_EQ_U64(test, token_starts(&second, VERDICT_NO_KEYS), SIGNIN_NO_KEYS);
    CHECK_EQ_U64(test, token_starts(&second, VERDICT_KID_UNKNOWN), SIGNIN_UNKNOWN_KEY);
    CHECK_EQ_U64(test, token_starts(&second, 0), 0);
    CHECK_EQ_U64(test, token_starts(&second, 6), 0);
}

static void t_trigger_waits_for_the_backoff_when_it_is_longer(ctest_t *test) {
    CHECK_EQ_U64(test, token_starts(failing(&first, 2, 119, 0), VERDICT_NO_KEYS), 0);
    CHECK_EQ_U64(test, token_starts(failing(&first, 2, 120, 0), VERDICT_NO_KEYS), SIGNIN_NO_KEYS);
    CHECK_EQ_U64(test, token_starts(failing(&first, 1, 1799, 1800), VERDICT_KID_UNKNOWN), 0);
    CHECK_EQ_U64(test, token_starts(failing(&first, 1, 1800, 1800), VERDICT_KID_UNKNOWN), SIGNIN_UNKNOWN_KEY);
}

static void t_keys_wanted_spaced_one_a_minute(ctest_t *test) {
    static const char *const kids[] = {"key-one"};
    CHECK(test, signin_fetch_bench_begin());
    signin_fetch_doc_of(&doc, kids, 1);
    CHECK_EQ_I64(test, signin_fetch_bench_answer(200, doc.text, doc.bytes), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_token(VERDICT_KID_UNKNOWN), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 1);
    for (uint32_t tick = 0; tick < 59u; tick++) CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->start_age_s, 59);
    CHECK_EQ_I64(test, signin_fetch_bench_token(VERDICT_KID_UNKNOWN), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 1);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_token(VERDICT_KID_UNKNOWN), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 2);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_started.reason, SIGNIN_UNKNOWN_KEY);
    CHECK_EQ_I64(test, signin_fetch_bench_token(VERDICT_KID_UNKNOWN), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 2);
}

static void t_a_trigger_counts_the_seconds_that_passed_without_ticks(ctest_t *test) {
    static const char *const kids[] = {"key-one"};
    CHECK(test, signin_fetch_bench_begin());
    signin_fetch_doc_of(&doc, kids, 1);
    CHECK_EQ_I64(test, signin_fetch_bench_answer(200, doc.text, doc.bytes), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 1);
    signin_fetch_bench_pass(SIGNIN_PACE_TRIGGER_GAP_S - 2u);
    CHECK_EQ_I64(test, signin_fetch_bench_token(VERDICT_KID_UNKNOWN), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 1);
    signin_fetch_bench_pass(SIGNIN_PACE_TRIGGER_GAP_S);
    CHECK_EQ_I64(test, signin_fetch_bench_token(VERDICT_KID_UNKNOWN), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 2);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_started.reason, SIGNIN_UNKNOWN_KEY);
}

static void t_fetch_now_starts_at_the_next_tick(ctest_t *test) {
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_preset(fresh_keys(&first, 5)), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_fetch_now(), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->asked, 1);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_started.reason, SIGNIN_MANUAL);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_started.call, 7);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->asked, 0);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->gos, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 1);
}

static void t_no_fetch_without_a_known_issuer(ctest_t *test) {
    known(&first)->issuer_bytes = 0;
    memcpy(known(&second)->issuer, "Keys.Team", 9);
    second.issuer_bytes = 9;
    CHECK_EQ_U64(test, tick_starts(&first, 0), 0);
    CHECK_EQ_U64(test, token_starts(&first, VERDICT_NO_KEYS), 0);
    CHECK_EQ_U64(test, tick_starts(&second, 0), 0);
    CHECK_EQ_U64(test, token_starts(&second, VERDICT_NO_KEYS), 0);
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_issuer("Keys.Team"), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 0);
    CHECK_EQ_I64(test, signin_fetch_bench_issuer("keys.team.example/x"), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 0);
}

CTEST_SUITE("signin_fetch_pace", {"backoff_doubles_to_900", t_backoff_doubles_to_900},
            {"retry_after_capped_at_3600", t_retry_after_capped_at_3600},
            {"never_fetched_is_due_at_the_first_tick", t_never_fetched_is_due_at_the_first_tick},
            {"keys_are_due_again_after_an_hour", t_keys_are_due_again_after_an_hour},
            {"after_failures_the_fetch_waits_for_the_backoff", t_after_failures_the_fetch_waits_for_the_backoff},
            {"asked_is_due_at_once", t_asked_is_due_at_once},
            {"trigger_waits_a_minute_after_the_last_start", t_trigger_waits_a_minute_after_the_last_start},
            {"trigger_waits_for_the_backoff_when_it_is_longer", t_trigger_waits_for_the_backoff_when_it_is_longer},
            {"keys_wanted_spaced_one_a_minute", t_keys_wanted_spaced_one_a_minute},
            {"a_trigger_counts_the_seconds_that_passed_without_ticks", t_a_trigger_counts_the_seconds_that_passed_without_ticks},
            {"fetch_now_starts_at_the_next_tick", t_fetch_now_starts_at_the_next_tick},
            {"no_fetch_without_a_known_issuer", t_no_fetch_without_a_known_issuer})

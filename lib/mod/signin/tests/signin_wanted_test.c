#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/tests/signin_bench.h"

static uint8_t wanted_on_received(signin_bench_call call) {
    if (signin_bench_received(&call, signin_bench_t0) != EVTEST_OK) return 255;
    return signin_bench_wanted();
}

static uint8_t wanted_on_refused(signin_bench_call call) {
    if (signin_bench_refused(&call, signin_bench_t0) != EVTEST_OK) return 255;
    return signin_bench_wanted();
}

static void t_no_keys_asks_for_keys(ctest_t *test) {
    CHECK(test, signin_bench_open());
    CHECK_EQ_U64(test, wanted_on_received(signin_bench_checked(5, 1, "5c1f0e7a")), SIGNIN_NO_KEYS);
    CHECK_EQ_U64(test, signin_bench_count(SIGNIN_BENCH_WANTED), 1);
    CHECK_EQ_U64(test, wanted_on_received(signin_bench_checked(5, 2, NULL)), SIGNIN_NO_KEYS);
}

static void t_an_unknown_kid_asks_for_keys(ctest_t *test) {
    CHECK(test, signin_bench_open());
    CHECK_EQ_U64(test, wanted_on_received(signin_bench_checked(7, 1, "9d22a6b1")), SIGNIN_UNKNOWN_KEY);
    CHECK_EQ_U64(test, signin_bench_count(SIGNIN_BENCH_WANTED), 1);
}

static void t_other_verdicts_ask_for_nothing(ctest_t *test) {
    CHECK(test, signin_bench_open());
    for (uint8_t verdict = 0; verdict <= 15u; verdict++) {
        if (verdict == 5u || verdict == 7u) continue;
        CHECK_EQ_U64(test, wanted_on_received(signin_bench_checked(verdict, 1, "5c1f0e7a")), 0);
        CHECK_EQ_U64(test, signin_bench_count(SIGNIN_BENCH_WANTED), 0);
    }
}

static void t_an_unchecked_request_asks_for_nothing(ctest_t *test) {
    signin_bench_call call = signin_bench_checked(5, 1, "5c1f0e7a");
    CHECK(test, signin_bench_open());
    call.check.checked = 0;
    CHECK_EQ_U64(test, wanted_on_received(call), 0);
    CHECK_EQ_U64(test, evtest_output_count(&signin_bench_kit()->bench), 0);
    call.check.verdict = 7;
    CHECK_EQ_U64(test, wanted_on_refused(call), 0);
    CHECK_EQ_U64(test, evtest_output_count(&signin_bench_kit()->bench), 0);
}

static void t_a_refused_request_with_no_keys_asks_for_keys(ctest_t *test) {
    signin_bench_call call = signin_bench_checked(5, 1, "5c1f0e7a");
    CHECK(test, signin_bench_open());
    call.reason = HTTP_REFUSED_ORIGIN;
    CHECK_EQ_U64(test, wanted_on_refused(call), SIGNIN_NO_KEYS);
    call = signin_bench_checked(7, 1, "9d22a6b1");
    call.reason = HTTP_REFUSED_ENDPOINT;
    CHECK_EQ_U64(test, wanted_on_refused(call), SIGNIN_UNKNOWN_KEY);
    CHECK_EQ_U64(test, signin_bench_count(SIGNIN_BENCH_LINE), 1);
}

static void t_keys_are_asked_for_while_lines_are_suppressed(ctest_t *test) {
    CHECK(test, signin_bench_open());
    for (uint32_t request = 0; request < SIGNIN_LIMITER_LINES + 3u; request++) {
        CHECK_EQ_U64(test, wanted_on_received(signin_bench_checked(5, 1, "5c1f0e7a")), SIGNIN_NO_KEYS);
        CHECK_EQ_U64(test, signin_bench_count(SIGNIN_BENCH_LINE), request < SIGNIN_LIMITER_LINES ? 1u : 0u);
    }
    CHECK_EQ_U64(test, signin_bench_limiter()->suppressed, 3);
}

static void t_the_keys_are_asked_for_before_the_line(ctest_t *test) {
    ev_head head;
    CHECK(test, signin_bench_open());
    CHECK_EQ_U64(test, wanted_on_received(signin_bench_checked(5, 1, "5c1f0e7a")), SIGNIN_NO_KEYS);
    CHECK_EQ_U64(test, evtest_output_count(&signin_bench_kit()->bench), 2);
    CHECK(test, evtest_output(&signin_bench_kit()->bench, 0, &head, NULL));
    CHECK_EQ_U64(test, head.kind, SIGNIN_BENCH_WANTED);
    CHECK(test, evtest_output(&signin_bench_kit()->bench, 1, &head, NULL));
    CHECK_EQ_U64(test, head.kind, SIGNIN_BENCH_LINE);
}

static void t_ticks_and_issuers_ask_for_nothing(ctest_t *test) {
    CHECK(test, signin_bench_open());
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&signin_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, signin_bench_issuer(signin_bench_host, signin_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&signin_bench_kit()->bench), 0);
}

CTEST_SUITE("signin_wanted", {"no_keys_asks_for_keys", t_no_keys_asks_for_keys},
            {"an_unknown_kid_asks_for_keys", t_an_unknown_kid_asks_for_keys},
            {"other_verdicts_ask_for_nothing", t_other_verdicts_ask_for_nothing},
            {"an_unchecked_request_asks_for_nothing", t_an_unchecked_request_asks_for_nothing},
            {"a_refused_request_with_no_keys_asks_for_keys", t_a_refused_request_with_no_keys_asks_for_keys},
            {"keys_are_asked_for_while_lines_are_suppressed", t_keys_are_asked_for_while_lines_are_suppressed},
            {"the_keys_are_asked_for_before_the_line", t_the_keys_are_asked_for_before_the_line},
            {"ticks_and_issuers_ask_for_nothing", t_ticks_and_issuers_ask_for_nothing})

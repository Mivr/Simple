#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/tests/signin_bench.h"

static const int64_t second = SIGNIN_BENCH_SECOND;

static bool logged_once(int64_t time_us) {
    signin_bench_call call = signin_bench_checked(0, 2, "5c1f0e7a");
    return signin_bench_received(&call, time_us) == EVTEST_OK && signin_bench_count(SIGNIN_BENCH_LINE) == 1u;
}

static bool suppressed_once(int64_t time_us) {
    signin_bench_call call = signin_bench_checked(0, 2, "5c1f0e7a");
    return signin_bench_received(&call, time_us) == EVTEST_OK && signin_bench_count(SIGNIN_BENCH_LINE) == 0u;
}

static bool said(uint32_t count, int64_t time_us) {
    static char expected[128];
    long long exp_in = 400 - (time_us - signin_bench_t0) / second;
    (void)snprintf(expected, sizeof expected,
                   "clubd: access log verdict=ok kid=5c1f0e7a exp_in=%lld email=yes suppressed=%u", exp_in, count);
    return signin_bench_said(expected);
}

static void fill_window(ctest_t *test) {
    CHECK(test, signin_bench_open());
    for (uint32_t line = 0; line < SIGNIN_LIMITER_LINES; line++) CHECK(test, logged_once(signin_bench_t0));
    CHECK(test, suppressed_once(signin_bench_t0));
}

static void ticks(ctest_t *test, uint32_t count, int64_t from, int64_t step) {
    for (uint32_t tick = 0; tick < count; tick++) {
        CHECK_EQ_I64(test, signin_bench_tick(from + (int64_t)tick * step, 0), EVTEST_OK);
    }
}

static void t_the_limiter_window_counts_ticks(ctest_t *test) {
    const signin_limiter *limiter;
    fill_window(test);
    limiter = signin_bench_limiter();
    CHECK_EQ_U64(test, limiter->window_left_s, SIGNIN_LIMITER_WINDOW_S);
    CHECK_EQ_U64(test, limiter->lines, SIGNIN_LIMITER_LINES);
    CHECK_EQ_U64(test, limiter->suppressed, 1);
    CHECK_EQ_U64(test, limiter->fresh, 1);
    ticks(test, 1, signin_bench_t0 + second, second);
    CHECK_EQ_U64(test, signin_bench_limiter()->window_left_s, SIGNIN_LIMITER_WINDOW_S);
    CHECK_EQ_U64(test, signin_bench_limiter()->fresh, 0);
    ticks(test, 59, signin_bench_t0 + 2 * second, second);
    CHECK_EQ_U64(test, signin_bench_limiter()->window_left_s, 1);
    CHECK(test, suppressed_once(signin_bench_t0 + 61 * second));
    ticks(test, 1, signin_bench_t0 + 62 * second, second);
    CHECK_EQ_U64(test, signin_bench_limiter()->window_left_s, 0);
    CHECK(test, logged_once(signin_bench_t0 + 62 * second));
    CHECK(test, said(2, signin_bench_t0 + 62 * second));
    CHECK(test, logged_once(signin_bench_t0 + 62 * second));
    CHECK(test, said(0, signin_bench_t0 + 62 * second));
    CHECK_EQ_U64(test, signin_bench_limiter()->lines, 2);
}

static void t_ten_lines_a_window_then_the_rest_is_counted(ctest_t *test) {
    CHECK(test, signin_bench_open());
    for (int64_t call = 0; call < 13; call++) {
        CHECK(test, call < 10 ? logged_once(signin_bench_t0 + call * second)
                              : suppressed_once(signin_bench_t0 + call * second));
        CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + call * second + second / 2, 0), EVTEST_OK);
    }
    ticks(test, 47, signin_bench_t0 + 14 * second, second);
    CHECK(test, suppressed_once(signin_bench_t0 + 61 * second));
    ticks(test, 1, signin_bench_t0 + 62 * second, second);
    CHECK(test, logged_once(signin_bench_t0 + 62 * second));
    CHECK(test, said(4, signin_bench_t0 + 62 * second));
}

static void t_a_wall_clock_set_back_does_not_delay_a_deadline(ctest_t *test) {
    fill_window(test);
    ticks(test, 60, signin_bench_t0 - 3600 * second, -3600 * second);
    CHECK(test, suppressed_once(signin_bench_t0 - 7200 * 60 * second));
    ticks(test, 1, INT64_MIN, 0);
    CHECK(test, logged_once(signin_bench_t0 - 7200 * 60 * second));
    CHECK(test, said(2, signin_bench_t0 - 7200 * 60 * second));
}

static void t_a_wall_clock_set_forward_does_not_end_one_early(ctest_t *test) {
    fill_window(test);
    ticks(test, 60, signin_bench_t0 + 86400 * second, 86400 * second);
    CHECK_EQ_U64(test, signin_bench_limiter()->window_left_s, 1);
    CHECK(test, suppressed_once(signin_bench_t0 + 86400 * 61 * second));
    ticks(test, 1, signin_bench_t0 + 86400 * 62 * second, 0);
    CHECK(test, logged_once(signin_bench_t0 + 86400 * 62 * second));
}

static void t_a_long_stall_ends_every_deadline_at_the_first_tick(ctest_t *test) {
    fill_window(test);
    ticks(test, 1, signin_bench_t0 + second, second);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 3601 * second, 3599), EVTEST_OK);
    CHECK_EQ_U64(test, signin_bench_limiter()->window_left_s, 0);
    CHECK(test, logged_once(signin_bench_t0 + 3601 * second));
    CHECK(test, said(1, signin_bench_t0 + 3601 * second));
    ticks(test, 1, signin_bench_t0 + 3602 * second, second);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 3603 * second, UINT32_MAX), EVTEST_OK);
    CHECK_EQ_U64(test, signin_bench_limiter()->window_left_s, 0);
}

static void preset(ctest_t *test, uint32_t window_left_s, uint32_t lines, uint32_t suppressed, uint8_t fresh) {
    signin_limiter limiter;
    memset(&limiter, 0, sizeof limiter);
    limiter.window_left_s = window_left_s;
    limiter.lines = lines;
    limiter.suppressed = suppressed;
    limiter.fresh = fresh;
    CHECK_EQ_I64(test, evtest_kit_preset(signin_bench_kit(), "signin.limiter", &limiter, sizeof limiter), EVTEST_OK);
}

static void t_a_stored_window_past_its_length_ends_within_a_minute(ctest_t *test) {
    CHECK(test, signin_bench_open());
    preset(test, UINT32_MAX, UINT32_MAX, 3, 7);
    CHECK(test, suppressed_once(signin_bench_t0));
    ticks(test, 1, signin_bench_t0 + second, second);
    CHECK_EQ_U64(test, signin_bench_limiter()->window_left_s, SIGNIN_LIMITER_WINDOW_S);
    CHECK_EQ_U64(test, signin_bench_limiter()->fresh, 0);
    ticks(test, 59, signin_bench_t0 + 2 * second, second);
    CHECK(test, suppressed_once(signin_bench_t0 + 61 * second));
    ticks(test, 1, signin_bench_t0 + 62 * second, second);
    CHECK(test, logged_once(signin_bench_t0 + 62 * second));
    CHECK(test, said(5, signin_bench_t0 + 62 * second));
}

static void t_suppressed_saturates_at_the_top(ctest_t *test) {
    CHECK(test, signin_bench_open());
    preset(test, 30, SIGNIN_LIMITER_LINES, UINT32_MAX - 1u, 0);
    CHECK(test, suppressed_once(signin_bench_t0));
    CHECK(test, suppressed_once(signin_bench_t0));
    CHECK_EQ_U64(test, signin_bench_limiter()->suppressed, UINT32_MAX);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + second, 40), EVTEST_OK);
    CHECK(test, logged_once(signin_bench_t0 + second));
    CHECK(test, said(UINT32_MAX, signin_bench_t0 + second));
}

static void t_a_start_opens_a_new_window(ctest_t *test) {
    signin_limiter zero;
    fill_window(test);
    CHECK_EQ_I64(test, signin_bench_start(2, signin_bench_t0 + second), EVTEST_OK);
    memset(&zero, 0, sizeof zero);
    CHECK(test, memcmp(signin_bench_limiter(), &zero, sizeof zero) == 0);
    CHECK(test, logged_once(signin_bench_t0 + second));
    CHECK(test, said(0, signin_bench_t0 + second));
}

static void t_the_handler_and_the_fold_agree(ctest_t *test) {
    signin_limiter after;
    fill_window(test);
    ticks(test, 30, signin_bench_t0 + second, second);
    CHECK(test, suppressed_once(signin_bench_t0 + 31 * second));
    memcpy(&after, signin_bench_limiter(), sizeof after);
    CHECK_EQ_U64(test, after.suppressed, 2);
    CHECK_EQ_I64(test, evtest_kit_refold(signin_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(signin_bench_limiter(), &after, sizeof after) == 0);
}

static void t_requests_without_a_checked_token_are_not_logged(ctest_t *test) {
    signin_bench_call call = signin_bench_checked(0, 2, "5c1f0e7a");
    signin_limiter zero;
    CHECK(test, signin_bench_open());
    memset(&zero, 0, sizeof zero);
    for (uint32_t request = 0; request < 20; request++) {
        call.check.present = (uint8_t)(request % 2u);
        call.check.checked = (uint8_t)(1u - request % 2u);
        CHECK_EQ_I64(test, signin_bench_received(&call, signin_bench_t0), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(&signin_bench_kit()->bench), 0);
        CHECK_EQ_I64(test, signin_bench_refused(&call, signin_bench_t0), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(&signin_bench_kit()->bench), 0);
    }
    CHECK(test, memcmp(signin_bench_limiter(), &zero, sizeof zero) == 0);
}

CTEST_SUITE("signin_limiter", {"the_limiter_window_counts_ticks", t_the_limiter_window_counts_ticks},
            {"ten_lines_a_window_then_the_rest_is_counted", t_ten_lines_a_window_then_the_rest_is_counted},
            {"a_wall_clock_set_back_does_not_delay_a_deadline", t_a_wall_clock_set_back_does_not_delay_a_deadline},
            {"a_wall_clock_set_forward_does_not_end_one_early", t_a_wall_clock_set_forward_does_not_end_one_early},
            {"a_long_stall_ends_every_deadline_at_the_first_tick",
             t_a_long_stall_ends_every_deadline_at_the_first_tick},
            {"a_stored_window_past_its_length_ends_within_a_minute",
             t_a_stored_window_past_its_length_ends_within_a_minute},
            {"suppressed_saturates_at_the_top", t_suppressed_saturates_at_the_top},
            {"a_start_opens_a_new_window", t_a_start_opens_a_new_window},
            {"the_handler_and_the_fold_agree", t_the_handler_and_the_fold_agree},
            {"requests_without_a_checked_token_are_not_logged", t_requests_without_a_checked_token_are_not_logged})

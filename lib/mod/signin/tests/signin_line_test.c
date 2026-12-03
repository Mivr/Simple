#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/tests/signin_bench.h"

static const int64_t second = SIGNIN_BENCH_SECOND;

static signin_bench_record record;

static bool line_of(signin_bench_call call, const char *expected) {
    return signin_bench_received(&call, signin_bench_t0) == EVTEST_OK && signin_bench_said(expected);
}

static signin_bench_call without_times(uint8_t verdict, const char *kid) {
    signin_bench_call call = signin_bench_checked(verdict, 2, kid);
    call.check.times = 0;
    call.check.exp_utc = 0;
    return call;
}

static void t_one_line_per_request_in_the_stated_form(ctest_t *test) {
    CHECK(test, signin_bench_open());
    CHECK(test, line_of(signin_bench_checked(0, 2, "5c1f0e7a"),
                        "clubd: access log verdict=ok kid=5c1f0e7a exp_in=400 email=yes suppressed=0"));
    CHECK(test, line_of(without_times(8, "5c1f0e7a"),
                        "clubd: access log verdict=signature kid=5c1f0e7a exp_in=- email=no suppressed=0"));
    CHECK(test, line_of(without_times(7, "9d22a6b1"),
                        "clubd: access log verdict=kid_unknown kid=9d22a6b1 exp_in=- email=no suppressed=0"));
    CHECK(test, line_of(signin_bench_checked(15, 2, "5c1f0e7a"),
                        "clubd: access log verdict=email kid=5c1f0e7a exp_in=400 email=no suppressed=0"));
    CHECK(test, line_of(without_times(4, NULL), "clubd: access log verdict=alg kid=- exp_in=- email=no suppressed=0"));
}

static void t_the_enforce_line_names_its_mode(ctest_t *test) {
    CHECK(test, signin_bench_open());
    CHECK(test, line_of(signin_bench_checked(0, 1, "5c1f0e7a"),
                        "clubd: access enforce verdict=ok kid=5c1f0e7a exp_in=400 email=yes suppressed=0"));
    CHECK(test, line_of(signin_bench_checked(0, 0, "5c1f0e7a"),
                        "clubd: access enforce verdict=ok kid=5c1f0e7a exp_in=400 email=yes suppressed=0"));
}

static void t_an_expired_token_prints_a_negative_exp_in(ctest_t *test) {
    signin_bench_call call = signin_bench_checked(14, 2, "5c1f0e7a");
    CHECK(test, signin_bench_open());
    CHECK_EQ_I64(test, signin_bench_received(&call, signin_bench_t0 + 4000 * second + second / 2), EVTEST_OK);
    CHECK(test, signin_bench_said("clubd: access log verdict=expired kid=5c1f0e7a exp_in=-3600 email=no suppressed=0"));
}

static void t_a_service_token_prints_service(ctest_t *test) {
    signin_bench_call call = signin_bench_checked(0, 1, "5c1f0e7a");
    CHECK(test, signin_bench_open());
    call.check.identity = 2;
    CHECK(test, line_of(call, "clubd: access enforce verdict=ok kid=5c1f0e7a exp_in=400 email=no service=yes "
                              "suppressed=0"));
    call.check.identity = 3;
    CHECK(test, line_of(call, "clubd: access enforce verdict=ok kid=5c1f0e7a exp_in=400 email=no service=yes "
                              "suppressed=0"));
    call.check.identity = 0;
    CHECK(test, line_of(call, "clubd: access enforce verdict=ok kid=5c1f0e7a exp_in=400 email=no suppressed=0"));
}

static void t_a_refused_request_is_logged_with_its_kid(ctest_t *test) {
    signin_bench_call call = without_times(8, "5c1f0e7a");
    CHECK(test, signin_bench_open());
    call.check.mode = 1;
    CHECK_EQ_I64(test, signin_bench_refused(&call, signin_bench_t0), EVTEST_OK);
    CHECK(test, signin_bench_said("clubd: access enforce verdict=signature kid=5c1f0e7a exp_in=- email=no suppressed=0"));
    call.reason = HTTP_REFUSED_ENDPOINT;
    CHECK_EQ_I64(test, signin_bench_refused(&call, signin_bench_t0), EVTEST_OK);
    CHECK(test, signin_bench_said("clubd: access enforce verdict=signature kid=5c1f0e7a exp_in=- email=no suppressed=0"));
    call.reason = HTTP_REFUSED_ORIGIN;
    call.kid = NULL;
    CHECK_EQ_I64(test, signin_bench_refused(&call, signin_bench_t0), EVTEST_OK);
    CHECK(test, signin_bench_said("clubd: access enforce verdict=signature kid=- exp_in=- email=no suppressed=0"));
}

static void t_a_kid_that_is_not_a_kid_prints_a_dash(ctest_t *test) {
    signin_bench_call call = signin_bench_checked(7, 2, "bad kid\nverdict=ok");
    CHECK(test, signin_bench_open());
    CHECK(test, line_of(call, "clubd: access log verdict=kid_unknown kid=- exp_in=400 email=no suppressed=0"));
    call.kid = "kid\x7f";
    CHECK(test, line_of(call, "clubd: access log verdict=kid_unknown kid=- exp_in=400 email=no suppressed=0"));
}

static void t_a_kid_past_its_bound_prints_a_dash(ctest_t *test) {
    static char long_kid[201];
    signin_bench_call call = signin_bench_checked(0, 2, long_kid);
    CHECK(test, signin_bench_open());
    memset(long_kid, 'a', sizeof long_kid - 1u);
    signin_bench_received_record(&record, &call);
    CHECK_EQ_I64(test, signin_bench_step(SIGNIN_BENCH_RECEIVED, &record, signin_bench_t0, true), EVTEST_OK);
    CHECK(test, signin_bench_said("clubd: access log verdict=ok kid=- exp_in=400 email=yes suppressed=0"));
    long_kid[129] = '\0';
    signin_bench_received_record(&record, &call);
    CHECK_EQ_I64(test, signin_bench_step(SIGNIN_BENCH_RECEIVED, &record, signin_bench_t0, true), EVTEST_OK);
    CHECK(test, signin_bench_said("clubd: access log verdict=ok kid=- exp_in=400 email=yes suppressed=0"));
}

static void t_a_step_of_unknown_time_prints_no_exp_in(ctest_t *test) {
    signin_bench_call call = signin_bench_checked(0, 2, "5c1f0e7a");
    CHECK(test, signin_bench_open());
    CHECK_EQ_I64(test, signin_bench_received(&call, INT64_MIN), EVTEST_OK);
    CHECK(test, signin_bench_said("clubd: access log verdict=ok kid=5c1f0e7a exp_in=- email=yes suppressed=0"));
}

static void t_an_exp_past_half_the_range_prints_no_exp_in(ctest_t *test) {
    signin_bench_call call = signin_bench_checked(0, 2, "5c1f0e7a");
    CHECK(test, signin_bench_open());
    call.check.exp_utc = INT64_MAX / 2 + 1;
    CHECK(test, line_of(call, "clubd: access log verdict=ok kid=5c1f0e7a exp_in=- email=yes suppressed=0"));
    call.check.exp_utc = INT64_MIN;
    CHECK(test, line_of(call, "clubd: access log verdict=ok kid=5c1f0e7a exp_in=- email=yes suppressed=0"));
    call.check.exp_utc = INT64_MIN / 2;
    CHECK_EQ_I64(test, signin_bench_received(&call, INT64_MAX), EVTEST_OK);
    CHECK(test, signin_bench_said("clubd: access log verdict=ok kid=5c1f0e7a exp_in=-4611695241799424758 email=yes "
                                  "suppressed=0"));
}

static void t_an_unknown_verdict_prints_unknown(ctest_t *test) {
    signin_bench_call call = signin_bench_checked(0, 2, "5c1f0e7a");
    CHECK(test, signin_bench_open());
    call.check.verdict = 200;
    signin_bench_received_record(&record, &call);
    CHECK_EQ_I64(test, signin_bench_step(SIGNIN_BENCH_RECEIVED, &record, signin_bench_t0, true), EVTEST_OK);
    CHECK(test, signin_bench_said("clubd: access log verdict=unknown kid=5c1f0e7a exp_in=400 email=no suppressed=0"));
}

static void t_no_email_or_claim_reaches_a_line(ctest_t *test) {
    static char text[SIGNIN_BENCH_TEXT];
    signin_bench_call call = signin_bench_checked(0, 2, "5c1f0e7a");
    CHECK(test, signin_bench_open());
    call.email = "ana.pop@mail.example";
    CHECK_EQ_I64(test, signin_bench_received(&call, signin_bench_t0), EVTEST_OK);
    CHECK(test, signin_bench_line(0, text, sizeof text));
    CHECK(test, strstr(text, "ana.pop") == NULL && strstr(text, "mail.example") == NULL);
    call = signin_bench_checked(14, 2, "5c1f0e7a");
    call.claim = "ivo.lee@mail.example";
    CHECK_EQ_I64(test, signin_bench_received(&call, signin_bench_t0), EVTEST_OK);
    CHECK(test, signin_bench_line(0, text, sizeof text));
    CHECK(test, strstr(text, "ivo.lee") == NULL && strstr(text, "mail.example") == NULL);
}

CTEST_SUITE("signin_line", {"one_line_per_request_in_the_stated_form", t_one_line_per_request_in_the_stated_form},
            {"the_enforce_line_names_its_mode", t_the_enforce_line_names_its_mode},
            {"an_expired_token_prints_a_negative_exp_in", t_an_expired_token_prints_a_negative_exp_in},
            {"a_service_token_prints_service", t_a_service_token_prints_service},
            {"a_refused_request_is_logged_with_its_kid", t_a_refused_request_is_logged_with_its_kid},
            {"a_kid_that_is_not_a_kid_prints_a_dash", t_a_kid_that_is_not_a_kid_prints_a_dash},
            {"a_kid_past_its_bound_prints_a_dash", t_a_kid_past_its_bound_prints_a_dash},
            {"a_step_of_unknown_time_prints_no_exp_in", t_a_step_of_unknown_time_prints_no_exp_in},
            {"an_exp_past_half_the_range_prints_no_exp_in", t_an_exp_past_half_the_range_prints_no_exp_in},
            {"an_unknown_verdict_prints_unknown", t_an_unknown_verdict_prints_unknown},
            {"no_email_or_claim_reaches_a_line", t_no_email_or_claim_reaches_a_line})

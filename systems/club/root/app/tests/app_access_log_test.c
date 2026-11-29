#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/people/people.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/accessfx.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

enum { TOKENS = 6 };

static const char k_no_caller[] =
    "Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.";

static app_t g_app;
static app_replay_t g_replayed;

static const char *const k_tokens[TOKENS] = {fxa_token_ok,        fxa_token_unknown_kid, fxa_token_forged,
                                             fxa_token_alg_none,  fxa_token_no_email,    "not.a.token"};

static bool logged(void) {
    return fxa_open(&g_app, "log", &g_replayed) && fxa_turns(&g_app) && fxn_key_fetches() == 1;
}

static uint32_t person_of(const char *email) {
    return people_by_email(app_slice(&g_app, CLUB_SLICE_PEOPLE, NULL), core_str_from_cstr(email));
}

static bool segment_logged(const char *token, size_t segment) {
    static char part[1024];
    const char *at = token;
    size_t len;
    for (size_t slot = 0; slot < segment && at != NULL; slot++) {
        at = strchr(at, '.');
        at = at == NULL ? NULL : at + 1;
    }
    if (at == NULL) {
        return false;
    }
    len = strcspn(at, ".");
    len = len < sizeof part - 1u ? len : sizeof part - 1u;
    memcpy(part, at, len);
    part[len] = '\0';
    return len > 0 && fxa_logged(part);
}

static void t_every_verdict_answers_as_without_the_check(ctest_t *t) {
    CHECK(t, logged());
    for (size_t slot = 0; slot < TOKENS; slot++) {
        core_str_t reply = fxa_call(&g_app, k_tokens[slot], "show_records");
        bool has_email = k_tokens[slot] != fxa_token_no_email && slot != TOKENS - 1u;
        CHECK_EQ_U64(t, fx_status(reply), 200);
        CHECK(t, has_email ? !fx_tool_error(reply) : fx_text_is(reply, k_no_caller));
        CHECK_EQ_U64(t, fx_status(fxa_method(&g_app, k_tokens[slot], "tools/list", "{}")), 200);
    }
    CHECK(t, person_of(fxa_email) != 0);
    CHECK(t, fx_text_is(fxa_call(&g_app, NULL, "show_records"), k_no_caller));
}

static void t_an_expired_token_is_still_taken_in_log_mode(ctest_t *t) {
    CHECK(t, logged());
    fx_set_now(FXA_EXP + 3600);
    CHECK(t, !fx_tool_error(fxa_call(&g_app, fxa_token_ok, "put_two")));
    CHECK(t, person_of(fxa_email) != 0);
    CHECK(t, fxa_logged("clubd: access log verdict=expired kid=5c1f0e7a exp_in=-3600 email=no suppressed=0"));
}

static void t_one_line_per_request_with_the_header_in_the_stated_form(ctest_t *t) {
    CHECK(t, logged());
    fxa_forget_lines();
    (void)fxa_call(&g_app, fxa_token_ok, "show_records");
    (void)fxa_call(&g_app, fxa_token_forged, "show_records");
    (void)fxa_call(&g_app, fxa_token_unknown_kid, "show_records");
    (void)fxa_call(&g_app, fxa_token_no_email, "show_records");
    (void)fxa_call(&g_app, fxa_token_alg_none, "show_records");
    (void)fxa_call(&g_app, NULL, "show_records");
    CHECK_EQ_U64(t, fxa_lines(), 5);
    CHECK_EQ_STR(t, fxa_line(0), "clubd: access log verdict=ok kid=5c1f0e7a exp_in=400 email=yes suppressed=0");
    CHECK_EQ_STR(t, fxa_line(1), "clubd: access log verdict=signature kid=5c1f0e7a exp_in=- email=no suppressed=0");
    CHECK_EQ_STR(t, fxa_line(2), "clubd: access log verdict=kid_unknown kid=9d22a6b1 exp_in=- email=no suppressed=0");
    CHECK_EQ_STR(t, fxa_line(3), "clubd: access log verdict=email kid=5c1f0e7a exp_in=400 email=no suppressed=0");
    CHECK_EQ_STR(t, fxa_line(4), "clubd: access log verdict=alg kid=- exp_in=- email=no suppressed=0");
}

static void t_the_enforce_line_names_its_mode(ctest_t *t) {
    CHECK(t, fxa_open(&g_app, "enforce", &g_replayed));
    CHECK(t, fxa_turns(&g_app));
    fxa_forget_lines();
    (void)fxa_call(&g_app, fxa_token_ok, "show_records");
    CHECK_EQ_STR(t, fxa_line(0), "clubd: access enforce verdict=ok kid=5c1f0e7a exp_in=400 email=yes suppressed=0");
}

static void t_no_token_email_or_claim_value_reaches_a_line(ctest_t *t) {
    CHECK(t, logged());
    fx_set_now(FXA_NOW);
    for (size_t slot = 0; slot < TOKENS; slot++) {
        (void)fxa_call(&g_app, k_tokens[slot], "put_two");
    }
    CHECK(t, fxa_lines() > TOKENS);
    CHECK(t, !fxa_logged(fxa_email));
    CHECK(t, !fxa_logged("example.org"));
    CHECK(t, !fxa_logged(fxa_audience));
    CHECK(t, !fxa_logged(fxa_issuer_host));
    CHECK(t, !fxa_logged("6b1d0c2e"));
    for (size_t slot = 0; slot + 1u < TOKENS; slot++) {
        CHECK(t, !segment_logged(k_tokens[slot], 0));
        CHECK(t, !segment_logged(k_tokens[slot], 1));
        CHECK(t, !segment_logged(k_tokens[slot], 2));
    }
}

static void t_ten_lines_a_minute_then_the_rest_is_counted(ctest_t *t) {
    CHECK(t, logged());
    fxa_forget_lines();
    for (size_t slot = 0; slot < 13; slot++) {
        (void)fxa_call(&g_app, fxa_token_ok, "show_records");
        fx_advance(1000);
    }
    CHECK_EQ_U64(t, fxa_lines(), APP_ACCESS_LOG_LINES);
    fx_advance(APP_ACCESS_LOG_WINDOW_MS - 13000u - 1u);
    (void)fxa_call(&g_app, fxa_token_ok, "show_records");
    CHECK_EQ_U64(t, fxa_lines(), APP_ACCESS_LOG_LINES);
    fx_advance(1);
    fx_set_now(FXA_NOW);
    (void)fxa_call(&g_app, fxa_token_ok, "show_records");
    CHECK_EQ_U64(t, fxa_lines(), APP_ACCESS_LOG_LINES + 1u);
    CHECK_EQ_STR(t, fxa_line(APP_ACCESS_LOG_LINES),
                 "clubd: access log verdict=ok kid=5c1f0e7a exp_in=400 email=yes suppressed=4");
    (void)fxa_call(&g_app, fxa_token_ok, "show_records");
    CHECK_EQ_STR(t, fxa_line(APP_ACCESS_LOG_LINES + 1u),
                 "clubd: access log verdict=ok kid=5c1f0e7a exp_in=400 email=yes suppressed=0");
}

static void t_requests_without_the_header_are_not_logged(ctest_t *t) {
    CHECK(t, logged());
    fxa_forget_lines();
    for (size_t slot = 0; slot < 20; slot++) {
        (void)fxa_call(&g_app, NULL, "show_records");
    }
    CHECK_EQ_U64(t, fxa_lines(), 0);
}

CTEST_SUITE("app_access_log",
            {"every_verdict_answers_as_without_the_check", t_every_verdict_answers_as_without_the_check},
            {"an_expired_token_is_still_taken_in_log_mode", t_an_expired_token_is_still_taken_in_log_mode},
            {"one_line_per_request_with_the_header_in_the_stated_form",
             t_one_line_per_request_with_the_header_in_the_stated_form},
            {"the_enforce_line_names_its_mode", t_the_enforce_line_names_its_mode},
            {"no_token_email_or_claim_value_reaches_a_line", t_no_token_email_or_claim_value_reaches_a_line},
            {"ten_lines_a_minute_then_the_rest_is_counted", t_ten_lines_a_minute_then_the_rest_is_counted},
            {"requests_without_the_header_are_not_logged", t_requests_without_the_header_are_not_logged})

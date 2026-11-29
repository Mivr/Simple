#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/accessfx.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

static const char k_issuer[] = "ACCESS_ISSUER=https://club-team.example.net\n";
static const char k_audience[] = "ACCESS_AUDIENCE=0f1e2d3c4b5a69788796a5b4c3d2e1f0\n";
static const char k_audience_129[] =
    "ACCESS_AUDIENCE=0123456789012345678901234567890123456789012345678901234567890123"
    "45678901234567890123456789012345678901234567890123456789012345678\n";

static app_t g_app;
static app_replay_t g_replayed;
static char g_text[1024];

static app_rc_t open_with(const char *first, const char *second, const char *third) {
    size_t used = 0;
    const char *parts[] = {first, second, third};
    memset(g_text, 0, sizeof g_text);
    for (size_t slot = 0; slot < 3; slot++) {
        size_t len = strlen(parts[slot]);
        memcpy(g_text + used, parts[slot], len);
        used += len;
    }
    if (!fx_start()) {
        return APP_E_IO;
    }
    fx_set_now(FXA_NOW);
    fxa_prepare(&g_app);
    if (!fx_credentials(&g_app, g_text)) {
        return APP_E_CREDENTIALS;
    }
    return app_open(&g_app, fx_fs(), NULL, 0, &g_replayed);
}

static bool refused_with(app_rc_t rc, app_access_problem_t problem, const char *text) {
    return rc == APP_E_ACCESS && app_access_problem(&g_app) == problem &&
           strcmp(app_access_problem_text(problem), text) == 0;
}

static void t_a_missing_issuer_refuses_to_open(ctest_t *t) {
    CHECK(t, refused_with(open_with("ACCESS_MODE=log\n", k_audience, ""), APP_ACCESS_NO_ISSUER,
                          "the credentials file lacks ACCESS_ISSUER"));
    CHECK(t, refused_with(open_with("", "", ""), APP_ACCESS_NO_ISSUER, "the credentials file lacks ACCESS_ISSUER"));
    CHECK_EQ_U64(t, fx_status(fx_call_as(&g_app, "ana@example.com", "show_records", "{}")), 500);
}

static void t_a_missing_audience_refuses_to_open(ctest_t *t) {
    CHECK(t, refused_with(open_with(k_issuer, "ACCESS_MODE=enforce\n", ""), APP_ACCESS_NO_AUDIENCE,
                          "the credentials file lacks ACCESS_AUDIENCE"));
}

static void t_a_mode_other_than_log_or_enforce_refuses_to_open(ctest_t *t) {
    const char *const modes[] = {"ACCESS_MODE=Log\n", "ACCESS_MODE=audit\n", "ACCESS_MODE=enforce \n",
                                 "ACCESS_MODE=logs\n"};
    for (size_t slot = 0; slot < sizeof modes / sizeof modes[0]; slot++) {
        CHECK(t, refused_with(open_with(modes[slot], k_issuer, k_audience), APP_ACCESS_BAD_MODE,
                              "ACCESS_MODE must be log or enforce"));
    }
}

static void t_an_issuer_that_is_not_https_and_a_host_refuses_to_open(ctest_t *t) {
    const char *const issuers[] = {"ACCESS_ISSUER=http://club-team.example.net\n",
                                   "ACCESS_ISSUER=https://club-team.example.net/\n",
                                   "ACCESS_ISSUER=https://club-team.example.net:443\n",
                                   "ACCESS_ISSUER=https://Club-team.example.net\n", "ACCESS_ISSUER=https://\n",
                                   "ACCESS_ISSUER=club-team.example.net\n"};
    for (size_t slot = 0; slot < sizeof issuers / sizeof issuers[0]; slot++) {
        CHECK(t, refused_with(open_with(issuers[slot], k_audience, ""), APP_ACCESS_BAD_ISSUER,
                              "ACCESS_ISSUER must be https:// followed by a host name"));
    }
}

static void t_an_audience_that_is_not_printable_ascii_refuses_to_open(ctest_t *t) {
    const char *const audiences[] = {k_audience_129, "ACCESS_AUDIENCE=two words\n", "ACCESS_AUDIENCE=caf\xc3\xa9\n"};
    for (size_t slot = 0; slot < sizeof audiences / sizeof audiences[0]; slot++) {
        CHECK(t, refused_with(open_with(k_issuer, audiences[slot], ""), APP_ACCESS_BAD_AUDIENCE,
                              "ACCESS_AUDIENCE must be 1 to 128 printable ASCII characters"));
    }
}

static void t_an_absent_mode_is_enforce(ctest_t *t) {
    CHECK_EQ_I64(t, open_with(k_issuer, k_audience, ""), APP_OK);
    CHECK_EQ_I64(t, app_access_mode(&g_app), APP_ACCESS_ENFORCE);
    CHECK_EQ_I64(t, app_access_problem(&g_app), APP_ACCESS_FINE);
    CHECK_EQ_I64(t, open_with("ACCESS_MODE=log\n", k_issuer, k_audience), APP_OK);
    CHECK_EQ_I64(t, app_access_mode(&g_app), APP_ACCESS_LOG);
    CHECK_EQ_I64(t, open_with("ACCESS_MODE=enforce\n", k_issuer, k_audience), APP_OK);
    CHECK_EQ_I64(t, app_access_mode(&g_app), APP_ACCESS_ENFORCE);
}

static void t_the_start_fetches_the_keys_once_from_the_issuer_host(ctest_t *t) {
    const fxn_seen_t *seen;
    CHECK_EQ_I64(t, open_with(k_issuer, k_audience, ""), APP_OK);
    CHECK(t, app_net_pending(&g_app));
    CHECK_EQ_U64(t, fxn_key_fetches(), 0);
    CHECK(t, fxa_turns(&g_app));
    CHECK_EQ_U64(t, fxn_key_fetches(), 1);
    CHECK_EQ_U64(t, fxn_calls(), 0);
    seen = fxn_key_seen();
    CHECK_EQ_STR(t, seen->method, "GET");
    CHECK_EQ_STR(t, seen->host, "club-team.example.net");
    CHECK_EQ_STR(t, seen->path, "/cdn-cgi/access/certs");
    CHECK_EQ_STR(t, seen->content_type, "");
    CHECK(t, !seen->authorized);
    CHECK_EQ_U64(t, seen->body_len, 0);
    CHECK_EQ_U64(t, fxa_lines(), 1);
    CHECK_EQ_STR(t, fxa_line(0),
                 "clubd: access keys ok http=200 keys=2 skipped=0 dropped=0 kids=5c1f0e7a,invented-key-1");
}

static void t_the_start_is_pushed_once_and_not_again_by_ticks(ctest_t *t) {
    CHECK_EQ_I64(t, open_with(k_issuer, k_audience, ""), APP_OK);
    CHECK(t, fxa_turns(&g_app));
    for (uint32_t slot = 0; slot < 30; slot++) {
        fx_advance(1000);
        CHECK_EQ_I64(t, app_tick(&g_app, FXA_NOW + 1 + slot, fx_mono_now()), APP_OK);
        CHECK(t, !app_net_pending(&g_app));
    }
    CHECK_EQ_U64(t, fxn_key_fetches(), 1);
}

static void t_with_an_unsynced_clock_the_start_waits_for_the_first_tick(ctest_t *t) {
    CHECK(t, fx_start());
    fx_set_now(FXA_NOW);
    fxa_prepare(&g_app);
    app_use_clocks(&g_app, fx_mono(), fx_unsynced_wall());
    CHECK(t, fx_credentials_with_access(&g_app, NULL, ""));
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, &g_replayed), APP_OK);
    CHECK(t, !app_net_pending(&g_app));
    CHECK_EQ_I64(t, app_tick(&g_app, FXA_NOW, fx_mono_now()), APP_OK);
    CHECK(t, app_net_pending(&g_app));
    CHECK(t, fxa_turns(&g_app));
    CHECK_EQ_U64(t, fxn_key_fetches(), 1);
    CHECK_EQ_I64(t, app_tick(&g_app, FXA_NOW + 1, fx_mono_now()), APP_OK);
    CHECK(t, !app_net_pending(&g_app));
}

static void t_a_failed_start_fetch_is_logged_without_kids(ctest_t *t) {
    CHECK_EQ_I64(t, open_with(k_issuer, k_audience, ""), APP_OK);
    fxn_keys_answer(APP_HTTPS_UNREACHABLE, 0, NULL);
    CHECK(t, fxa_turns(&g_app));
    CHECK_EQ_STR(t, fxa_line(0),
                 "clubd: access keys failed: could not reach the outside system http=0 keys=0 skipped=0 dropped=0 "
                 "kids=-");
    fxn_keys_answer(APP_HTTPS_OK, 200, "{\"keys\":[]}");
    fx_advance(60000);
    CHECK_EQ_I64(t, app_tick(&g_app, FXA_NOW + 60, fx_mono_now()), APP_OK);
    CHECK(t, fxa_turns(&g_app));
    CHECK_EQ_STR(t, fxa_line(1),
                 "clubd: access keys failed: the answer could not be read http=200 keys=0 skipped=0 dropped=0 kids=-");
}

CTEST_SUITE("app_access_open",
            {"a_missing_issuer_refuses_to_open", t_a_missing_issuer_refuses_to_open},
            {"a_missing_audience_refuses_to_open", t_a_missing_audience_refuses_to_open},
            {"a_mode_other_than_log_or_enforce_refuses_to_open", t_a_mode_other_than_log_or_enforce_refuses_to_open},
            {"an_issuer_that_is_not_https_and_a_host_refuses_to_open",
             t_an_issuer_that_is_not_https_and_a_host_refuses_to_open},
            {"an_audience_that_is_not_printable_ascii_refuses_to_open",
             t_an_audience_that_is_not_printable_ascii_refuses_to_open},
            {"an_absent_mode_is_enforce", t_an_absent_mode_is_enforce},
            {"the_start_fetches_the_keys_once_from_the_issuer_host",
             t_the_start_fetches_the_keys_once_from_the_issuer_host},
            {"the_start_is_pushed_once_and_not_again_by_ticks", t_the_start_is_pushed_once_and_not_again_by_ticks},
            {"with_an_unsynced_clock_the_start_waits_for_the_first_tick",
             t_with_an_unsynced_clock_the_start_waits_for_the_first_tick},
            {"a_failed_start_fetch_is_logged_without_kids", t_a_failed_start_fetch_is_logged_without_kids})

#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/accessfx.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

static app_t g_app;
static app_replay_t g_replayed;

static void t_a_registry_without_the_access_adapter_refuses_to_open(ctest_t *t) {
    CHECK(t, fx_start());
    fxa_prepare(&g_app);
    CHECK(t, fx_credentials_with_access(&g_app, "log", ""));
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, &g_replayed), APP_E_ACCESS);
    CHECK_EQ_I64(t, app_access_problem(&g_app), APP_ACCESS_NOT_REGISTERED);
    CHECK_EQ_STR(t, app_access_problem_text(app_access_problem(&g_app)), "the access adapter is not registered");
    CHECK(t, !app_net_pending(&g_app));
    CHECK_EQ_U64(t, fx_status(fxa_call(&g_app, fxa_token_ok, "show_records")), 500);
}

static void t_a_missing_key_is_named_before_the_registry(ctest_t *t) {
    CHECK(t, fx_start());
    fxa_prepare(&g_app);
    CHECK(t, fx_credentials(&g_app, "ACCESS_MODE=log\n"));
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, &g_replayed), APP_E_ACCESS);
    CHECK_EQ_I64(t, app_access_problem(&g_app), APP_ACCESS_NO_ISSUER);
}

static void t_the_problem_texts_never_hold_a_value(ctest_t *t) {
    CHECK_EQ_STR(t, app_access_problem_text(APP_ACCESS_FINE), "the access check is configured");
    CHECK_EQ_STR(t, app_access_problem_text((app_access_problem_t)99), "the access check is not configured");
    CHECK_EQ_STR(t, app_rc_text(APP_E_ACCESS), "the access check is not configured");
}

CTEST_SUITE("app_no_access",
            {"a_registry_without_the_access_adapter_refuses_to_open",
             t_a_registry_without_the_access_adapter_refuses_to_open},
            {"a_missing_key_is_named_before_the_registry", t_a_missing_key_is_named_before_the_registry},
            {"the_problem_texts_never_hold_a_value", t_the_problem_texts_never_hold_a_value})

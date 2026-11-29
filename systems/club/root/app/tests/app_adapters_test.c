#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

enum { ACCESS_SESSION_CARVED = (sizeof(keywire_session_t) + 63u) / 64u * 64u };

static app_t g_app;
static app_replay_t g_replayed;

static bool started(void) {
    fxn_reset();
    app_use_https(&g_app, fxn_https());
    return fx_start() && fx_access_log(&g_app);
}

static app_rc_t open_app(void) {
    return app_open(&g_app, fx_fs(), NULL, 0, &g_replayed);
}

static bool inside_the_app(const void *p) {
    const unsigned char *at = p;
    const unsigned char *base = (const unsigned char *)&g_app;
    return at >= base && at < base + sizeof g_app;
}

static bool zero(const void *p, size_t n) {
    const unsigned char *b = p;
    for (size_t i = 0; i < n; i++) {
        if (b[i] != 0) {
            return false;
        }
    }
    return true;
}

static void t_two_adapters_with_one_id_are_refused(ctest_t *t) {
    CHECK(t, started());
    fxn_push_adapter.id = FXN_PULL_ID;
    CHECK_EQ_I64(t, open_app(), APP_E_ADAPTERS);
    CHECK_EQ_I64(t, app_import(&g_app, NULL, 0, NULL), APP_E_ARG);
}

static void t_an_adapter_without_build_parse_status_or_name_is_refused(ctest_t *t) {
    CHECK(t, started());
    fxn_pull_adapter.build = NULL;
    CHECK_EQ_I64(t, open_app(), APP_E_ADAPTERS);
    fxn_reset();
    fxn_pull_adapter.parse = NULL;
    CHECK_EQ_I64(t, open_app(), APP_E_ADAPTERS);
    fxn_reset();
    fxn_push_adapter.status = NULL;
    CHECK_EQ_I64(t, open_app(), APP_E_ADAPTERS);
    fxn_reset();
    fxn_push_adapter.name = NULL;
    CHECK_EQ_I64(t, open_app(), APP_E_ADAPTERS);
    fxn_reset();
    CHECK_EQ_I64(t, open_app(), APP_OK);
}

static void t_an_adapter_whose_sync_slice_has_no_fold_is_refused(ctest_t *t) {
    CHECK(t, started());
    fxn_push_adapter.sync_slice = 52;
    CHECK_EQ_I64(t, open_app(), APP_E_ADAPTERS);
    fxn_reset();
    fxn_push_adapter.sync_slice = FXN_SLICE_RECORDS;
    CHECK_EQ_I64(t, open_app(), APP_OK);
}

static void t_sessions_that_do_not_fit_together_are_refused(ctest_t *t) {
    CHECK(t, started());
    fxn_pull_adapter.session_bytes = APP_SESSION_BYTES - 64u - ACCESS_SESSION_CARVED;
    CHECK_EQ_I64(t, open_app(), APP_OK);
    fxn_pull_adapter.session_bytes = APP_SESSION_BYTES - 63u - ACCESS_SESSION_CARVED;
    CHECK_EQ_I64(t, open_app(), APP_E_ADAPTERS);
    fxn_pull_adapter.session_bytes = SIZE_MAX;
    CHECK_EQ_I64(t, open_app(), APP_E_ADAPTERS);
}

static void t_sessions_are_carved_in_registry_order_and_zeroed(ctest_t *t) {
    fxn_answer_t script[] = {{APP_HTTPS_OK, 200, "", 0, 0}, {APP_HTTPS_OK, 200, "", 0, 0},
                             {APP_HTTPS_OK, 200, "", 0, 0}};
    ev_t pull = fxn_ask(FXN_PULL_ID, FXN_OP_PAGE, 1, 0, 1);
    ev_t push = fxn_ask(FXN_PUSH_ID, FXN_OP_PAGE, 1, 0, 1);
    const unsigned char *a, *b;
    CHECK(t, started());
    CHECK_EQ_I64(t, open_app(), APP_OK);
    fxn_script(script, 3);
    CHECK(t, fxn_run(&g_app, &pull) && fxn_run(&g_app, &push));
    CHECK_EQ_I64(t, app_net_turn(&g_app, fx_mono(), fx_wall()), APP_OK);
    CHECK_EQ_I64(t, app_net_turn(&g_app, fx_mono(), fx_wall()), APP_OK);
    a = fxn_session_seen(0);
    b = fxn_session_seen(1);
    CHECK(t, a != NULL && b != NULL && inside_the_app(a) && inside_the_app(b));
    CHECK_EQ_U64(t, (uintptr_t)a % 64u, 0);
    CHECK_EQ_U64(t, (uintptr_t)(b - a), 128);
    CHECK(t, zero(b, FXN_PUSH_SESSION_BYTES));
    CHECK(t, !zero(a, FXN_PULL_SESSION_BYTES));
    CHECK_EQ_STR(t, fxn_seen(0)->path, "/records?page=1&build=1");
    CHECK_EQ_I64(t, open_app(), APP_OK);
    CHECK(t, zero(a, FXN_PULL_SESSION_BYTES));
    CHECK(t, fxn_run(&g_app, &pull));
    CHECK_EQ_I64(t, app_net_turn(&g_app, fx_mono(), fx_wall()), APP_OK);
    CHECK_EQ_STR(t, fxn_seen(2)->path, "/records?page=1&build=1");
}

CTEST_SUITE("app_adapters",
            {"two_adapters_with_one_id_are_refused", t_two_adapters_with_one_id_are_refused},
            {"an_adapter_without_build_parse_status_or_name_is_refused",
             t_an_adapter_without_build_parse_status_or_name_is_refused},
            {"an_adapter_whose_sync_slice_has_no_fold_is_refused", t_an_adapter_whose_sync_slice_has_no_fold_is_refused},
            {"sessions_that_do_not_fit_together_are_refused", t_sessions_that_do_not_fit_together_are_refused},
            {"sessions_are_carved_in_registry_order_and_zeroed", t_sessions_are_carved_in_registry_order_and_zeroed})

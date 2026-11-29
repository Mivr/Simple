#include "ctest/ctest.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

static const char k_ana[] = "ana@example.com";

static app_t g_app;
static app_replay_t g_replayed;

static bool opened(void) {
    fxn_reset();
    if (!fx_start()) {
        return false;
    }
    app_use_https(&g_app, fxn_https());
    app_use_clocks(&g_app, fx_mono(), fx_wall());
    return fx_access_log(&g_app) && app_open(&g_app, fx_fs(), NULL, 0, &g_replayed) == APP_OK &&
           fxn_take_keys(&g_app);
}

static void t_a_tick_reaches_the_sync_modules_and_writes_nothing(ctest_t *t) {
    uint64_t syncs, size;
    uint8_t adapter = 0;
    CHECK(t, opened());
    syncs = fx_fsyncs();
    size = fx_file_size(app_log_name());
    CHECK_EQ_I64(t, app_tick(&g_app, fx_now(), 5000), APP_OK);
    CHECK_EQ_I64(t, app_tick(&g_app, fx_now() + 1, 6000), APP_OK);
    CHECK_EQ_U64(t, fxn_probe(&g_app)->ticks, 2);
    CHECK_EQ_U64(t, fxn_probe(&g_app)->tick_mono[0], 5000);
    CHECK_EQ_U64(t, fxn_probe(&g_app)->tick_mono[1], 6000);
    CHECK_EQ_I64(t, fxn_probe(&g_app)->last_now_utc, fx_now() + 1);
    CHECK_EQ_U64(t, fx_fsyncs(), syncs);
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), size);
    CHECK(t, !app_net_pending(&g_app));
    CHECK(t, !app_take_second_call(&g_app, &adapter));
}

static void t_app_wrote_is_true_only_after_a_call_that_wrote(ctest_t *t) {
    CHECK(t, opened());
    CHECK(t, !app_wrote(&g_app));
    CHECK(t, fx_text_is(fx_call_as(&g_app, k_ana, "show_records", "{}"), "records 0 rejected 0"));
    CHECK(t, !app_wrote(&g_app));
    CHECK(t, fx_text_starts(fx_call_as(&g_app, k_ana, "put_two", "{}"), "Stored;"));
    CHECK(t, app_wrote(&g_app));
    CHECK(t, fx_text_is(fx_call_as(&g_app, k_ana, "show_records", "{}"), "records 2 rejected 0"));
    CHECK(t, !app_wrote(&g_app));
    CHECK(t, fx_text_starts(fx_call_as(&g_app, k_ana, "put_two", "{}"), "Stored;"));
    CHECK(t, !app_wrote(&g_app));
    CHECK_EQ_I64(t, app_tick(&g_app, fx_now(), 1000), APP_OK);
    CHECK(t, fx_text_starts(fx_call_as(&g_app, k_ana, "put_two", "{}"), "Stored;"));
    CHECK(t, app_wrote(&g_app));
}

static void t_no_tick_runs_inside_a_tool_call(ctest_t *t) {
    CHECK(t, opened());
    for (uint64_t i = 1; i <= 3; i++) {
        CHECK_EQ_I64(t, app_tick(&g_app, fx_now(), i * APP_TICK_MS), APP_OK);
    }
    CHECK(t, fx_text_is(fx_call_as(&g_app, k_ana, "put_two", "{}"), "Stored; ticks 3 3 3"));
    CHECK_EQ_U64(t, fxn_probe(&g_app)->ticks, 3);
    CHECK_EQ_U64(t, fxn_records(&g_app)->values[1], 14);
    CHECK_EQ_U64(t, fxn_records(&g_app)->values[2], 25);
}

static void t_a_tick_refuses_an_app_that_is_not_open(ctest_t *t) {
    CHECK(t, opened());
    CHECK_EQ_I64(t, app_tick(NULL, fx_now(), 1), APP_E_ARG);
    fxn_pull_adapter.build = NULL;
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, &g_replayed), APP_E_ADAPTERS);
    CHECK_EQ_I64(t, app_tick(&g_app, fx_now(), 1), APP_E_ARG);
    CHECK_EQ_I64(t, app_net_turn(&g_app, fx_mono(), fx_wall()), APP_E_ARG);
    CHECK_EQ_I64(t, app_import_poll(&g_app, 1), APP_E_ARG);
    CHECK(t, !app_wrote(&g_app));
    CHECK(t, !app_net_pending(&g_app));
    fxn_reset();
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, &g_replayed), APP_OK);
    CHECK_EQ_I64(t, app_tick(&g_app, fx_now(), 1), APP_OK);
}

CTEST_SUITE("app_tick",
            {"a_tick_reaches_the_sync_modules_and_writes_nothing", t_a_tick_reaches_the_sync_modules_and_writes_nothing},
            {"app_wrote_is_true_only_after_a_call_that_wrote", t_app_wrote_is_true_only_after_a_call_that_wrote},
            {"no_tick_runs_inside_a_tool_call", t_no_tick_runs_inside_a_tool_call},
            {"a_tick_refuses_an_app_that_is_not_open", t_a_tick_refuses_an_app_that_is_not_open})

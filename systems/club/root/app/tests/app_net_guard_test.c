#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

enum { PAGE_BYTES = 4096, PAGES = 3, PER_PAGE = 100 };

static const char k_ana[] = "ana@example.com";

static app_t g_app;
static app_replay_t g_replayed;
static char g_pages[PAGES][PAGE_BYTES];
static char g_large[APP_NET_BODY_BYTES + 1];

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

static bool ask(uint16_t op, uint32_t call) {
    ev_t e = fxn_ask(FXN_PULL_ID, op, call, 0, 1);
    return fxn_run(&g_app, &e);
}

static app_rc_t turn(void) {
    return app_net_turn(&g_app, fx_mono(), fx_wall());
}

static bool shows(const char *want) {
    return fx_text_is(fx_call_as(&g_app, k_ana, "show_records", "{}"), want);
}

static void t_requests_are_answered_before_between_and_after_failing_exchanges(ctest_t *t) {
    fxn_answer_t script[] = {
        {APP_HTTPS_TIMEOUT, 0, NULL, 0, 10000},     {APP_HTTPS_REFUSED, 0, NULL, 0, 0},
        {APP_HTTPS_TOO_LARGE, 0, NULL, 0, 3000},    {APP_HTTPS_OK, 200, "", 0, 0},
        {APP_HTTPS_OK, 200, "1 7\n2 8\n", 8, 0},    {APP_HTTPS_OK, 200, "1 7\nnot a record\n", 17, 0},
    };
    static const club_net_outcome_t want[] = {CLUB_NET_TIMEOUT,  CLUB_NET_REFUSED, CLUB_NET_TOO_LARGE,
                                              CLUB_NET_OK,       CLUB_NET_OK,      CLUB_NET_BAD_ANSWER};
    static const uint16_t ops[] = {FXN_OP_PAGE, FXN_OP_PAGE, FXN_OP_PAGE, FXN_OP_JUNK, FXN_OP_PAGE, FXN_OP_PAGE};
    static const char *const shown[] = {"records 0 rejected 0", "records 0 rejected 0", "records 0 rejected 0",
                                        "records 1 rejected 1", "records 3 rejected 1", "records 3 rejected 1"};
    CHECK(t, opened());
    fxn_script(script, 6);
    CHECK(t, shows("records 0 rejected 0"));
    for (uint32_t i = 0; i < 6; i++) {
        CHECK(t, ask(ops[i], i + 1u));
        CHECK(t, shows(i == 0 ? "records 0 rejected 0" : shown[i - 1u]));
        CHECK_EQ_I64(t, turn(), APP_OK);
        CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->outcome, want[i]);
        CHECK(t, shows(shown[i]));
    }
    CHECK(t, fx_text_starts(fx_call_as(&g_app, k_ana, "put_two", "{}"), "Stored; ticks 0 0 0"));
    CHECK(t, shows("records 5 rejected 1"));
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, &g_replayed), APP_OK);
    CHECK(t, shows("records 5 rejected 1"));
    CHECK(t, !fxn_overcalled());
}

static void t_a_pull_of_300_records_syncs_300_times_and_serves_between_pages(ctest_t *t) {
    fxn_answer_t script[PAGES];
    uint64_t syncs;
    CHECK(t, opened());
    for (uint32_t p = 0; p < PAGES; p++) {
        size_t n = fxn_page_body(g_pages[p], PAGE_BYTES, p * PER_PAGE, PER_PAGE, p + 1u < PAGES ? p + 2u : 0u);
        CHECK(t, n > 0);
        script[p] = (fxn_answer_t){APP_HTTPS_OK, 200, g_pages[p], n, 200};
    }
    fxn_script(script, PAGES);
    CHECK(t, shows("records 0 rejected 0"));
    CHECK(t, ask(FXN_OP_PAGE, 1));
    syncs = fx_fsyncs();
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK(t, app_net_pending(&g_app));
    CHECK(t, shows("records 100 rejected 0"));
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK(t, app_net_pending(&g_app));
    CHECK(t, shows("records 200 rejected 0"));
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK(t, !app_net_pending(&g_app));
    CHECK(t, shows("records 300 rejected 0"));
    CHECK_EQ_U64(t, fx_fsyncs(), syncs + 300u);
    CHECK_EQ_U64(t, fxn_calls(), PAGES);
    CHECK_EQ_STR(t, fxn_seen(1)->path, "/records?page=2&build=2");
    CHECK_EQ_STR(t, fxn_seen(2)->path, "/records?page=3&build=3");
    CHECK_EQ_U64(t, fxn_done_count(&g_app, FXN_PULL_ID), PAGES);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->call, 3);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->commands, PER_PAGE);
    CHECK_EQ_U64(t, fxn_records(&g_app)->values[299], 1299);
    CHECK(t, !fxn_overcalled());
}

static void t_nothing_of_the_executor_runs_during_replay(ctest_t *t) {
    ev_t note = fxn_note(FXN_PULL_ID, FXN_OP_PAGE, 9);
    CHECK(t, opened());
    fxn_script(NULL, 0);
    CHECK(t, fxn_run(&g_app, &note));
    CHECK(t, app_net_pending(&g_app));
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, &g_replayed), APP_OK);
    CHECK_EQ_U64(t, g_replayed.events, 1);
    CHECK(t, fxn_take_keys(&g_app));
    CHECK(t, !app_net_pending(&g_app));
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK_EQ_U64(t, fxn_calls(), 0);
    CHECK_EQ_U64(t, fxn_done_count(&g_app, FXN_PULL_ID), 0);
    CHECK(t, fxn_session_seen(0) == NULL);
    CHECK_EQ_U64(t, fxn_probe(&g_app)->ticks, 0);
}

static void t_without_an_https_port_the_call_is_unreachable(ctest_t *t) {
    CHECK(t, opened());
    app_use_https(&g_app, (app_https_t){NULL, NULL});
    CHECK(t, ask(FXN_OP_PAGE, 1));
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->outcome, CLUB_NET_UNREACHABLE);
    CHECK_EQ_U64(t, fxn_calls(), 0);
}

static void t_an_oversized_body_is_too_large_and_parse_is_not_called(ctest_t *t) {
    fxn_answer_t script[] = {{APP_HTTPS_OK, 200, g_large, sizeof g_large, 0}};
    memset(g_large, '1', sizeof g_large);
    CHECK(t, opened());
    fxn_script(script, 1);
    CHECK(t, ask(FXN_OP_PAGE, 1));
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->outcome, CLUB_NET_TOO_LARGE);
    CHECK_EQ_U64(t, fxn_records(&g_app)->n_stored, 0);
    CHECK(t, shows("records 0 rejected 0"));
}

static void t_net_turn_refuses_a_closed_app_and_a_missing_clock(ctest_t *t) {
    CHECK(t, opened());
    CHECK_EQ_I64(t, app_net_turn(NULL, fx_mono(), fx_wall()), APP_E_ARG);
    CHECK_EQ_I64(t, app_net_turn(&g_app, (ports_clock_t){NULL, NULL}, fx_wall()), APP_E_ARG);
    CHECK(t, !app_net_pending(NULL));
    CHECK(t, !app_wrote(NULL));
}

CTEST_SUITE("app_net_guard",
            {"requests_are_answered_before_between_and_after_failing_exchanges",
             t_requests_are_answered_before_between_and_after_failing_exchanges},
            {"a_pull_of_300_records_syncs_300_times_and_serves_between_pages",
             t_a_pull_of_300_records_syncs_300_times_and_serves_between_pages},
            {"nothing_of_the_executor_runs_during_replay", t_nothing_of_the_executor_runs_during_replay},
            {"without_an_https_port_the_call_is_unreachable", t_without_an_https_port_the_call_is_unreachable},
            {"an_oversized_body_is_too_large_and_parse_is_not_called",
             t_an_oversized_body_is_too_large_and_parse_is_not_called},
            {"net_turn_refuses_a_closed_app_and_a_missing_clock", t_net_turn_refuses_a_closed_app_and_a_missing_clock})

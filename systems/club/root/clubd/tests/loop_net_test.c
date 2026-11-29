#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"
#include "systems/club/root/clubd/clubd.h"
#include "systems/club/root/clubd/tests/lisfx.h"

enum { PAGES = 3, PER_PAGE = 10, PAGE_BYTES = 1024 };

static const char k_ana[] = "ana@example.com";

static app_t g_app;
static app_replay_t g_replayed;
static clubd_loop_t g_loop;
static char g_pages[PAGES][PAGE_BYTES];

static bool started(void) {
    fxn_reset();
    lisfx_reset();
    if (!fx_start()) {
        return false;
    }
    app_use_https(&g_app, fxn_https());
    app_use_clocks(&g_app, fx_mono(), fx_wall());
    clubd_loop_init(&g_loop, &g_app, lisfx_listener(), fx_mono(), fx_wall(), lisfx_say());
    return fx_access_log(&g_app) && app_open(&g_app, fx_fs(), NULL, 0, &g_replayed) == APP_OK &&
           clubd_start(&g_loop) == CLUBD_RUNNING && fxn_key_fetches() == 1 && !app_net_pending(&g_app);
}

static const char *show_request(void) {
    static const char body[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":"
                               "\"show_records\",\"arguments\":{}}}";
    return fx_post(fx_caller(k_ana), body);
}

static size_t turns(size_t n) {
    size_t running = 0;
    for (size_t i = 0; i < n; i++) {
        running += clubd_turn(&g_loop) == CLUBD_RUNNING ? 1u : 0u;
    }
    return running;
}

static core_str_t reply(const lisfx_conn_t *c) {
    return (core_str_t){c->reply, c->reply_len};
}

static bool ask(uint8_t adapter, uint32_t call) {
    ev_t e = fxn_ask(adapter, FXN_OP_PAGE, call, 0, 1);
    return fxn_run(&g_app, &e);
}

static void t_the_start_fetch_runs_before_the_first_wait(ctest_t *t) {
    CHECK(t, started());
    CHECK_EQ_U64(t, fxn_key_fetches(), 1);
    CHECK_EQ_U64(t, lisfx_waits(), 0);
    CHECK_EQ_U64(t, fxn_calls(), 0);
    CHECK(t, lisfx_said("clubd: access keys ok http=200 keys=2 skipped=0 dropped=0 kids=5c1f0e7a,invented-key-1"));
    CHECK(t, lisfx_line_was_error(0));
    CHECK_EQ_I64(t, clubd_start(&g_loop), CLUBD_RUNNING);
    CHECK_EQ_U64(t, fxn_key_fetches(), 1);
}

static void t_a_failed_start_fetch_does_not_stop_the_loop(ctest_t *t) {
    fxn_reset();
    lisfx_reset();
    CHECK(t, fx_start());
    app_use_https(&g_app, fxn_https());
    app_use_clocks(&g_app, fx_mono(), fx_wall());
    clubd_loop_init(&g_loop, &g_app, lisfx_listener(), fx_mono(), fx_wall(), lisfx_say());
    fxn_keys_answer(APP_HTTPS_TIMEOUT, 0, NULL);
    CHECK(t, fx_access_log(&g_app));
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, &g_replayed), APP_OK);
    CHECK_EQ_I64(t, clubd_start(&g_loop), CLUBD_RUNNING);
    CHECK(t, lisfx_said("clubd: access keys failed: timed out http=0 keys=0 skipped=0 dropped=0 kids=-"));
    CHECK(t, !app_net_pending(&g_app));
    CHECK_EQ_U64(t, turns(3), 3);
}

static void t_one_exchange_per_turn_and_requests_are_served_between(ctest_t *t) {
    fxn_answer_t script[PAGES];
    lisfx_conn_t *during_first, *during_second;
    uint64_t start;
    CHECK(t, started());
    for (uint32_t p = 0; p < PAGES; p++) {
        size_t n = fxn_page_body(g_pages[p], PAGE_BYTES, p * PER_PAGE, PER_PAGE, p + 1u < PAGES ? p + 2u : 0u);
        script[p] = (fxn_answer_t){APP_HTTPS_OK, 200, g_pages[p], n, 2000};
    }
    fxn_script(script, PAGES);
    start = fx_mono_now();
    during_first = lisfx_arrive(start + 1000, show_request());
    during_second = lisfx_arrive(start + 3000, show_request());
    CHECK(t, ask(FXN_PULL_ID, 1));
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK_EQ_U64(t, fxn_calls(), 1);
    CHECK(t, !during_first->accepted);
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK_EQ_U64(t, fxn_calls(), 2);
    CHECK(t, fx_text_is(reply(during_first), "records 10 rejected 0"));
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK_EQ_U64(t, fxn_calls(), 3);
    CHECK(t, fx_text_is(reply(during_second), "records 20 rejected 0"));
    CHECK_EQ_U64(t, fxn_records(&g_app)->n_stored, PAGES * PER_PAGE);
    CHECK_EQ_U64(t, lisfx_wait_asked(0), 0);
    CHECK_EQ_U64(t, lisfx_wait_asked(1), 0);
    CHECK_EQ_U64(t, lisfx_wait_asked(2), 0);
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK_EQ_U64(t, lisfx_wait_asked(3), 0);
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK_EQ_U64(t, lisfx_wait_asked(4), APP_TICK_MS);
    CHECK_EQ_U64(t, fxn_calls(), PAGES);
    CHECK(t, !fxn_overcalled());
}

static void t_a_long_exchange_gives_one_tick_after_it_not_a_burst(ctest_t *t) {
    fxn_answer_t script[] = {{APP_HTTPS_TIMEOUT, 0, NULL, 0, APP_NET_DEADLINE_MAX_MS}};
    uint64_t start;
    CHECK(t, started());
    fxn_script(script, 1);
    start = fx_mono_now();
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK_EQ_U64(t, fxn_probe(&g_app)->ticks, 1);
    CHECK(t, ask(FXN_PULL_ID, 1));
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK_EQ_U64(t, fx_mono_now(), start + APP_NET_DEADLINE_MAX_MS);
    CHECK_EQ_U64(t, fxn_probe(&g_app)->ticks, 1);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->outcome, CLUB_NET_TIMEOUT);
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK_EQ_U64(t, fxn_probe(&g_app)->ticks, 2);
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK_EQ_U64(t, fxn_probe(&g_app)->ticks, 3);
    CHECK_EQ_U64(t, fxn_probe(&g_app)->tick_mono[2] - fxn_probe(&g_app)->tick_mono[1], APP_TICK_MS);
}

static void t_a_second_call_is_reported_on_standard_error(ctest_t *t) {
    fxn_answer_t script[] = {{APP_HTTPS_OK, 200, "", 0, 0}};
    CHECK(t, started());
    fxn_script(script, 1);
    CHECK(t, ask(FXN_PULL_ID, 1));
    CHECK(t, ask(FXN_PULL_ID, 2));
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK(t, lisfx_said("clubd: adapter 21 asked for a second call"));
    CHECK(t, lisfx_line_was_error(0));
    CHECK_EQ_U64(t, fxn_done_count(&g_app, FXN_PULL_ID), 2);
    CHECK_EQ_U64(t, fxn_calls(), 1);
}

static void t_a_failed_append_during_an_exchange_ends_the_loop_with_exit_3(ctest_t *t) {
    fxn_answer_t script[] = {{APP_HTTPS_OK, 200, "1 5\n2 6\n", 8, 0}};
    CHECK(t, started());
    fxn_script(script, 1);
    CHECK(t, ask(FXN_PULL_ID, 1));
    CHECK(t, fx_arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(t, clubd_serve(&g_loop), CLUBD_EXIT_LOG);
    CHECK(t, lisfx_said("clubd: appending to the event log failed; stopping so that a restart replays the log"));
}

CTEST_SUITE("clubd_loop_net",
            {"the_start_fetch_runs_before_the_first_wait", t_the_start_fetch_runs_before_the_first_wait},
            {"a_failed_start_fetch_does_not_stop_the_loop", t_a_failed_start_fetch_does_not_stop_the_loop},
            {"one_exchange_per_turn_and_requests_are_served_between",
             t_one_exchange_per_turn_and_requests_are_served_between},
            {"a_long_exchange_gives_one_tick_after_it_not_a_burst", t_a_long_exchange_gives_one_tick_after_it_not_a_burst},
            {"a_second_call_is_reported_on_standard_error", t_a_second_call_is_reported_on_standard_error},
            {"a_failed_append_during_an_exchange_ends_the_loop_with_exit_3",
             t_a_failed_append_during_an_exchange_ends_the_loop_with_exit_3})

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"
#include "systems/club/root/clubd/clubd.h"
#include "systems/club/root/clubd/tests/lisfx.h"

enum { HOUR_MS = 3600000 };

static const char k_ana[] = "ana@example.com";
static const char k_stop[] = "clubd: appending to the event log failed; stopping so that a restart replays the log";

static app_t g_app;
static app_replay_t g_replayed;
static clubd_loop_t g_loop;
static char g_body[512];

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

static const char *call_request(const char *tool) {
    core_buf_t b;
    if (!core_buf_init(&b, g_body, sizeof g_body)) {
        return "";
    }
    core_buf_put_str(&b, core_str_from_cstr("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{"
                                            "\"name\":\""));
    core_buf_put_str(&b, core_str_from_cstr(tool));
    core_buf_put_str(&b, core_str_from_cstr("\",\"arguments\":{}}}"));
    return fx_post(fx_caller(k_ana), core_buf_cstr(&b));
}

static size_t turns(size_t n) {
    size_t running = 0;
    for (size_t i = 0; i < n; i++) {
        running += clubd_turn(&g_loop) == CLUBD_RUNNING ? 1u : 0u;
    }
    return running;
}

static uint64_t ticks(void) {
    return fxn_probe(&g_app)->ticks;
}

static uint64_t tick_at(uint64_t i) {
    return fxn_probe(&g_app)->tick_mono[i % FXN_TICK_RING];
}

static core_str_t reply(const lisfx_conn_t *c) {
    return (core_str_t){c->reply, c->reply_len};
}

static void t_ticks_come_once_a_second_over_an_hour(ctest_t *t) {
    uint64_t start, n = 0, spaced = 0;
    CHECK(t, started());
    start = fx_mono_now();
    while (fx_mono_now() < start + HOUR_MS && n < 2u * HOUR_MS / APP_TICK_MS) {
        n += clubd_turn(&g_loop) == CLUBD_RUNNING ? 1u : 0u;
    }
    CHECK_EQ_U64(t, n, HOUR_MS / APP_TICK_MS + 1u);
    CHECK_EQ_U64(t, ticks(), HOUR_MS / APP_TICK_MS + 1u);
    CHECK_EQ_U64(t, tick_at(ticks() - 1u), start + HOUR_MS);
    for (uint64_t i = ticks() - FXN_TICK_RING + 1u; i < ticks(); i++) {
        spaced += tick_at(i) - tick_at(i - 1u) == APP_TICK_MS ? 1u : 0u;
    }
    CHECK_EQ_U64(t, spaced, FXN_TICK_RING - 1u);
    CHECK_EQ_I64(t, fxn_probe(&g_app)->last_now_utc, fx_now() + HOUR_MS / 1000);
    CHECK_EQ_U64(t, lisfx_wait_asked(0), 0);
    CHECK_EQ_U64(t, lisfx_wait_asked(1), APP_TICK_MS);
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), DLOG_HDR_BYTES);
    CHECK_EQ_U64(t, lisfx_lines_other_than("clubd: access keys ok "), 0);
}

static void t_a_write_gives_one_extra_tick_and_keeps_the_schedule(ctest_t *t) {
    uint64_t start;
    lisfx_conn_t *write, *read;
    CHECK(t, started());
    start = fx_mono_now();
    CHECK_EQ_U64(t, turns(3), 3);
    CHECK_EQ_U64(t, ticks(), 3);
    write = lisfx_arrive(start + 2500, call_request("put_two"));
    read = lisfx_arrive(start + 3200, call_request("show_records"));
    CHECK(t, write != NULL && read != NULL);
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK(t, write->accepted && write->closed);
    CHECK_EQ_U64(t, lisfx_status(write), 200);
    CHECK(t, fx_text_is(reply(write), "Stored; ticks 3 3 3"));
    CHECK_EQ_U64(t, ticks(), 4);
    CHECK_EQ_U64(t, tick_at(3), start + 2500);
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK_EQ_U64(t, ticks(), 5);
    CHECK_EQ_U64(t, tick_at(4), start + 3000);
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK(t, fx_text_is(reply(read), "records 2 rejected 0"));
    CHECK_EQ_U64(t, ticks(), 5);
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK_EQ_U64(t, ticks(), 6);
    CHECK_EQ_U64(t, tick_at(5), start + 4000);
}

static void t_no_tick_while_the_wall_clock_is_unsynced(ctest_t *t) {
    lisfx_conn_t *c;
    CHECK(t, started());
    fx_unsync();
    c = lisfx_arrive(fx_mono_now() + 1500, call_request("show_records"));
    CHECK_EQ_U64(t, turns(5), 5);
    CHECK_EQ_U64(t, ticks(), 0);
    CHECK_EQ_U64(t, lisfx_wait_asked(0), CLUBD_WAIT_MS);
    CHECK_EQ_U64(t, lisfx_status(c), 503);
    fx_set_now(fx_now());
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK_EQ_U64(t, ticks(), 1);
}

static void t_app_stop_ends_the_loop_with_exit_3_after_the_reply(ctest_t *t) {
    lisfx_conn_t *first, *second;
    CHECK(t, started());
    first = lisfx_arrive(fx_mono_now() + 100, call_request("show_records"));
    CHECK_EQ_U64(t, turns(2), 2);
    CHECK(t, fx_text_is(reply(first), "records 0 rejected 0"));
    CHECK(t, fx_arm(SIMFS_FAULT_FSYNC_IO, 1));
    second = lisfx_arrive(fx_mono_now() + 5000, call_request("put_two"));
    CHECK_EQ_I64(t, clubd_serve(&g_loop), CLUBD_EXIT_LOG);
    CHECK_EQ_U64(t, lisfx_status(second), 500);
    CHECK(t, second->closed);
    CHECK(t, lisfx_said(k_stop));
    CHECK(t, lisfx_line_was_error(0));
}

static void t_a_broken_listener_ends_the_loop_with_exit_1(ctest_t *t) {
    CHECK(t, started());
    lisfx_break();
    CHECK_EQ_I64(t, clubd_turn(&g_loop), CLUBD_EXIT_FAIL);
    CHECK(t, lisfx_said("clubd: waiting for connections failed: the listener is broken"));
}

static bool request_file(uint64_t nonce, const char *name) {
    char mem[128];
    core_buf_t b;
    if (!core_buf_init(&b, mem, sizeof mem)) {
        return false;
    }
    core_buf_put_u64(&b, nonce);
    core_buf_put_char(&b, ' ');
    core_buf_put_str(&b, core_str_from_cstr(name));
    core_buf_put_char(&b, '\n');
    return fx_write_raw("import.request", core_buf_cstr(&b), core_buf_len(&b));
}

static bool result_is(const char *want) {
    ports_kfs_t fs = fx_fs();
    size_t n = 0;
    return fs.ops->read_all(fs.ctx, app_import_result_name(), g_body, sizeof g_body, &n) == PORTS_KFS_OK &&
           core_str_eq((core_str_t){g_body, n}, core_str_from_cstr(want));
}

static void t_the_loop_runs_import_requests_and_reports_bad_ones(ctest_t *t) {
    ev_t two[2] = {fxn_put(4, 40), fxn_put(5, 50)};
    CHECK(t, started());
    fx_clear();
    fx_push(&two[0]);
    fx_push(&two[1]);
    CHECK(t, fx_write_records("two.bin"));
    CHECK_EQ_U64(t, fx_mono_now(), 1);
    CHECK(t, request_file(fx_mono_now(), "two.bin"));
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK_EQ_U64(t, fxn_records(&g_app)->n_stored, 2);
    CHECK(t, result_is("1 imported: commands 2, facts appended 2, rejected 0\n"));
    CHECK(t, fx_write_raw("import.request", "garbage", 7));
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK(t, lisfx_said("clubd: ignored an import request that is not \"<nonce> <FILE>\""));
    CHECK(t, request_file(fx_mono_now() + 2u * APP_IMPORT_WAIT_MS, "two.bin"));
    CHECK_EQ_U64(t, turns(1), 1);
    CHECK(t, lisfx_said("clubd: ignored an import request older than 300 s"));
    CHECK_EQ_U64(t, lisfx_lines_other_than("clubd: access keys ok "), 2);
}

CTEST_SUITE("clubd_loop",
            {"ticks_come_once_a_second_over_an_hour", t_ticks_come_once_a_second_over_an_hour},
            {"a_write_gives_one_extra_tick_and_keeps_the_schedule",
             t_a_write_gives_one_extra_tick_and_keeps_the_schedule},
            {"no_tick_while_the_wall_clock_is_unsynced", t_no_tick_while_the_wall_clock_is_unsynced},
            {"app_stop_ends_the_loop_with_exit_3_after_the_reply", t_app_stop_ends_the_loop_with_exit_3_after_the_reply},
            {"a_broken_listener_ends_the_loop_with_exit_1", t_a_broken_listener_ends_the_loop_with_exit_1},
            {"the_loop_runs_import_requests_and_reports_bad_ones",
             t_the_loop_runs_import_requests_and_reports_bad_ones})

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

static const char k_ana[] = "ana@example.com";
static const char k_credentials[] = "FXPULL_HOST=records.example.com\nFXPULL_TOKEN=fake-token-1\n";
static const char k_three[] = "1 101\n2 102\n3 103\n";

static app_t g_app;
static app_replay_t g_replayed;
static char g_why[256];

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

static bool with_credentials(void) {
    core_buf_t why;
    return core_buf_init(&why, g_why, sizeof g_why) && fx_credentials_with_access(&g_app, "log", k_credentials);
}

static bool ask(uint8_t adapter, uint16_t op, uint32_t call, uint32_t deadline_ms) {
    ev_t e = fxn_ask(adapter, op, call, deadline_ms, 1);
    return fxn_run(&g_app, &e);
}

static app_rc_t turn(void) {
    return app_net_turn(&g_app, fx_mono(), fx_wall());
}

static fxn_answer_t answer(app_https_rc_t rc, uint16_t status, const char *body) {
    fxn_answer_t a = {rc, status, body, body == NULL ? 0u : strlen(body), 0};
    return a;
}

static uint32_t arg_u32(const club_net_done_t *d, size_t at) {
    uint32_t v;
    memcpy(&v, d->arg + at, sizeof v);
    return v;
}

static bool all_zero(const char *p, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (p[i] != 0) {
            return false;
        }
    }
    return true;
}

static void t_one_exchange_per_turn_sends_the_request_as_built(ctest_t *t) {
    fxn_answer_t script[] = {answer(APP_HTTPS_OK, 200, k_three), answer(APP_HTTPS_OK, 200, k_three)};
    CHECK(t, opened() && with_credentials());
    fxn_script(script, 2);
    CHECK(t, !app_net_pending(&g_app));
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_PAGE, 1, 0));
    CHECK(t, ask(FXN_PUSH_ID, FXN_OP_PAGE, 1, 0));
    CHECK(t, app_net_pending(&g_app));
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK_EQ_U64(t, fxn_calls(), 1);
    CHECK(t, app_net_pending(&g_app));
    CHECK_EQ_STR(t, fxn_seen(0)->method, "GET");
    CHECK_EQ_STR(t, fxn_seen(0)->host, "records.example.com");
    CHECK_EQ_STR(t, fxn_seen(0)->path, "/records?page=1&build=1");
    CHECK_EQ_STR(t, fxn_seen(0)->authorization, "Bearer fake-token-1");
    CHECK(t, fxn_seen(0)->authorized);
    CHECK_EQ_U64(t, fxn_seen(0)->body_len, 0);
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK_EQ_U64(t, fxn_calls(), 2);
    CHECK_EQ_STR(t, fxn_seen(1)->host, "push.example.com");
    CHECK_EQ_STR(t, fxn_seen(1)->path, "/push");
    CHECK(t, !fxn_seen(1)->authorized);
    CHECK(t, !app_net_pending(&g_app));
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK_EQ_U64(t, fxn_calls(), 2);
    CHECK(t, !fxn_overcalled());
}

static void t_parse_commands_reach_the_hub_and_the_done_carries_the_outcome(ctest_t *t) {
    fxn_answer_t script[] = {answer(APP_HTTPS_OK, 200, k_three)};
    const club_net_done_t *d;
    uint64_t syncs;
    CHECK(t, opened());
    fxn_script(script, 1);
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_PAGE, 41, 0));
    syncs = fx_fsyncs();
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK_EQ_STR(t, fxn_seen(0)->host, "pull.example.com");
    CHECK(t, !fxn_seen(0)->authorized);
    CHECK_EQ_U64(t, fxn_records(&g_app)->n_stored, 3);
    CHECK_EQ_U64(t, fxn_records(&g_app)->values[2], 102);
    CHECK_EQ_U64(t, fx_fsyncs(), syncs + 3u);
    d = fxn_last_done(&g_app, FXN_PULL_ID);
    CHECK_EQ_U64(t, fxn_done_count(&g_app, FXN_PULL_ID), 1);
    CHECK_EQ_U64(t, d->call, 41);
    CHECK_EQ_U64(t, d->op, FXN_OP_PAGE);
    CHECK_EQ_U64(t, d->adapter, FXN_PULL_ID);
    CHECK_EQ_U64(t, d->outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, d->http_status, 200);
    CHECK_EQ_U64(t, d->commands, 3);
    CHECK_EQ_I64(t, d->now_utc, fx_now());
    CHECK_EQ_U64(t, arg_u32(d, 8), 3);
    CHECK_EQ_U64(t, d->arg[0], 0);
}

static void t_each_transport_failure_maps_to_its_outcome(ctest_t *t) {
    static const app_https_rc_t rcs[] = {APP_HTTPS_UNREACHABLE, APP_HTTPS_TLS,         APP_HTTPS_TIMEOUT,
                                         APP_HTTPS_TOO_LARGE,   APP_HTTPS_BAD_ANSWER, APP_HTTPS_REFUSED};
    static const club_net_outcome_t want[] = {CLUB_NET_UNREACHABLE, CLUB_NET_UNREACHABLE, CLUB_NET_TIMEOUT,
                                              CLUB_NET_TOO_LARGE,   CLUB_NET_BAD_ANSWER,  CLUB_NET_REFUSED};
    fxn_answer_t script[6];
    CHECK(t, opened());
    for (size_t i = 0; i < 6; i++) {
        script[i] = answer(rcs[i], 200, k_three);
    }
    fxn_script(script, 6);
    for (uint32_t i = 0; i < 6; i++) {
        const club_net_done_t *d;
        CHECK(t, ask(FXN_PULL_ID, FXN_OP_PAGE, 10u + i, 0));
        CHECK_EQ_I64(t, turn(), APP_OK);
        d = fxn_last_done(&g_app, FXN_PULL_ID);
        CHECK_EQ_U64(t, d->call, 10u + i);
        CHECK_EQ_U64(t, d->outcome, want[i]);
        CHECK_EQ_U64(t, d->http_status, 0);
        CHECK_EQ_U64(t, d->commands, 0);
    }
    CHECK_EQ_U64(t, fxn_records(&g_app)->n_stored, 0);
    CHECK_EQ_U64(t, fxn_calls(), 6);
}

static void t_the_budget_is_ten_seconds_by_default_and_at_most_fifteen(ctest_t *t) {
    static const uint32_t asked[] = {0, 1234, 15000, 15001, 20000};
    static const uint64_t budget[] = {10000, 1234, 15000, 15000, 15000};
    fxn_answer_t script[5];
    CHECK(t, opened());
    for (size_t i = 0; i < 5; i++) {
        script[i] = answer(APP_HTTPS_OK, 200, "");
    }
    fxn_script(script, 5);
    for (size_t i = 0; i < 5; i++) {
        CHECK(t, ask(FXN_PULL_ID, FXN_OP_PAGE, 1, asked[i]));
        CHECK_EQ_I64(t, turn(), APP_OK);
        CHECK_EQ_U64(t, fxn_seen(i)->deadline_ms - fxn_seen(i)->now_ms, budget[i]);
    }
}

static void t_a_second_call_for_a_busy_adapter_is_answered_limited(ctest_t *t) {
    fxn_answer_t script[] = {answer(APP_HTTPS_OK, 200, "")};
    uint8_t adapter = 0;
    CHECK(t, opened());
    fxn_script(script, 1);
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_PAGE, 1, 0));
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_PAGE, 2, 0));
    CHECK(t, app_take_second_call(&g_app, &adapter));
    CHECK_EQ_U64(t, adapter, FXN_PULL_ID);
    CHECK(t, !app_take_second_call(&g_app, &adapter));
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK_EQ_U64(t, fxn_done_count(&g_app, FXN_PULL_ID), 2);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->call, 1);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, fxn_calls(), 1);
    CHECK(t, !app_net_pending(&g_app));
}

static void t_a_call_for_an_unknown_adapter_is_answered_limited(ctest_t *t) {
    const club_net_done_t *d;
    uint8_t adapter = 0;
    uint32_t before;
    CHECK(t, opened());
    before = fxn_done_count(&g_app, FXN_UNKNOWN_ID);
    fxn_script(NULL, 0);
    CHECK(t, ask(FXN_UNKNOWN_ID, FXN_OP_PAGE, 5, 0));
    CHECK(t, app_net_pending(&g_app));
    CHECK(t, app_take_second_call(&g_app, &adapter));
    CHECK_EQ_U64(t, adapter, FXN_UNKNOWN_ID);
    CHECK_EQ_I64(t, turn(), APP_OK);
    d = fxn_last_done(&g_app, FXN_UNKNOWN_ID);
    CHECK_EQ_U64(t, fxn_done_count(&g_app, FXN_UNKNOWN_ID), before + 1u);
    CHECK_EQ_U64(t, d->call, 5);
    CHECK_EQ_U64(t, d->outcome, CLUB_NET_LIMITED);
    CHECK_EQ_U64(t, d->http_status, 0);
    CHECK_EQ_U64(t, d->commands, 0);
    CHECK_EQ_I64(t, d->now_utc, fx_now());
    CHECK_EQ_U64(t, fxn_calls(), 0);
    CHECK(t, !app_net_pending(&g_app));
}

static void t_a_refused_build_or_an_empty_host_makes_no_exchange(ctest_t *t) {
    CHECK(t, opened());
    fxn_script(NULL, 0);
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_REFUSE, 1, 0));
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->outcome, CLUB_NET_REFUSED);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->http_status, 0);
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_EMPTY_HOST, 2, 0));
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->call, 2);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->outcome, CLUB_NET_REFUSED);
    CHECK_EQ_U64(t, fxn_calls(), 0);
    CHECK(t, !fxn_overcalled());
}

static void t_the_scratch_is_zero_after_the_exchange(ctest_t *t) {
    fxn_answer_t script[] = {answer(APP_HTTPS_OK, 200, ""), answer(APP_HTTPS_TIMEOUT, 0, NULL)};
    const fxn_seen_t *s;
    CHECK(t, opened() && with_credentials());
    fxn_script(script, 2);
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_SECRET_BODY, 1, 0));
    CHECK_EQ_I64(t, turn(), APP_OK);
    s = fxn_seen(0);
    CHECK_EQ_STR(t, s->authorization, "Bearer fake-token-1");
    CHECK_EQ_STR(t, s->body, "{\"password\":\"fake-body-secret\"}");
    CHECK_EQ_STR(t, s->content_type, "application/json");
    CHECK_EQ_STR(t, s->method, "POST");
    CHECK(t, s->authorization_at != NULL && all_zero(s->authorization_at, s->authorization_len));
    CHECK(t, s->body_at != NULL && all_zero(s->body_at, s->body_len));
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_POST, 2, 0));
    CHECK_EQ_I64(t, turn(), APP_OK);
    s = fxn_seen(1);
    CHECK_EQ_STR(t, s->body, "{\"note\":\"invented\"}");
    CHECK(t, all_zero(s->authorization_at, s->authorization_len) && all_zero(s->body_at, s->body_len));
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->outcome, CLUB_NET_TIMEOUT);
}

static void t_a_failed_append_inside_parse_stops_with_app_e_log(ctest_t *t) {
    fxn_answer_t script[] = {answer(APP_HTTPS_OK, 200, k_three)};
    app_serve_t kind;
    CHECK(t, opened());
    fxn_script(script, 1);
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_PAGE, 1, 0));
    CHECK(t, fx_arm(SIMFS_FAULT_FSYNC_IO, 2));
    CHECK_EQ_I64(t, turn(), APP_E_LOG);
    CHECK_EQ_U64(t, fxn_records(&g_app)->n_stored, 2);
    CHECK_EQ_U64(t, fxn_done_count(&g_app, FXN_PULL_ID), 0);
    CHECK(t, !app_net_pending(&g_app));
    CHECK_EQ_I64(t, turn(), APP_E_LOG);
    CHECK_EQ_U64(t, fx_status(fx_call(&g_app, fx_caller(k_ana), "show_records", "{}", &kind)), 500);
    CHECK_EQ_I64(t, kind, APP_STOP);
    CHECK_EQ_I64(t, app_tick(&g_app, fx_now(), fx_mono_now()), APP_E_LOG);
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, &g_replayed), APP_OK);
    CHECK_EQ_U64(t, fxn_records(&g_app)->n_stored, 1);
}

static void t_commands_the_hub_refuses_are_not_counted(ctest_t *t) {
    fxn_answer_t script[] = {answer(APP_HTTPS_OK, 200, "")};
    const club_net_done_t *d;
    CHECK(t, opened());
    fxn_script(script, 1);
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_JUNK, 1, 0));
    CHECK_EQ_I64(t, turn(), APP_OK);
    d = fxn_last_done(&g_app, FXN_PULL_ID);
    CHECK_EQ_U64(t, d->outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, d->commands, 2);
    CHECK_EQ_U64(t, arg_u32(d, 8), 2);
    CHECK_EQ_U64(t, fxn_records(&g_app)->n_rejected, 1);
    CHECK_EQ_U64(t, fxn_records(&g_app)->values[3], 33);
    CHECK_EQ_U64(t, fxn_records(&g_app)->values[1], 0);
    CHECK(t, fx_text_is(fx_call_as(&g_app, k_ana, "show_records", "{}"), "records 1 rejected 1"));
}

static void t_retry_after_is_zero_when_the_answer_has_none(ctest_t *t) {
    fxn_answer_t script[] = {answer(APP_HTTPS_OK, 429, "slow down"), answer(APP_HTTPS_OK, 401, "")};
    const club_net_done_t *d;
    CHECK(t, opened());
    fxn_script(script, 2);
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_PAGE, 1, 0));
    CHECK_EQ_I64(t, turn(), APP_OK);
    d = fxn_last_done(&g_app, FXN_PULL_ID);
    CHECK_EQ_U64(t, d->outcome, CLUB_NET_LIMITED);
    CHECK_EQ_U64(t, d->http_status, 429);
    CHECK_EQ_U64(t, d->retry_after_s, 0);
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_PAGE, 2, 0));
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->outcome, CLUB_NET_UNAUTHORIZED);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->http_status, 401);
}

static void t_a_sync_module_sees_the_retry_after_of_the_answer(ctest_t *t) {
    fxn_answer_t script[] = {answer(APP_HTTPS_OK, 429, "wait"), answer(APP_HTTPS_OK, 503, "wait"),
                             answer(APP_HTTPS_OK, 503, "wait"), answer(APP_HTTPS_OK, 200, "wait")};
    const uint32_t given[] = {120, 3600, 86400, 0};
    const uint32_t want[] = {120, 3600, UINT16_MAX, 0};
    CHECK(t, opened());
    fxn_script(script, 4);
    for (uint32_t answer_at = 0; answer_at < 4; answer_at++) {
        fxn_script_retry_after(answer_at, given[answer_at]);
    }
    for (uint32_t answer_at = 0; answer_at < 4; answer_at++) {
        CHECK(t, ask(FXN_PULL_ID, FXN_OP_PAGE, answer_at + 1u, 0));
        CHECK_EQ_I64(t, turn(), APP_OK);
        CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->call, answer_at + 1u);
        CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->http_status, script[answer_at].status);
        CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->retry_after_s, want[answer_at]);
    }
    CHECK(t, !fxn_overcalled());
}

static void t_a_transport_failure_carries_no_retry_after(ctest_t *t) {
    fxn_answer_t script[] = {answer(APP_HTTPS_TIMEOUT, 0, NULL)};
    CHECK(t, opened());
    fxn_script(script, 1);
    fxn_script_retry_after(0, 30);
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_PAGE, 1, 0));
    CHECK_EQ_I64(t, turn(), APP_OK);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->outcome, CLUB_NET_TIMEOUT);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->retry_after_s, 0);
}

static void t_the_done_of_an_unsynced_wall_clock_has_time_zero(ctest_t *t) {
    fxn_answer_t script[] = {answer(APP_HTTPS_OK, 200, "")};
    CHECK(t, opened());
    fxn_script(script, 1);
    CHECK(t, ask(FXN_PULL_ID, FXN_OP_PAGE, 1, 0));
    CHECK_EQ_I64(t, app_net_turn(&g_app, fx_mono(), fx_unsynced_wall()), APP_OK);
    CHECK_EQ_I64(t, fxn_last_done(&g_app, FXN_PULL_ID)->now_utc, 0);
    CHECK_EQ_U64(t, fxn_last_done(&g_app, FXN_PULL_ID)->outcome, CLUB_NET_OK);
}

CTEST_SUITE("app_net",
            {"one_exchange_per_turn_sends_the_request_as_built", t_one_exchange_per_turn_sends_the_request_as_built},
            {"parse_commands_reach_the_hub_and_the_done_carries_the_outcome",
             t_parse_commands_reach_the_hub_and_the_done_carries_the_outcome},
            {"each_transport_failure_maps_to_its_outcome", t_each_transport_failure_maps_to_its_outcome},
            {"the_budget_is_ten_seconds_by_default_and_at_most_fifteen",
             t_the_budget_is_ten_seconds_by_default_and_at_most_fifteen},
            {"a_second_call_for_a_busy_adapter_is_answered_limited",
             t_a_second_call_for_a_busy_adapter_is_answered_limited},
            {"a_call_for_an_unknown_adapter_is_answered_limited", t_a_call_for_an_unknown_adapter_is_answered_limited},
            {"a_refused_build_or_an_empty_host_makes_no_exchange", t_a_refused_build_or_an_empty_host_makes_no_exchange},
            {"the_scratch_is_zero_after_the_exchange", t_the_scratch_is_zero_after_the_exchange},
            {"a_failed_append_inside_parse_stops_with_app_e_log", t_a_failed_append_inside_parse_stops_with_app_e_log},
            {"commands_the_hub_refuses_are_not_counted", t_commands_the_hub_refuses_are_not_counted},
            {"retry_after_is_zero_when_the_answer_has_none", t_retry_after_is_zero_when_the_answer_has_none},
            {"a_sync_module_sees_the_retry_after_of_the_answer", t_a_sync_module_sees_the_retry_after_of_the_answer},
            {"a_transport_failure_carries_no_retry_after", t_a_transport_failure_carries_no_retry_after},
            {"the_done_of_an_unsynced_wall_clock_has_time_zero", t_the_done_of_an_unsynced_wall_clock_has_time_zero})

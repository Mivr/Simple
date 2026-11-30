#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

enum {
    HOUR_S = 3600,
    ICASH_ID = 1,
    ICASH_TURNS_IN_AN_HOUR = HOUR_S / 900 + 1,
    HOURLY_KEY_FETCH = 1,
    WEBSITE_REFUSED_BUILDS_UNTIL_SYNC_NOW = 1,
    VIVA_REFUSED_BUILDS_IN_AN_HOUR = HOUR_S / 900 + 1,
    TURNS_IN_AN_HOUR = ICASH_TURNS_IN_AN_HOUR + HOURLY_KEY_FETCH + WEBSITE_REFUSED_BUILDS_UNTIL_SYNC_NOW +
                       VIVA_REFUSED_BUILDS_IN_AN_HOUR,
    ICASH_FIRST_TURN = 1,
    VIVA_FIRST_REFUSED_BUILD = 1,
    FIRST_TURNS = ICASH_FIRST_TURN + WEBSITE_REFUSED_BUILDS_UNTIL_SYNC_NOW + VIVA_FIRST_REFUSED_BUILD,
    ICASH_TURNS_AFTER_ITS_SYNC_NOW = 1
};

static const char k_ana[] = "ana@example.com";
static const char k_icash[] = "ICASH_KEY=fake-key-1\n"
                              "ICASH_SECRET=fake-secret-1\n"
                              "ICASH_USER=7\n"
                              "ICASH_WAREHOUSE=3\n"
                              "ICASH_DOOR_REGISTERS=1\n"
                              "ICASH_BAR_REGISTERS=2\n"
                              "ICASH_CASH_PAY_TYPES=1\n"
                              "ICASH_CARD_PAY_TYPES=2\n"
                              "ICASH_TIP_ITEMS=TIP1\n";
static const char k_not_configured[] = "4 outside systems.\n"
                                       "pos: last successful pull never; last failure 2027-01-01 03:00: not "
                                       "configured; waiting changes 0; failed changes 0; idle.\n"
                                       "access: last successful pull 2027-01-01 03:00; last failure none; "
                                       "waiting changes 0; failed changes 0; idle.\n"
                                       "website: last successful pull never; last failure 2027-01-01 02:00: not "
                                       "configured; waiting changes 0; failed changes 0; idle.\n"
                                       "viva: last successful pull never; last failure 2027-01-01 03:00: not "
                                       "configured; waiting changes 0; failed changes 0; idle.\n";

static const char k_denied[] = "{\"status\":0,\"error_message\":\"Access denied\"}";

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

static bool configured(void) {
    fxn_reset();
    if (!fx_start() || !fx_credentials_with_access(&g_app, "log", k_icash)) {
        return false;
    }
    app_use_https(&g_app, fxn_https());
    app_use_clocks(&g_app, fx_mono(), fx_wall());
    return app_open(&g_app, fx_fs(), NULL, 0, &g_replayed) == APP_OK && fxn_take_keys(&g_app);
}

static int64_t wall_now(void) {
    ports_wall_t wall = fx_wall();
    ports_wall_time_t now = {0, 0};
    return wall.ops->now_utc(wall.ctx, &now) == PORTS_WALL_OK ? now.sec : 0;
}

static size_t run_seconds(uint32_t seconds) {
    size_t net_turns = 0;
    for (uint32_t slot = 0; slot <= seconds; slot++) {
        if (app_tick(&g_app, wall_now(), fx_mono_now()) != APP_OK) {
            return SIZE_MAX;
        }
        while (app_net_pending(&g_app)) {
            net_turns++;
            if (app_net_turn(&g_app, fx_mono(), fx_wall()) != APP_OK) {
                return SIZE_MAX;
            }
        }
        if (slot < seconds) {
            fx_advance(1000);
        }
    }
    return net_turns;
}

static bool holds(core_str_t text, const char *want) {
    size_t len = strlen(want);
    for (size_t at = 0; len <= text.len && at <= text.len - len; at++) {
        if (memcmp(text.ptr + at, want, len) == 0) {
            return true;
        }
    }
    return false;
}

static void t_without_credentials_an_hour_of_ticks_makes_no_call(ctest_t *t) {
    uint64_t size;
    size_t net_turns;
    CHECK(t, opened());
    size = fx_file_size(app_log_name());
    net_turns = run_seconds(HOUR_S);
    CHECK_EQ_U64(t, net_turns, TURNS_IN_AN_HOUR);
    CHECK_EQ_U64(t, fxn_key_fetches(), 1u + HOURLY_KEY_FETCH);
    CHECK_EQ_U64(t, fxn_calls(), 0);
    CHECK(t, !fxn_overcalled());
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), size);
}

static void t_without_credentials_the_status_says_not_configured(ctest_t *t) {
    core_str_t reply;
    CHECK(t, opened());
    CHECK_EQ_U64(t, run_seconds(HOUR_S), TURNS_IN_AN_HOUR);
    reply = fx_act_as(&g_app, k_ana, "sync", "status", "{}");
    CHECK(t, !fx_tool_error(reply));
    CHECK(t, fx_text_is(reply, k_not_configured));
    CHECK_EQ_U64(t, fxn_calls(), 0);
}

static void t_sync_now_without_credentials_still_makes_no_call(ctest_t *t) {
    core_str_t reply;
    CHECK(t, opened());
    CHECK_EQ_U64(t, run_seconds(10), FIRST_TURNS);
    reply = fx_act_as(&g_app, k_ana, "sync", "run", "{\"system\":\"pos\"}");
    CHECK(t, !fx_tool_error(reply));
    CHECK(t, fx_text_starts(reply, "Requested a sync of pos; it runs in the background.\n"));
    CHECK(t, holds(fx_tool_text(reply), ": not configured;"));
    CHECK_EQ_U64(t, run_seconds(60), ICASH_TURNS_AFTER_ITS_SYNC_NOW);
    CHECK_EQ_U64(t, fxn_calls(), 0);
}

static void t_with_configuration_the_first_exchange_is_the_adapters_own_login(ctest_t *t) {
    fxn_answer_t script[] = {{APP_HTTPS_OK, 200, k_denied, sizeof k_denied - 1u, 0}};
    const fxn_seen_t *seen;
    CHECK(t, configured());
    fxn_script(script, 1);
    CHECK_EQ_U64(t, run_seconds(0), FIRST_TURNS);
    CHECK_EQ_U64(t, fxn_calls(), 1);
    CHECK(t, !fxn_overcalled());
    seen = fxn_seen(0);
    CHECK_EQ_STR(t, seen->method, "POST");
    CHECK_EQ_STR(t, seen->host, "v5.icash.bg");
    CHECK_EQ_STR(t, seen->path, "/clientapi/v1/login");
    CHECK_EQ_STR(t, seen->content_type, "application/x-www-form-urlencoded");
    CHECK(t, !seen->authorized);
    CHECK(t, strncmp(seen->body, "api_key=fake-key-1&nonce=", 25) == 0);
    CHECK(t, strstr(seen->body, "fake-secret-1") == NULL);
}

static void t_with_configuration_a_refused_login_is_reported(ctest_t *t) {
    fxn_answer_t script[] = {{APP_HTTPS_OK, 200, k_denied, sizeof k_denied - 1u, 0}};
    core_str_t reply;
    CHECK(t, configured());
    fxn_script(script, 1);
    CHECK_EQ_U64(t, run_seconds(30), FIRST_TURNS);
    reply = fx_act_as(&g_app, k_ana, "sync", "status", "{}");
    CHECK(t, holds(fx_tool_text(reply), "pos: last successful pull never; last failure 2027-01-01 02:00: the "
                                    "credentials were refused;"));
    CHECK(t, !fxn_overcalled());
}

CTEST_SUITE("app_icash",
            {"without_credentials_an_hour_of_ticks_makes_no_call",
             t_without_credentials_an_hour_of_ticks_makes_no_call},
            {"without_credentials_the_status_says_not_configured",
             t_without_credentials_the_status_says_not_configured},
            {"sync_now_without_credentials_still_makes_no_call", t_sync_now_without_credentials_still_makes_no_call},
            {"with_configuration_the_first_exchange_is_the_adapters_own_login",
             t_with_configuration_the_first_exchange_is_the_adapters_own_login},
            {"with_configuration_a_refused_login_is_reported", t_with_configuration_a_refused_login_is_reported})

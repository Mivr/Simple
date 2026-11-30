#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1sync/d1sync.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

enum {
    HOUR_S = 3600,
    REFUSED_BUILDS_UNTIL_SYNC_NOW = 1,
    PULL_BUDGET_MS = 10000,
    PUSH_BUDGET_MS = 15000,
    COLD_START_EXCHANGES = 4,
    CHECK_THEN_UPDATE_EXCHANGES = 2,
    UNAUTHORIZED_EXCHANGES = 1,
    HTTP_OK = 200,
    HTTP_UNAUTHORIZED = 401,
    SECOND_MS = 1000
};

static const char k_ana[] = "ana@example.com";
static const char k_d1_keys[] = "D1_ACCOUNT=0123456789abcdef0123456789abcdef\n"
                                "D1_DATABASE=4f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5b\n"
                                "D1_TOKEN=fake-d1-token-not-real\n"
                                "D1_MANAGE_KEY=00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\n"
                                "D1_BRAND_1=6a7b8c9d-0e1f-4a2b-8c3d-4e5f6a7b8c9d "
                                "https://club.example/events Example Club\n";
static const char k_d1_without_manage_key[] = "D1_ACCOUNT=0123456789abcdef0123456789abcdef\n"
                                              "D1_DATABASE=4f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5b\n"
                                              "D1_TOKEN=fake-d1-token-not-real\n";
static const char *const k_secrets[] = {"fake-d1-token-not-real", "0123456789abcdef0123456789abcdef",
                                        "4f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5b",
                                        "00112233445566778899aabbccddeeff", "Bearer"};

static const char k_host[] = "api.cloudflare.com";
static const char k_path[] = "/client/v4/accounts/0123456789abcdef0123456789abcdef/d1/database/"
                             "4f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5b/query";
static const char k_cold_start_pull[] =
    "{\"sql\":\"SELECT * FROM (SELECT strftime('%Y-%m-%dT%H:%M:%f', updated_at) AS k, substr(id, 1, 40) AS id, "
    "substr(event_id, 1, 40) AS event, substr(table_id, 1, 20) AS tbl, party_size AS party, substr(arrival_time, 1, "
    "8) AS arrival, substr(status, 1, 16) AS status, substr(cancelled_at, 1, 40) AS cancelled, substr(created_at, 1, "
    "40) AS created, substr(updated_at, 1, 40) AS updated, substr(language, 1, 8) AS lang, substr(name, 1, 128) AS "
    "name, substr(phone, 1, 32) AS phone, substr(email, 1, 128) AS email, substr(notes, 1, 1024) AS notes, "
    "substr(cancellation_reason, 1, 128) AS reason FROM reservations) WHERE k > ? OR (k = ? AND id > ?) ORDER BY k, "
    "id LIMIT 25\",\"params\":[\"\",\"\",\"\"]}";
static const char k_check_read[] =
    "{\"sql\":\"SELECT * FROM (SELECT substr(id, 1, 40) AS id, substr(event_id, 1, 40) AS event, substr(table_id, 1, "
    "20) AS tbl, party_size AS party, substr(arrival_time, 1, 8) AS arrival, substr(status, 1, 16) AS status, "
    "substr(cancelled_at, 1, 40) AS cancelled, substr(created_at, 1, 40) AS created, substr(updated_at, 1, 40) AS "
    "updated, substr(language, 1, 8) AS lang, substr(name, 1, 128) AS name, substr(phone, 1, 32) AS phone, "
    "substr(email, 1, 128) AS email, substr(notes, 1, 1024) AS notes, substr(cancellation_reason, 1, 128) AS reason "
    "FROM reservations) WHERE id = ?\",\"params\":[\"6f1c2a3b-4d5e-4f60-8a71-0b2c3d4e5f01\"]}";
static const char k_guarded_party_update[] =
    "{\"sql\":\"UPDATE reservations SET table_id = CASE WHEN ? THEN ? ELSE table_id END, party_size = CASE WHEN ? "
    "THEN ? ELSE party_size END, arrival_time = CASE WHEN ? THEN ? ELSE arrival_time END, notes = CASE WHEN ? THEN ? "
    "ELSE notes END, updated_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status = 'active'\","
    "\"params\":[0,null,1,5,0,null,0,null,\"6f1c2a3b-4d5e-4f60-8a71-0b2c3d4e5f01\"]}";

static const char k_series_pull[] = "{\"sql\":\"SELECT * FROM (SELECT substr(id, 1, 40) AS id, substr(name, 1, 120) "
                                   "AS name FROM event_series) WHERE id > ? ORDER BY id LIMIT 200\",\"params\":[\"\"]}";
static const char k_missing_check[] =
    "{\"sql\":\"SELECT substr(value, 1, 40) AS id FROM json_each(?) WHERE value NOT IN (SELECT id FROM reservations)\","
    "\"params\":[\"[\\\"6f1c2a3b-4d5e-4f60-8a71-0b2c3d4e5f01\\\",\\\"6f1c2a3b-4d5e-4f60-8a71-0b2c3d4e5f02\\\"]\"]}";
static const char k_events_pull_head[] = "{\"sql\":\"WITH p AS (SELECT substr(id, 1, 40) AS id, start_datetime, ";
static const char k_events_pull_tail[] = "WHERE p.id > ? ORDER BY p.id LIMIT 50\",\"params\":[\"\"]}";

static const char k_two_reservations[] =
    "{\"result\":[{\"results\":["
    "{\"k\":\"2026-12-20T10:05:00.000\",\"id\":\"6f1c2a3b-4d5e-4f60-8a71-0b2c3d4e5f01\","
    "\"event\":\"3a4b5c6d-7e8f-4a0b-9c1d-2e3f4a5b6c7d\",\"tbl\":\"B3\",\"party\":4,\"arrival\":\"21:30\","
    "\"status\":\"active\",\"cancelled\":null,\"created\":\"2026-12-20T10:00:00Z\","
    "\"updated\":\"2026-12-20T10:05:00Z\","
    "\"lang\":\"en\",\"name\":\"Ana Guest\",\"phone\":\"+000 000 000 001\",\"email\":\"ana.guest@example.com\","
    "\"notes\":\"Near the stage\",\"reason\":null},"
    "{\"k\":\"2026-12-20T11:00:00.000\",\"id\":\"6f1c2a3b-4d5e-4f60-8a71-0b2c3d4e5f02\","
    "\"event\":\"3a4b5c6d-7e8f-4a0b-9c1d-2e3f4a5b6c7d\",\"tbl\":\"C1\",\"party\":2,\"arrival\":\"22:00\","
    "\"status\":\"active\",\"cancelled\":null,\"created\":\"2026-12-20T10:30:00Z\","
    "\"updated\":\"2026-12-20T11:00:00Z\","
    "\"lang\":\"en\",\"name\":\"Bo Guest\",\"phone\":\"+000 000 000 002\",\"email\":\"bo.guest@example.com\","
    "\"notes\":null,\"reason\":null}"
    "],\"success\":true,\"meta\":{\"changes\":0}}],\"errors\":[],\"messages\":[],\"success\":true}";
static const char k_one_event[] =
    "{\"result\":[{\"results\":["
    "{\"id\":\"3a4b5c6d-7e8f-4a0b-9c1d-2e3f4a5b6c7d\",\"starts\":\"2027-01-02T19:00:00Z\","
    "\"ends\":\"2027-01-03T01:00:00Z\",\"brand\":\"6a7b8c9d-0e1f-4a2b-8c3d-4e5f6a7b8c9d\",\"status\":\"published\","
    "\"name\":\"Invented Winter Night\",\"series\":null,\"extra\":null,\"sold_out\":0,\"kind\":\"party\"}"
    "],\"success\":true,\"meta\":{\"changes\":0}}],\"errors\":[],\"messages\":[],\"success\":true}";
static const char k_first_row_unchanged[] =
    "{\"result\":[{\"results\":["
    "{\"id\":\"6f1c2a3b-4d5e-4f60-8a71-0b2c3d4e5f01\","
    "\"event\":\"3a4b5c6d-7e8f-4a0b-9c1d-2e3f4a5b6c7d\",\"tbl\":\"B3\",\"party\":4,\"arrival\":\"21:30\","
    "\"status\":\"active\",\"cancelled\":null,\"created\":\"2026-12-20T10:00:00Z\","
    "\"updated\":\"2026-12-20T10:05:00Z\","
    "\"lang\":\"en\",\"name\":\"Ana Guest\",\"phone\":\"+000 000 000 001\",\"email\":\"ana.guest@example.com\","
    "\"notes\":\"Near the stage\",\"reason\":null}"
    "],\"success\":true,\"meta\":{\"changes\":0}}],\"errors\":[],\"messages\":[],\"success\":true}";
static const char k_no_rows[] =
    "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],\"errors\":[],\"messages\":[],"
    "\"success\":true}";
static const char k_one_row_changed[] =
    "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":1}}],\"errors\":[],\"messages\":[],"
    "\"success\":true}";

static const char k_first[] = "6f1c2a3b-4d5e-4f60-8a71-0b2c3d4e5f01";
static const char k_second[] = "6f1c2a3b-4d5e-4f60-8a71-0b2c3d4e5f02";
static const char k_get_first[] = "{\"reservation_id\":\"6f1c2a3b-4d5e-4f60-8a71-0b2c3d4e5f01\"}";
static const char k_not_configured[] = "website: last successful pull never; last failure 2027-01-01 02:00: not "
                                       "configured; waiting changes 0; failed changes 0; idle.\n";
static const char k_credentials_refused[] = "website: last successful pull never; last failure 2027-01-01 02:00: the "
                                            "credentials were refused; waiting changes 0; failed changes 0; idle.\n";

static app_t g_app;
static app_replay_t g_replayed;

static bool opened_with(const char *extra) {
    fxn_reset();
    fxn_record_authorization_presence_only(true);
    if (!fx_start() || !fx_credentials_with_access(&g_app, "log", extra)) {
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

static bool run_seconds(uint32_t seconds) {
    for (uint32_t slot = 0; slot <= seconds; slot++) {
        if (app_tick(&g_app, wall_now(), fx_mono_now()) != APP_OK) {
            return false;
        }
        while (app_net_pending(&g_app)) {
            if (app_net_turn(&g_app, fx_mono(), fx_wall()) != APP_OK) {
                return false;
            }
        }
        if (slot < seconds) {
            fx_advance(SECOND_MS);
        }
    }
    return true;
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

static bool holds_no_secret(core_str_t text) {
    for (size_t at = 0; at < sizeof k_secrets / sizeof k_secrets[0]; at++) {
        if (holds(text, k_secrets[at])) {
            return false;
        }
    }
    return text.len > 0;
}

static const d1sync_slice_t *sync_slice(void) {
    size_t bytes = 0;
    const void *slice = app_slice(&g_app, CLUB_SLICE_D1, &bytes);
    return bytes == sizeof(d1sync_slice_t) ? slice : NULL;
}

static fxn_answer_t answer_ok(const char *body) {
    return (fxn_answer_t){APP_HTTPS_OK, HTTP_OK, body, strlen(body), 0};
}

static bool cold_start(void) {
    fxn_answer_t script[COLD_START_EXCHANGES] = {answer_ok(k_two_reservations), answer_ok(k_one_event),
                                                 answer_ok(k_no_rows), answer_ok(k_no_rows)};
    fxn_script(script, COLD_START_EXCHANGES);
    return run_seconds(0) && fxn_calls() == COLD_START_EXCHANGES && !fxn_overcalled();
}

static bool sent_whole(const fxn_seen_t *seen, const char *body) {
    return seen != NULL && seen->body_len == strlen(body) && strcmp(seen->body, body) == 0;
}

static bool sent_around(const fxn_seen_t *seen, const char *head, const char *tail) {
    size_t head_len = strlen(head), tail_len = strlen(tail);
    return seen != NULL && seen->body_len < sizeof seen->body && seen->body_len >= head_len + tail_len &&
           memcmp(seen->body, head, head_len) == 0 &&
           memcmp(seen->body + seen->body_len - tail_len, tail, tail_len) == 0;
}

static void check_no_call_and_not_configured(ctest_t *t) {
    const d1sync_slice_t *slice;
    core_str_t reply;
    CHECK(t, run_seconds(HOUR_S));
    CHECK_EQ_U64(t, fxn_calls(), 0);
    CHECK(t, !fxn_overcalled());
    slice = sync_slice();
    CHECK(t, slice != NULL);
    CHECK_EQ_U64(t, slice == NULL ? 0u : slice->run.last_call, REFUSED_BUILDS_UNTIL_SYNC_NOW);
    CHECK_EQ_U64(t, slice == NULL ? 0u : slice->run.not_configured, 1);
    reply = fx_act_as(&g_app, k_ana, "sync", "status", "{}");
    CHECK(t, !fx_tool_error(reply));
    CHECK(t, fx_text_starts(reply, "3 outside systems.\n"));
    CHECK(t, holds(fx_tool_text(reply), k_not_configured));
    CHECK(t, holds_no_secret(reply));
}

static void t_without_d1_keys_an_hour_makes_one_refused_build_and_no_call(ctest_t *t) {
    CHECK(t, opened_with(""));
    check_no_call_and_not_configured(t);
}

static void t_without_the_manage_key_an_hour_makes_one_refused_build_no_call(ctest_t *t) {
    CHECK(t, opened_with(k_d1_without_manage_key));
    check_no_call_and_not_configured(t);
}

static void t_the_first_exchange_is_the_reservation_pull_from_the_table_start(ctest_t *t) {
    const fxn_seen_t *seen;
    CHECK(t, opened_with(k_d1_keys));
    CHECK(t, cold_start());
    seen = fxn_seen(0);
    CHECK_EQ_STR(t, seen->method, "POST");
    CHECK_EQ_STR(t, seen->host, k_host);
    CHECK_EQ_STR(t, seen->path, k_path);
    CHECK_EQ_STR(t, seen->content_type, "application/json");
    CHECK(t, seen->authorized && seen->bearer);
    CHECK_EQ_STR(t, seen->authorization, "");
    CHECK(t, sent_whole(seen, k_cold_start_pull));
    CHECK_EQ_U64(t, seen->deadline_ms - seen->now_ms, PULL_BUDGET_MS);
}

static void t_a_cold_start_then_pulls_events_series_and_the_missing_ids(ctest_t *t) {
    CHECK(t, opened_with(k_d1_keys));
    CHECK(t, cold_start());
    CHECK(t, sent_around(fxn_seen(1), k_events_pull_head, k_events_pull_tail));
    CHECK(t, sent_whole(fxn_seen(2), k_series_pull));
    CHECK(t, sent_whole(fxn_seen(3), k_missing_check));
    for (size_t exchange = 0; exchange < COLD_START_EXCHANGES; exchange++) {
        CHECK_EQ_STR(t, fxn_seen(exchange)->path, k_path);
        CHECK(t, fxn_seen(exchange)->bearer);
    }
}

static void t_a_cold_start_makes_the_two_reservations_and_the_event_readable(ctest_t *t) {
    core_str_t reply;
    CHECK(t, opened_with(k_d1_keys));
    CHECK(t, cold_start());
    reply = fx_tool_text(fx_act_as(&g_app, k_ana, "reservations", "get", k_get_first));
    CHECK(t, holds(reply, "Reservation 6f1c2a3b-4d5e-4f60-8a71-0b2c3d4e5f01: in sync.\n"));
    CHECK(t, holds(reply, "\"Invented Winter Night\", starts 2027-01-02 21:00\n"));
    CHECK(t, holds(reply, "party: 4\n"));
    CHECK(t, holds(reply, "name: Ana Guest\n"));
    CHECK(t, holds(reply, "notes: Near the stage\n"));
    reply = fx_tool_text(fx_act_as(&g_app, k_ana, "reservations", "list", "{\"date\":\"2027-01-02\"}"));
    CHECK(t, holds(reply, "2 reservations on 2027-01-02 in 1 event.\n"));
    CHECK(t, holds(reply, k_first) && holds(reply, k_second));
    CHECK(t, holds(reply, "Bo Guest"));
    reply = fx_tool_text(fx_act_as(&g_app, k_ana, "calendar", "upcoming", "{}"));
    CHECK(t, holds(reply, "\"count\":1"));
    CHECK(t, holds(reply, "\"name\":\"Invented Winter Night\""));
    CHECK(t, holds(reply, "\"brand\":\"Example Club\""));
    CHECK(t, !fxn_overcalled());
}

static void t_an_update_is_read_then_written_with_the_guard_and_ends_applied(ctest_t *t) {
    fxn_answer_t script[CHECK_THEN_UPDATE_EXCHANGES] = {answer_ok(k_first_row_unchanged),
                                                        answer_ok(k_one_row_changed)};
    core_str_t reply;
    CHECK(t, opened_with(k_d1_keys));
    CHECK(t, cold_start());
    reply = fx_act_as(&g_app, k_ana, "reservations", "update",
                       "{\"reservation_id\":\"6f1c2a3b-4d5e-4f60-8a71-0b2c3d4e5f01\",\"party_size\":5}");
    CHECK(t, !fx_tool_error(reply));
    CHECK(t, fx_text_starts(reply, "Requested; not yet on the website.\n"));
    fxn_script(script, CHECK_THEN_UPDATE_EXCHANGES);
    CHECK(t, run_seconds(0));
    CHECK_EQ_U64(t, fxn_calls(), CHECK_THEN_UPDATE_EXCHANGES);
    CHECK(t, !fxn_overcalled());
    CHECK(t, sent_whole(fxn_seen(0), k_check_read));
    CHECK(t, sent_whole(fxn_seen(1), k_guarded_party_update));
    CHECK_EQ_U64(t, fxn_seen(1)->deadline_ms - fxn_seen(1)->now_ms, PUSH_BUDGET_MS);
    reply = fx_tool_text(fx_act_as(&g_app, k_ana, "reservations", "get", k_get_first));
    CHECK(t, holds(reply, "Reservation 6f1c2a3b-4d5e-4f60-8a71-0b2c3d4e5f01: in sync.\n"));
    CHECK(t, holds(reply, "party: 5\n"));
    CHECK(t, holds(reply, "| update party | applied\n"));
}

static void t_a_401_is_a_credentials_problem_shown_without_a_secret(ctest_t *t) {
    fxn_answer_t script[UNAUTHORIZED_EXCHANGES] = {{APP_HTTPS_OK, HTTP_UNAUTHORIZED, NULL, 0, 0}};
    core_str_t reply;
    CHECK(t, opened_with(k_d1_keys));
    fxn_script(script, UNAUTHORIZED_EXCHANGES);
    CHECK(t, run_seconds(60));
    CHECK_EQ_U64(t, fxn_calls(), UNAUTHORIZED_EXCHANGES);
    CHECK(t, !fxn_overcalled());
    reply = fx_act_as(&g_app, k_ana, "sync", "status", "{}");
    CHECK(t, !fx_tool_error(reply));
    CHECK(t, holds(fx_tool_text(reply), k_credentials_refused));
    CHECK(t, holds_no_secret(reply));
}

CTEST_SUITE("app_d1",
            {"without_d1_keys_an_hour_makes_one_refused_build_and_no_call",
             t_without_d1_keys_an_hour_makes_one_refused_build_and_no_call},
            {"without_the_manage_key_an_hour_makes_one_refused_build_no_call",
             t_without_the_manage_key_an_hour_makes_one_refused_build_no_call},
            {"the_first_exchange_is_the_reservation_pull_from_the_table_start",
             t_the_first_exchange_is_the_reservation_pull_from_the_table_start},
            {"a_cold_start_then_pulls_events_series_and_the_missing_ids",
             t_a_cold_start_then_pulls_events_series_and_the_missing_ids},
            {"a_cold_start_makes_the_two_reservations_and_the_event_readable",
             t_a_cold_start_makes_the_two_reservations_and_the_event_readable},
            {"an_update_is_read_then_written_with_the_guard_and_ends_applied",
             t_an_update_is_read_then_written_with_the_guard_and_ends_applied},
            {"a_401_is_a_credentials_problem_shown_without_a_secret",
             t_a_401_is_a_credentials_problem_shown_without_a_secret})

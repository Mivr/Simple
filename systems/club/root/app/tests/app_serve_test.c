#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/club/root/app/app.h"

int64_t fx_now(void);
bool fx_start(void);
ports_kfs_t fx_fs(void);
ports_wall_t fx_unsynced_wall(void);
void fx_set_now(int64_t utc_sec);
void fx_clear(void);
void fx_brand(uint8_t brand, const char *name, const char *url_base);
void fx_event(unsigned n, int64_t start, int64_t end, uint8_t brand, const char *name);
const void *fx_records(size_t *len);
core_str_t fx_serve(app_t *a, const char *raw, size_t len, bool peer_done, app_serve_t *kind);
const char *fx_post(const char *headers, const char *body);
core_str_t fx_list(app_t *a);
core_str_t fx_list_with(app_t *a, const char *arguments);
unsigned fx_status(core_str_t response);
const json_value_t *fx_json_body(core_str_t response);
const json_value_t *fx_at(const json_value_t *v, const char *key);
bool fx_str_is(const json_value_t *v, const char *want);
int64_t fx_count(core_str_t response);
bool fx_lists(core_str_t response, size_t i, const char *name);

static app_t g_app;
static app_replay_t g_replayed;
static app_import_t g_counts;
static const core_str_t g_origins[] = {{"https://client.example", 22}};

static bool open_with_events(void) {
    size_t len = 0;
    const void *records;
    if (!fx_start()) {
        return false;
    }
    fx_brand(1, "Invented Collective", "https://events.example/e/");
    fx_event(1, fx_now() + 600, fx_now() + 3600, 1, "Soon Night");
    fx_event(2, fx_now() + 86400, fx_now() + 90000, 1, "Next Night");
    records = fx_records(&len);
    return app_open(&g_app, fx_fs(), g_origins, 1, &g_replayed) == APP_OK &&
           app_import(&g_app, records, len, &g_counts) == APP_OK && g_counts.facts == 7;
}

static core_str_t serve_text(const char *raw, bool peer_done, app_serve_t *kind) {
    return fx_serve(&g_app, raw, strlen(raw), peer_done, kind);
}

static bool has(core_str_t s, const char *needle) {
    size_t n = strlen(needle);
    for (size_t i = 0; n <= s.len && i <= s.len - n; i++) {
        if (memcmp(s.ptr + i, needle, n) == 0) {
            return true;
        }
    }
    return false;
}

static void t_a_request_before_any_import_returns_an_empty_list(ctest_t *t) {
    core_str_t r;
    CHECK(t, fx_start());
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, &g_replayed), APP_OK);
    r = fx_list(&g_app);
    CHECK_EQ_U64(t, fx_status(r), 200);
    CHECK_EQ_I64(t, fx_count(r), 0);
}

static void t_a_complete_request_is_answered_and_closes_the_connection(ctest_t *t) {
    app_serve_t kind;
    core_str_t r;
    CHECK(t, open_with_events());
    r = serve_text(fx_post("", "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"ping\"}"), false, &kind);
    CHECK_EQ_I64(t, kind, APP_ANSWER);
    CHECK_EQ_U64(t, fx_status(r), 200);
    CHECK(t, has(r, "\r\nConnection: close\r\n"));
    CHECK(t, has(r, "\r\nContent-Type: application/json\r\n"));
    CHECK_EQ_I64(t, fx_count(fx_list(&g_app)), 2);
    CHECK(t, fx_lists(fx_list(&g_app), 0, "Soon Night"));
}

static void t_now_utc_moves_a_past_event_out_of_the_result(ctest_t *t) {
    CHECK(t, open_with_events());
    CHECK_EQ_I64(t, fx_count(fx_list(&g_app)), 2);
    fx_set_now(fx_now() + 3601);
    CHECK_EQ_I64(t, fx_count(fx_list(&g_app)), 1);
    CHECK(t, fx_lists(fx_list(&g_app), 0, "Next Night"));
    CHECK(t, fx_str_is(fx_at(fx_json_body(fx_list(&g_app)), "jsonrpc"), "2.0"));
    fx_set_now(fx_now() + 90001);
    CHECK_EQ_I64(t, fx_count(fx_list(&g_app)), 0);
}

static void t_tool_arguments_reach_the_tool(ctest_t *t) {
    CHECK(t, open_with_events());
    CHECK_EQ_I64(t, fx_count(fx_list_with(&g_app, "{\"limit\":1}")), 1);
    CHECK_EQ_I64(t, fx_count(fx_list_with(&g_app, "{\"brand\":\"invented collective\"}")), 2);
}

static void t_an_incomplete_request_needs_more_bytes(ctest_t *t) {
    app_serve_t kind;
    core_str_t r;
    CHECK(t, open_with_events());
    r = serve_text("POST /mcp HTTP/1.1\r\nHost: localhost\r\nContent-Length: 10\r\n\r\n{\"js", false, &kind);
    CHECK_EQ_I64(t, kind, APP_NEED_MORE);
    CHECK_EQ_U64(t, r.len, 0);
    r = serve_text("GET /mcp HTTP/1.1\r\nHost: loc", false, &kind);
    CHECK_EQ_I64(t, kind, APP_NEED_MORE);
}

static void t_a_request_cut_short_by_the_peer_is_400(ctest_t *t) {
    app_serve_t kind;
    core_str_t r;
    CHECK(t, open_with_events());
    r = serve_text("POST /mcp HTTP/1.1\r\nHost: localhost\r\nContent-Length: 10\r\n\r\n{\"js", true, &kind);
    CHECK_EQ_I64(t, kind, APP_REFUSE);
    CHECK_EQ_U64(t, fx_status(r), 400);
    r = serve_text("", true, &kind);
    CHECK_EQ_I64(t, kind, APP_REFUSE);
    CHECK_EQ_U64(t, fx_status(r), 400);
}

static void t_a_broken_request_is_refused_with_its_parser_status(ctest_t *t) {
    app_serve_t kind;
    core_str_t r;
    CHECK(t, open_with_events());
    r = serve_text("POST /mcp HTTP/1.1\r\nHost: localhost\r\nContent-Length: 70000\r\n\r\n", false, &kind);
    CHECK_EQ_I64(t, kind, APP_REFUSE);
    CHECK_EQ_U64(t, fx_status(r), 413);
    r = serve_text("POST /mcp HTTP/1.1\r\nHost: localhost\r\n\r\n", false, &kind);
    CHECK_EQ_U64(t, fx_status(r), 411);
    r = serve_text("GET /mcp HTTP/2.0\r\nHost: localhost\r\n\r\n", false, &kind);
    CHECK_EQ_U64(t, fx_status(r), 505);
    r = serve_text("GET /mcp HTTP/1.1\nHost: localhost\r\n\r\n", false, &kind);
    CHECK_EQ_U64(t, fx_status(r), 400);
    CHECK(t, has(r, "\r\nConnection: close\r\n"));
}

static size_t put(char *at, const char *text) {
    size_t n = strlen(text);
    memcpy(at, text, n);
    return n;
}

static size_t fill_inbox(char *in) {
    size_t n = put(in, "POST /mcp HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\nX: ");
    memset(in + n, 'a', 8128);
    n += 8128;
    n += put(in + n, "\r\n\r\n10000\r\n");
    memset(in + n, 'b', 65536);
    n += 65536;
    n += put(in + n, "\r\n0\r\nT: ");
    memset(in + n, 'c', 8177);
    return n + 8177;
}

static void t_a_request_that_fills_the_inbox_is_413(ctest_t *t) {
    core_str_t r;
    size_t len;
    CHECK(t, open_with_events());
    len = fill_inbox(app_inbox(&g_app));
    CHECK_EQ_U64(t, len, APP_INBOX_CAP);
    CHECK_EQ_I64(t, app_serve(&g_app, len, false, fx_unsynced_wall(), &r), APP_REFUSE);
    CHECK_EQ_U64(t, fx_status(r), 413);
}

static void t_a_chunked_request_is_served(ctest_t *t) {
    app_serve_t kind;
    core_str_t r;
    CHECK(t, open_with_events());
    r = serve_text("POST /mcp HTTP/1.1\r\nHost: localhost\r\nTransfer-Encoding: chunked\r\n\r\n"
                   "11\r\n{\"jsonrpc\":\"2.0\",\r\n19\r\n\"id\":\"c\",\"method\":\"ping\"}\r\n0\r\n\r\n",
                   false, &kind);
    CHECK_EQ_I64(t, kind, APP_ANSWER);
    CHECK_EQ_U64(t, fx_status(r), 200);
    CHECK(t, fx_str_is(fx_at(fx_json_body(r), "id"), "c"));
}

static void t_the_server_is_simple_club_and_says_times_are_utc(ctest_t *t) {
    app_serve_t kind;
    const json_value_t *result;
    core_str_t r;
    CHECK(t, open_with_events());
    r = serve_text(fx_post("", "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{"
                               "\"protocolVersion\":\"2025-11-25\",\"capabilities\":{}}}"),
                   false, &kind);
    result = fx_at(fx_json_body(r), "result");
    CHECK(t, fx_str_is(fx_at(fx_at(result, "serverInfo"), "name"), "simple-club"));
    CHECK(t, fx_str_is(fx_at(fx_at(result, "serverInfo"), "version"), "0.1.0"));
    CHECK(t, has(r, "\"instructions\":\"Lists the upcoming public events of one venue"));
    CHECK(t, has(r, " in UTC.\""));
}

static void t_an_unsynced_wall_clock_answers_503(ctest_t *t) {
    core_str_t r;
    const char *raw;
    CHECK(t, open_with_events());
    raw = fx_post("", "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"ping\"}");
    memcpy(app_inbox(&g_app), raw, strlen(raw));
    CHECK_EQ_I64(t, app_serve(&g_app, strlen(raw), false, fx_unsynced_wall(), &r), APP_ANSWER);
    CHECK_EQ_U64(t, fx_status(r), 503);
}

static void t_the_origin_allow_list_given_at_open_is_enforced(ctest_t *t) {
    app_serve_t kind;
    const char *body = "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"ping\"}";
    CHECK(t, open_with_events());
    CHECK_EQ_U64(t, fx_status(serve_text(fx_post("Origin: https://client.example\r\n", body), false, &kind)), 200);
    CHECK_EQ_U64(t, fx_status(serve_text(fx_post("Origin: https://attacker.example\r\n", body), false, &kind)), 403);
    CHECK_EQ_U64(t, fx_status(serve_text(fx_post("", body), false, &kind)), 200);
}

static void t_the_http_rules_of_the_route_apply(ctest_t *t) {
    app_serve_t kind;
    core_str_t r;
    CHECK(t, open_with_events());
    r = serve_text("GET /mcp HTTP/1.1\r\nHost: localhost\r\n\r\n", false, &kind);
    CHECK_EQ_I64(t, kind, APP_ANSWER);
    CHECK_EQ_U64(t, fx_status(r), 405);
    CHECK(t, has(r, "\r\nAllow: POST\r\n"));
    r = serve_text("GET /.well-known/oauth-protected-resource HTTP/1.1\r\nHost: localhost\r\n\r\n", false, &kind);
    CHECK_EQ_U64(t, fx_status(r), 404);
    r = serve_text(fx_post("", "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}"), false, &kind);
    CHECK_EQ_U64(t, fx_status(r), 202);
    CHECK(t, has(r, "\r\nContent-Length: 0\r\n"));
}

static void t_serving_before_open_is_500(ctest_t *t) {
    app_serve_t kind;
    core_str_t r = serve_text("GET /mcp HTTP/1.1\r\nHost: localhost\r\n\r\n", false, &kind);
    CHECK_EQ_I64(t, kind, APP_REFUSE);
    CHECK_EQ_U64(t, fx_status(r), 500);
    CHECK_EQ_I64(t, app_serve(NULL, 0, false, fx_unsynced_wall(), &r), APP_REFUSE);
    CHECK_EQ_I64(t, app_serve(&g_app, 0, false, fx_unsynced_wall(), NULL), APP_REFUSE);
    CHECK(t, app_inbox(NULL) == NULL);
}

CTEST_SUITE("app_serve",
            {"a_request_before_any_import_returns_an_empty_list", t_a_request_before_any_import_returns_an_empty_list},
            {"a_complete_request_is_answered_and_closes_the_connection",
             t_a_complete_request_is_answered_and_closes_the_connection},
            {"now_utc_moves_a_past_event_out_of_the_result", t_now_utc_moves_a_past_event_out_of_the_result},
            {"tool_arguments_reach_the_tool", t_tool_arguments_reach_the_tool},
            {"an_incomplete_request_needs_more_bytes", t_an_incomplete_request_needs_more_bytes},
            {"a_request_cut_short_by_the_peer_is_400", t_a_request_cut_short_by_the_peer_is_400},
            {"a_broken_request_is_refused_with_its_parser_status",
             t_a_broken_request_is_refused_with_its_parser_status},
            {"a_request_that_fills_the_inbox_is_413", t_a_request_that_fills_the_inbox_is_413},
            {"a_chunked_request_is_served", t_a_chunked_request_is_served},
            {"the_server_is_simple_club_and_says_times_are_utc", t_the_server_is_simple_club_and_says_times_are_utc},
            {"an_unsynced_wall_clock_answers_503", t_an_unsynced_wall_clock_answers_503},
            {"the_origin_allow_list_given_at_open_is_enforced", t_the_origin_allow_list_given_at_open_is_enforced},
            {"the_http_rules_of_the_route_apply", t_the_http_rules_of_the_route_apply},
            {"serving_before_open_is_500", t_serving_before_open_is_500})

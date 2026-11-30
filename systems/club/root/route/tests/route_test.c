#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/httpsrv/httpsrv.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"
#include "systems/club/root/route/route.h"

enum { RAW_CAP = 8192, ARENA_CAP = 1 << 16, TEXT_CAP = 1024, BODY_CAP = 8192, OUT_CAP = 16384, JSON_CAP = 1 << 16 };

static const char k_modern_meta[] =
    "\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
    "\"io.modelcontextprotocol/clientCapabilities\":{}}";

static char g_raw[RAW_CAP];
static httpsrv_req_t g_req;
static _Alignas(64) unsigned char g_arena_mem[ARENA_CAP];
static core_arena_t g_arena;
static char g_text[TEXT_CAP];
static char g_body[BODY_CAP];
static char g_out_mem[OUT_CAP];
static core_buf_t g_out;
static _Alignas(64) unsigned char g_json_mem[JSON_CAP];
static core_arena_t g_json_arena;
static const core_str_t g_allowed[] = {{"https://client.example", 22}, {"https://other.example", 21}};
static route_origins_t g_origins = {g_allowed, 2};
static size_t g_body_cap = BODY_CAP;

static bool invented_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    (void)ctx;
    (void)args;
    *is_error = false;
    core_buf_put_str(text, core_str_from_cstr("invented text"));
    return !core_buf_overflow(text);
}

static const mcp_tool_t g_tools[] = {{{"invented_tool", 13},
                                      {"Invented tool", 13},
                                      {"Answers with a fixed invented text.", 35},
                                      {"{\"type\":\"object\"}", 17},
                                      invented_tool,
                                      MCP_TOOL_READ_ONLY}};
static const mcp_toolset_t g_toolsets[] = {{g_tools, 1, NULL}};
static const mcp_server_t g_server = {{"invented-server", 15}, {"9.9.9", 5}, {"Invented.", 9}, g_toolsets, 1, NULL,
                                      NULL, NULL, 0};

static route_reply_t route_raw(const char *raw) {
    size_t len = strlen(raw), consumed = 0;
    route_work_t work = {&g_arena, g_text, sizeof g_text, g_body, g_body_cap};
    memcpy(g_raw, raw, len);
    if (!core_arena_init(&g_arena, g_arena_mem, sizeof g_arena_mem) ||
        httpsrv_parse(g_raw, len, 65536, &g_req, &consumed) != HTTPSRV_DONE) {
        return route_bare(599);
    }
    return route_request(&g_req, &g_origins, &g_server, &work);
}

static const char *post_text(const char *target, const char *headers, const char *body) {
    static char text[RAW_CAP];
    core_buf_t b;
    if (!core_buf_init(&b, text, sizeof text)) {
        return "";
    }
    core_buf_put_str(&b, core_str_from_cstr("POST "));
    core_buf_put_str(&b, core_str_from_cstr(target));
    core_buf_put_str(&b, core_str_from_cstr(" HTTP/1.1\r\nHost: localhost\r\nContent-Type: application/json\r\n"));
    core_buf_put_str(&b, core_str_from_cstr(headers));
    core_buf_put_str(&b, core_str_from_cstr("Content-Length: "));
    core_buf_put_u64(&b, strlen(body));
    core_buf_put_str(&b, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(&b, core_str_from_cstr(body));
    return core_buf_overflow(&b) ? "" : core_buf_cstr(&b);
}

static route_reply_t post(const char *headers, const char *body) {
    return route_raw(post_text("/mcp", headers, body));
}

static const char *joined(const char *a, const char *b, const char *c) {
    static char text[RAW_CAP];
    core_buf_t buf;
    if (!core_buf_init(&buf, text, sizeof text)) {
        return "";
    }
    core_buf_put_str(&buf, core_str_from_cstr(a));
    core_buf_put_str(&buf, core_str_from_cstr(b));
    core_buf_put_str(&buf, core_str_from_cstr(c));
    return core_buf_overflow(&buf) ? "" : core_buf_cstr(&buf);
}

static const json_value_t *parsed(core_str_t body) {
    const json_value_t *root = NULL;
    if (!core_arena_init(&g_json_arena, g_json_mem, sizeof g_json_mem) ||
        json_parse(&g_json_arena, body, NULL, &root, NULL) != JSON_OK) {
        return NULL;
    }
    return root;
}

static const json_value_t *at(const json_value_t *v, const char *key) {
    return json_obj_get(v, core_str_from_cstr(key));
}

static bool str_is(const json_value_t *v, const char *want) {
    core_str_t s;
    return json_get_str(v, &s) && core_str_eq(s, core_str_from_cstr(want));
}

static int64_t error_code(const route_reply_t *r) {
    int64_t code = 0;
    return json_get_i64(at(at(parsed(r->body), "error"), "code"), &code) ? code : 0;
}

static bool is_bare(const route_reply_t *r, uint16_t status) {
    return r->status == status && r->n_hdr == 0 && r->body.len == 0;
}

static bool allows_post_only(const route_reply_t *r) {
    return r->status == 405 && r->n_hdr == 1 && core_str_eq(r->hdr[0].name, core_str_from_cstr("Allow")) &&
           core_str_eq(r->hdr[0].value, core_str_from_cstr("POST")) && r->body.len == 0;
}

static const char k_legacy_call[] =
    "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"invented_tool\",\"arguments\":{}}}";

static void t_post_mcp_goes_to_mcp_handle(ctest_t *t) {
    route_reply_t r = post("", k_legacy_call);
    const json_value_t *content = at(at(parsed(r.body), "result"), "content");
    CHECK_EQ_U64(t, r.status, 200);
    CHECK(t, str_is(at(json_at(content, 0), "text"), "invented text"));
}

static void t_post_mcp_with_a_query_string_goes_to_mcp_handle(ctest_t *t) {
    route_reply_t r = route_raw(post_text("/mcp?invented=1", "", k_legacy_call));
    CHECK_EQ_U64(t, r.status, 200);
    CHECK(t, r.body.len > 0);
}

static const char *modern(const char *method, const char *params) {
    static char text[RAW_CAP];
    core_buf_t b;
    if (!core_buf_init(&b, text, sizeof text)) {
        return "";
    }
    core_buf_put_str(&b, core_str_from_cstr("{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\""));
    core_buf_put_str(&b, core_str_from_cstr(method));
    core_buf_put_str(&b, core_str_from_cstr("\",\"params\":{"));
    core_buf_put_str(&b, core_str_from_cstr(params));
    core_buf_put_str(&b, core_str_from_cstr(k_modern_meta));
    core_buf_put_str(&b, core_str_from_cstr("}}"));
    return core_buf_overflow(&b) ? "" : core_buf_cstr(&b);
}

static void t_post_mcp_passes_the_protocol_version_and_method_headers(ctest_t *t) {
    route_reply_t ok = post("MCP-Protocol-Version: 2026-07-28\r\nMcp-Method: tools/list\r\n", modern("tools/list", ""));
    CHECK_EQ_U64(t, ok.status, 200);
    CHECK(t, str_is(at(at(parsed(ok.body), "result"), "resultType"), "complete"));
    route_reply_t bad = post("MCP-Protocol-Version: 2026-07-28\r\nMcp-Method: tools/call\r\n", modern("tools/list", ""));
    CHECK_EQ_U64(t, bad.status, 400);
    CHECK_EQ_I64(t, error_code(&bad), -32020);
    route_reply_t old = post("MCP-Protocol-Version: 1999-01-01\r\n", "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\"}");
    CHECK_EQ_U64(t, old.status, 400);
    CHECK_EQ_I64(t, error_code(&old), -32022);
}

static void t_post_mcp_passes_the_mcp_name_header(ctest_t *t) {
    const char *body = modern("tools/call", "\"name\":\"invented_tool\",\"arguments\":{},");
    const char *head = "MCP-Protocol-Version: 2026-07-28\r\nMcp-Method: tools/call\r\nMcp-Name: ";
    route_reply_t ok = post(joined(head, "invented_tool", "\r\n"), body);
    CHECK_EQ_U64(t, ok.status, 200);
    route_reply_t bad = post(joined(head, "another_tool", "\r\n"), body);
    CHECK_EQ_U64(t, bad.status, 400);
    CHECK_EQ_I64(t, error_code(&bad), -32020);
}

static void t_get_on_mcp_is_405_with_allow_post(ctest_t *t) {
    route_reply_t r = route_raw("GET /mcp HTTP/1.1\r\nHost: localhost\r\nAccept: text/event-stream\r\n\r\n");
    CHECK(t, allows_post_only(&r));
}

static void t_delete_on_mcp_is_405_with_allow_post(ctest_t *t) {
    route_reply_t r = route_raw("DELETE /mcp HTTP/1.1\r\nHost: localhost\r\nMcp-Session-Id: invented\r\n\r\n");
    CHECK(t, allows_post_only(&r));
}

static void t_any_other_method_on_mcp_is_405(ctest_t *t) {
    static const char *const methods[] = {"PUT", "OPTIONS", "HEAD", "PATCH", "TRACE"};
    for (size_t i = 0; i < sizeof methods / sizeof methods[0]; i++) {
        route_reply_t r = route_raw(joined(methods[i], " /mcp HTTP/1.1\r\nHost: localhost\r\n", "\r\n"));
        CHECK(t, allows_post_only(&r));
    }
}

static void t_every_other_path_is_404(ctest_t *t) {
    static const char *const paths[] = {"/",
                                        "/mcp/",
                                        "/mcpx",
                                        "/MCP",
                                        "/.well-known/oauth-protected-resource",
                                        "/.well-known/oauth-authorization-server",
                                        "/.well-known/openid-configuration",
                                        "/.well-known/oauth-protected-resource/mcp",
                                        "/mcp/.well-known/openid-configuration",
                                        "/register"};
    for (size_t i = 0; i < sizeof paths / sizeof paths[0]; i++) {
        route_reply_t g = route_raw(joined("GET ", paths[i], " HTTP/1.1\r\nHost: localhost\r\n\r\n"));
        route_reply_t p = route_raw(post_text(paths[i], "", k_legacy_call));
        CHECK(t, is_bare(&g, 404));
        CHECK(t, is_bare(&p, 404));
    }
}

static void t_a_present_origin_not_in_the_allow_list_is_403(ctest_t *t) {
    route_reply_t r = post("Origin: https://attacker.example\r\n", k_legacy_call);
    route_reply_t empty = post("Origin: \r\n", k_legacy_call);
    route_reply_t prefix = post("Origin: https://client.example.evil\r\n", k_legacy_call);
    route_reply_t get = route_raw("GET /mcp HTTP/1.1\r\nHost: localhost\r\nOrigin: null\r\n\r\n");
    CHECK(t, is_bare(&r, 403));
    CHECK(t, is_bare(&empty, 403));
    CHECK(t, is_bare(&prefix, 403));
    CHECK(t, is_bare(&get, 403));
}

static void t_an_origin_in_the_allow_list_is_allowed(ctest_t *t) {
    route_reply_t a = post("Origin: https://client.example\r\n", k_legacy_call);
    route_reply_t b = post("Origin: https://other.example\r\n", k_legacy_call);
    CHECK_EQ_U64(t, a.status, 200);
    CHECK_EQ_U64(t, b.status, 200);
}

static void t_an_absent_origin_is_allowed(ctest_t *t) {
    route_origins_t saved = g_origins;
    g_origins = (route_origins_t){NULL, 0};
    route_reply_t none = post("", k_legacy_call);
    route_reply_t foreign = post("Origin: https://client.example\r\n", k_legacy_call);
    g_origins = saved;
    CHECK_EQ_U64(t, none.status, 200);
    CHECK(t, is_bare(&foreign, 403));
}

static void t_a_body_gets_content_type_application_json(ctest_t *t) {
    route_reply_t r = post("", k_legacy_call);
    CHECK_EQ_U64(t, r.n_hdr, 1);
    CHECK(t, core_str_eq(r.hdr[0].name, core_str_from_cstr("Content-Type")));
    CHECK(t, core_str_eq(r.hdr[0].value, core_str_from_cstr("application/json")));
    CHECK(t, parsed(r.body) != NULL);
}

static void t_a_202_has_no_body(ctest_t *t) {
    route_reply_t r = post("", "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}");
    CHECK(t, is_bare(&r, 202));
}

static void t_parser_errors_map_through_httpsrv_status_of(ctest_t *t) {
    static const httpsrv_rc_t rcs[] = {HTTPSRV_BAD_REQUEST, HTTPSRV_LENGTH_REQUIRED, HTTPSRV_BODY_TOO_LARGE,
                                       HTTPSRV_HEAD_TOO_LARGE, HTTPSRV_NOT_IMPLEMENTED, HTTPSRV_VERSION};
    static const uint16_t want[] = {400, 411, 413, 431, 501, 505};
    for (size_t i = 0; i < sizeof rcs / sizeof rcs[0]; i++) {
        route_reply_t r = route_parse_error(rcs[i]);
        CHECK(t, is_bare(&r, want[i]));
    }
    route_reply_t more = route_parse_error(HTTPSRV_NEED_MORE);
    route_reply_t done = route_parse_error(HTTPSRV_DONE);
    CHECK(t, is_bare(&more, 500));
    CHECK(t, is_bare(&done, 500));
}

static void t_a_body_buffer_too_small_is_500_without_body(ctest_t *t) {
    g_body_cap = 16;
    route_reply_t r = post("", k_legacy_call);
    g_body_cap = BODY_CAP;
    CHECK(t, is_bare(&r, 500));
}

static void t_missing_arguments_are_500(ctest_t *t) {
    route_work_t work = {&g_arena, g_text, sizeof g_text, g_body, sizeof g_body};
    route_origins_t broken = {NULL, 1};
    route_reply_t a = route_request(NULL, &g_origins, &g_server, &work);
    route_reply_t b = route_request(&g_req, NULL, &g_server, &work);
    route_reply_t c = route_request(&g_req, &g_origins, NULL, &work);
    route_reply_t d = route_request(&g_req, &g_origins, &g_server, NULL);
    route_reply_t e = route_request(&g_req, &broken, &g_server, &work);
    CHECK(t, is_bare(&a, 500) && is_bare(&b, 500) && is_bare(&c, 500) && is_bare(&d, 500) && is_bare(&e, 500));
    CHECK(t, !route_write(NULL, &g_out));
}

static core_str_t written(const route_reply_t *r) {
    if (!core_buf_init(&g_out, g_out_mem, sizeof g_out_mem) || !route_write(r, &g_out)) {
        return (core_str_t){NULL, 0};
    }
    return core_buf_str(&g_out);
}

static void t_a_written_reply_closes_the_connection(ctest_t *t) {
    route_reply_t r = route_raw("GET /mcp HTTP/1.1\r\nHost: localhost\r\n\r\n");
    route_reply_t n = route_bare(404);
    CHECK(t, core_str_eq(written(&r), core_str_from_cstr("HTTP/1.1 405 Method Not Allowed\r\nAllow: POST\r\n"
                                                             "Content-Length: 0\r\nConnection: close\r\n\r\n")));
    CHECK(t, core_str_eq(written(&n),
                         core_str_from_cstr("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n")));
}

static void t_a_written_json_reply_carries_its_body_and_content_type(ctest_t *t) {
    route_reply_t r = post("", "{\"jsonrpc\":\"2.0\",\"id\":\"p\",\"method\":\"ping\"}");
    const char *want = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 38\r\n"
                       "Connection: close\r\n\r\n{\"jsonrpc\":\"2.0\",\"id\":\"p\",\"result\":{}}";
    CHECK(t, core_str_eq(written(&r), core_str_from_cstr(want)));
}

static void t_initialize_and_tools_list_round_trip(ctest_t *t) {
    route_reply_t init = post("", "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{"
                                  "\"protocolVersion\":\"2025-11-25\",\"capabilities\":{},"
                                  "\"clientInfo\":{\"name\":\"invented-client\",\"version\":\"1\"}}}");
    const json_value_t *r = at(parsed(init.body), "result");
    CHECK_EQ_U64(t, init.status, 200);
    CHECK(t, str_is(at(r, "protocolVersion"), "2025-11-25"));
    CHECK(t, str_is(at(at(r, "serverInfo"), "name"), "invented-server"));
    CHECK(t, str_is(at(r, "instructions"), "Invented."));
    route_reply_t list = post("MCP-Protocol-Version: 2025-11-25\r\n",
                              "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}");
    const json_value_t *tool = json_at(at(at(parsed(list.body), "result"), "tools"), 0);
    bool read_only = false;
    CHECK_EQ_U64(t, list.status, 200);
    CHECK(t, str_is(at(tool, "name"), "invented_tool"));
    CHECK(t, str_is(at(at(tool, "inputSchema"), "type"), "object"));
    CHECK(t, json_get_bool(at(at(tool, "annotations"), "readOnlyHint"), &read_only) && read_only);
}

CTEST_SUITE("route",
            {"post_mcp_goes_to_mcp_handle", t_post_mcp_goes_to_mcp_handle},
            {"post_mcp_with_a_query_string_goes_to_mcp_handle", t_post_mcp_with_a_query_string_goes_to_mcp_handle},
            {"post_mcp_passes_the_protocol_version_and_method_headers",
             t_post_mcp_passes_the_protocol_version_and_method_headers},
            {"post_mcp_passes_the_mcp_name_header", t_post_mcp_passes_the_mcp_name_header},
            {"get_on_mcp_is_405_with_allow_post", t_get_on_mcp_is_405_with_allow_post},
            {"delete_on_mcp_is_405_with_allow_post", t_delete_on_mcp_is_405_with_allow_post},
            {"any_other_method_on_mcp_is_405", t_any_other_method_on_mcp_is_405},
            {"every_other_path_is_404", t_every_other_path_is_404},
            {"a_present_origin_not_in_the_allow_list_is_403", t_a_present_origin_not_in_the_allow_list_is_403},
            {"an_origin_in_the_allow_list_is_allowed", t_an_origin_in_the_allow_list_is_allowed},
            {"an_absent_origin_is_allowed", t_an_absent_origin_is_allowed},
            {"a_body_gets_content_type_application_json", t_a_body_gets_content_type_application_json},
            {"a_202_has_no_body", t_a_202_has_no_body},
            {"parser_errors_map_through_httpsrv_status_of", t_parser_errors_map_through_httpsrv_status_of},
            {"a_body_buffer_too_small_is_500_without_body", t_a_body_buffer_too_small_is_500_without_body},
            {"missing_arguments_are_500", t_missing_arguments_are_500},
            {"a_written_reply_closes_the_connection", t_a_written_reply_closes_the_connection},
            {"a_written_json_reply_carries_its_body_and_content_type",
             t_a_written_json_reply_carries_its_body_and_content_type},
            {"initialize_and_tools_list_round_trip", t_initialize_and_tools_list_round_trip})

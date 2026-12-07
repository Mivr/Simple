#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"

const mcp_server_t *fx_server(void);
bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body);
uint16_t fx_status(void);
const json_value_t *fx_root(void);
const json_value_t *fx_at(const json_value_t *root, const char *path);
bool fx_str_is(const json_value_t *root, const char *path, const char *want);
bool fx_i64_is(const json_value_t *root, const char *path, int64_t want);
size_t fx_len(const json_value_t *root, const char *path);
bool fx_is_result(const json_value_t *root);
bool fx_is_error(const json_value_t *root, int64_t code);
const char *fx_join(const char *a, const char *b, const char *c);

static const char k_modern[] = "2026-07-28";
static const char k_meta[] = "\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
                             "\"io.modelcontextprotocol/clientCapabilities\":{}}";
static const char k_list[] = "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/list\",\"params\":{";
static const char k_call_echo[] = "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\","
                                  "\"params\":{\"name\":\"echo\","
                                  "\"arguments\":{},";
static const char k_call_cafe[] = "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":"
                                  "\"caf\xc3\xa9\",";

static void expect_rejection(ctest_t *t, int64_t code, int64_t id) {
    const json_value_t *root = fx_root();
    CHECK_EQ_I64(t, fx_status(), 400);
    CHECK(t, fx_is_error(root, code));
    CHECK(t, fx_i64_is(root, "id", id));
}

static void expect_header_mismatch(ctest_t *t, const char *version, const char *method, const char *name,
                                   const char *head) {
    CHECK(t, fx_post(fx_server(), version, method, name, fx_join(head, k_meta, "}}")));
    expect_rejection(t, -32020, head == k_list ? 4 : 3);
    CHECK_EQ_U64(t, fx_len(fx_root(), "error"), 2);
}

static void expect_served(ctest_t *t, const char *method, const char *name, const char *head) {
    CHECK(t, fx_post(fx_server(), k_modern, method, name, fx_join(head, k_meta, "}}")));
    CHECK_EQ_I64(t, fx_status(), 200);
    CHECK(t, fx_is_result(fx_root()));
}

static void t_missing_protocol_version_header_is_32020(ctest_t *t) {
    expect_header_mismatch(t, NULL, "tools/list", NULL, k_list);
    expect_header_mismatch(t, NULL, "tools/call", "echo", k_call_echo);
}

static void t_missing_mcp_method_header_is_32020(ctest_t *t) {
    expect_header_mismatch(t, k_modern, NULL, NULL, k_list);
    expect_header_mismatch(t, k_modern, NULL, "echo", k_call_echo);
}

static void t_mcp_method_header_differing_from_the_body_is_32020(ctest_t *t) {
    expect_header_mismatch(t, k_modern, "tools/call", "echo", k_list);
    expect_header_mismatch(t, k_modern, "TOOLS/LIST", NULL, k_list);
    expect_header_mismatch(t, k_modern, "", NULL, k_list);
    expect_header_mismatch(t, k_modern, "tools/list", "echo", k_call_echo);
}

static void t_missing_mcp_name_header_on_tools_call_is_32020(ctest_t *t) {
    expect_header_mismatch(t, k_modern, "tools/call", NULL, k_call_echo);
}

static void t_mcp_name_header_differing_from_the_body_is_32020(ctest_t *t) {
    expect_header_mismatch(t, k_modern, "tools/call", "not-the-tool-in-the-body", k_call_echo);
    expect_header_mismatch(t, k_modern, "tools/call", "Echo", k_call_echo);
    expect_header_mismatch(t, k_modern, "tools/call", "echo ", k_call_echo);
    expect_header_mismatch(t, k_modern, "tools/call", "", k_call_echo);
}

static void t_tools_call_without_a_name_in_the_body_differs_from_mcp_name(ctest_t *t) {
    static const char head[] = "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"arguments\":{},";
    expect_header_mismatch(t, k_modern, "tools/call", "echo", head);
}

static void t_base64_mcp_name_is_decoded_before_comparing(ctest_t *t) {
    expect_served(t, "tools/call", "=?base64?Y2Fmw6k=?=", k_call_cafe);
    expect_served(t, "tools/call", "=?base64?ZWNobw==?=", k_call_echo);
}

static void t_base64_mcp_name_with_plus_and_slash_matches_the_body(ctest_t *t) {
    static const char head[] = "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\","
                               "\"params\":{\"name\":\"ab>ab?\",\"arguments\":{},";
    CHECK(t, fx_post(fx_server(), k_modern, "tools/call", "=?base64?YWI+YWI/?=", fx_join(head, k_meta, "}}")));
    CHECK(t, fx_is_error(fx_root(), -32602));
    expect_header_mismatch(t, k_modern, "tools/call", "=?base64?YWI+YWI+?=", head);
}

static void t_non_ascii_name_sent_raw_in_the_header_still_matches(ctest_t *t) {
    expect_served(t, "tools/call", "caf\xc3\xa9", k_call_cafe);
}

static void t_base64_mcp_name_of_another_tool_is_32020(ctest_t *t) {
    expect_header_mismatch(t, k_modern, "tools/call", "=?base64?ZWNobw==?=", k_call_cafe);
    expect_header_mismatch(t, k_modern, "tools/call", "=?base64?Y2Fm?=", k_call_cafe);
    expect_header_mismatch(t, k_modern, "tools/call", "=?base64?Y2Fmw6kA?=", k_call_cafe);
}

static void t_malformed_base64_mcp_name_is_32020(ctest_t *t) {
    static const char *const names[] = {
        "=?base64?Y2Fmw6k?=",  "=?base64?Y2Fm!6k=?=", "=?base64?Y2Fmw6l=?=", "=?base64?ZWNobx==?=",
        "=?base64?ZW=obw==?=", "=?base64?=WNobw==?=", "=?base64?ZWNo?=bw==?=", "=?base64?ZWNobw==",
    };
    for (size_t k = 0; k < sizeof names / sizeof names[0]; k++) {
        expect_header_mismatch(t, k_modern, "tools/call", names[k], k_call_echo);
    }
}

static void t_mcp_name_is_not_required_outside_tools_call(ctest_t *t) {
    expect_served(t, "tools/list", NULL, k_list);
    expect_served(t, "tools/list", "anything", k_list);
}

static void t_protocol_header_differing_from_meta_version_is_32020(ctest_t *t) {
    expect_header_mismatch(t, "2025-11-25", "tools/list", NULL, k_list);
}

static void check_supported_list(ctest_t *t, const json_value_t *root) {
    CHECK_EQ_U64(t, fx_len(root, "error"), 3);
    CHECK_EQ_U64(t, fx_len(root, "error>data"), 1);
    CHECK_EQ_U64(t, fx_len(root, "error>data>supported"), 4);
    CHECK(t, fx_str_is(root, "error>data>supported>0", "2026-07-28"));
    CHECK(t, fx_str_is(root, "error>data>supported>1", "2025-11-25"));
    CHECK(t, fx_str_is(root, "error>data>supported>2", "2025-06-18"));
    CHECK(t, fx_str_is(root, "error>data>supported>3", "2025-03-26"));
}

static void t_unsupported_version_is_32022_listing_supported_versions(ctest_t *t) {
    static const char body[] = "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/list\",\"params\":{\"_meta\":{"
                               "\"io.modelcontextprotocol/protocolVersion\":\"2099-01-01\","
                               "\"io.modelcontextprotocol/clientCapabilities\":{}}}}";
    CHECK(t, fx_post(fx_server(), "2099-01-01", "tools/list", NULL, body));
    expect_rejection(t, -32022, 5);
    check_supported_list(t, fx_root());
}

static void t_unsupported_header_with_modern_meta_is_32022(ctest_t *t) {
    CHECK(t, fx_post(fx_server(), "2099-01-01", "tools/list", NULL, fx_join(k_list, k_meta, "}}")));
    expect_rejection(t, -32022, 4);
    check_supported_list(t, fx_root());
}

static void t_legacy_version_in_meta_is_32022(ctest_t *t) {
    static const char body[] = "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/list\",\"params\":{\"_meta\":{"
                               "\"io.modelcontextprotocol/protocolVersion\":\"2025-11-25\","
                               "\"io.modelcontextprotocol/clientCapabilities\":{}}}}";
    CHECK(t, fx_post(fx_server(), "2025-11-25", "tools/list", NULL, body));
    expect_rejection(t, -32022, 5);
    check_supported_list(t, fx_root());
}

static void expect_invalid_meta(ctest_t *t, const char *params) {
    CHECK(t, fx_post(fx_server(), k_modern, "tools/list", NULL,
                     fx_join("{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/list\",\"params\":", params, "}")));
    expect_rejection(t, -32602, 7);
    CHECK_EQ_U64(t, fx_len(fx_root(), "error"), 2);
}

static void t_missing_meta_is_32602(ctest_t *t) {
    expect_invalid_meta(t, "{}");
    expect_invalid_meta(t, "[]");
    expect_invalid_meta(t, "{\"_meta\":7}");
    CHECK(t, fx_post(fx_server(), k_modern, "tools/list", NULL,
                     "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/list\"}"));
    expect_rejection(t, -32602, 7);
}

static void t_meta_without_client_capabilities_is_32602(ctest_t *t) {
    expect_invalid_meta(t, "{\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\"}}");
    expect_invalid_meta(t, "{\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
                           "\"io.modelcontextprotocol/clientCapabilities\":true}}");
}

static void t_meta_without_protocol_version_is_32602(ctest_t *t) {
    expect_invalid_meta(t, "{\"_meta\":{\"io.modelcontextprotocol/clientCapabilities\":{}}}");
    expect_invalid_meta(t, "{\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":20260728,"
                           "\"io.modelcontextprotocol/clientCapabilities\":{}}}");
}

static void t_header_presence_is_checked_before_meta(ctest_t *t) {
    CHECK(t, fx_post(fx_server(), k_modern, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/list\"}"));
    expect_rejection(t, -32020, 7);
}

static void t_version_header_is_checked_before_the_routing_headers(ctest_t *t) {
    CHECK(t, fx_post(fx_server(), "2099-01-01", NULL, NULL, fx_join(k_list, k_meta, "}}")));
    expect_rejection(t, -32022, 4);
    CHECK(t, fx_post(fx_server(), NULL, NULL, NULL, fx_join(k_list, k_meta, "}}")));
    expect_rejection(t, -32020, 4);
}

static void t_meta_version_alone_selects_modern_rules(ctest_t *t) {
    static const char body[] = "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"ping\",\"params\":{\"_meta\":{"
                               "\"io.modelcontextprotocol/protocolVersion\":7}}}";
    CHECK(t, fx_post(fx_server(), NULL, NULL, NULL, body));
    expect_rejection(t, -32020, 3);
}

static void t_modern_header_alone_selects_modern_rules(ctest_t *t) {
    CHECK(t, fx_post(fx_server(), k_modern, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"ping\"}"));
    expect_rejection(t, -32020, 3);
    CHECK(t, fx_post(fx_server(), "", "ping", NULL, "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"ping\"}"));
    expect_rejection(t, -32022, 3);
}

CTEST_SUITE("mcp_headers", {"missing_protocol_version_header_is_32020", t_missing_protocol_version_header_is_32020},
            {"missing_mcp_method_header_is_32020", t_missing_mcp_method_header_is_32020},
            {"mcp_method_header_differing_from_the_body_is_32020",
             t_mcp_method_header_differing_from_the_body_is_32020},
            {"missing_mcp_name_header_on_tools_call_is_32020", t_missing_mcp_name_header_on_tools_call_is_32020},
            {"mcp_name_header_differing_from_the_body_is_32020", t_mcp_name_header_differing_from_the_body_is_32020},
            {"tools_call_without_a_name_in_the_body_differs_from_mcp_name",
             t_tools_call_without_a_name_in_the_body_differs_from_mcp_name},
            {"base64_mcp_name_is_decoded_before_comparing", t_base64_mcp_name_is_decoded_before_comparing},
            {"base64_mcp_name_with_plus_and_slash_matches_the_body", t_base64_mcp_name_with_plus_and_slash_matches_the_body},
            {"non_ascii_name_sent_raw_in_the_header_still_matches",
             t_non_ascii_name_sent_raw_in_the_header_still_matches},
            {"base64_mcp_name_of_another_tool_is_32020", t_base64_mcp_name_of_another_tool_is_32020},
            {"malformed_base64_mcp_name_is_32020", t_malformed_base64_mcp_name_is_32020},
            {"mcp_name_is_not_required_outside_tools_call", t_mcp_name_is_not_required_outside_tools_call},
            {"protocol_header_differing_from_meta_version_is_32020",
             t_protocol_header_differing_from_meta_version_is_32020},
            {"unsupported_version_is_32022_listing_supported_versions",
             t_unsupported_version_is_32022_listing_supported_versions},
            {"unsupported_header_with_modern_meta_is_32022", t_unsupported_header_with_modern_meta_is_32022},
            {"legacy_version_in_meta_is_32022", t_legacy_version_in_meta_is_32022},
            {"missing_meta_is_32602", t_missing_meta_is_32602},
            {"meta_without_client_capabilities_is_32602", t_meta_without_client_capabilities_is_32602},
            {"meta_without_protocol_version_is_32602", t_meta_without_protocol_version_is_32602},
            {"header_presence_is_checked_before_meta", t_header_presence_is_checked_before_meta},
            {"version_header_is_checked_before_the_routing_headers",
             t_version_header_is_checked_before_the_routing_headers},
            {"meta_version_alone_selects_modern_rules", t_meta_version_alone_selects_modern_rules},
            {"modern_header_alone_selects_modern_rules", t_modern_header_alone_selects_modern_rules})

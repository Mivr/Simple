#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/mcp/mcp.h"

core_str_t fx_s(const char *c);
const mcp_server_t *fx_server_with_flags(uint8_t flags);
bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body);
uint16_t fx_status(void);
bool fx_has_body(void);
core_str_t fx_body(void);
const char *fx_join(const char *a, const char *b, const char *c);

static const char k_list[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}";
static const char k_modern_list[] =
    "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{\"_meta\":{"
    "\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
    "\"io.modelcontextprotocol/clientCapabilities\":{}}}}";
static const char k_head[] =
    "{\"jsonrpc\":\"2.0\",\"id\":2,\"result\":{\"tools\":[{\"name\":\"only\",\"inputSchema\":{\"type\":\"object\"},"
    "\"annotations\":";
static const char k_legacy_tail[] = "}]}}";
static const char k_modern_tail[] = "}],\"resultType\":\"complete\",\"ttlMs\":300000,\"cacheScope\":\"public\"}}";

static const char k_read_only[] = "{\"readOnlyHint\":true}";
static const char k_plain_write[] = "{\"readOnlyHint\":false,\"destructiveHint\":false,\"idempotentHint\":false}";
static const char k_destructive[] = "{\"readOnlyHint\":false,\"destructiveHint\":true,\"idempotentHint\":false}";
static const char k_idempotent[] = "{\"readOnlyHint\":false,\"destructiveHint\":false,\"idempotentHint\":true}";
static const char k_both[] = "{\"readOnlyHint\":false,\"destructiveHint\":true,\"idempotentHint\":true}";

static void expect_listed_text(ctest_t *t, uint8_t flags, bool modern, const char *annotations) {
    const char *want = fx_join(k_head, annotations, modern ? k_modern_tail : k_legacy_tail);
    if (modern) {
        CHECK(t, fx_post(fx_server_with_flags(flags), "2026-07-28", "tools/list", NULL, k_modern_list));
    } else {
        CHECK(t, fx_post(fx_server_with_flags(flags), "2025-11-25", NULL, NULL, k_list));
    }
    CHECK_EQ_I64(t, fx_status(), 200);
    CHECK(t, core_str_eq(fx_body(), fx_s(want)));
}

static void expect_both_eras(ctest_t *t, uint8_t flags, const char *annotations) {
    expect_listed_text(t, flags, false, annotations);
    expect_listed_text(t, flags, true, annotations);
}

static void t_read_only_tool_is_only_marked_read_only(ctest_t *t) {
    expect_both_eras(t, MCP_TOOL_READ_ONLY, k_read_only);
}

static void t_write_tool_without_flags_states_all_three_hints_false(ctest_t *t) {
    expect_both_eras(t, 0, k_plain_write);
}

static void t_destructive_tool_states_destructive_true(ctest_t *t) {
    expect_both_eras(t, MCP_TOOL_DESTRUCTIVE, k_destructive);
}

static void t_idempotent_tool_states_idempotent_true_and_destructive_false(ctest_t *t) {
    expect_both_eras(t, MCP_TOOL_IDEMPOTENT, k_idempotent);
}

static void t_destructive_idempotent_tool_states_both_true(ctest_t *t) {
    expect_both_eras(t, MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT, k_both);
}

static void t_read_only_with_another_flag_or_an_unknown_bit_is_invalid(ctest_t *t) {
    static const uint8_t invalid[] = {3, 5, 7, 8, 9, 16, 128, 255};
    for (size_t k = 0; k < sizeof invalid; k++) {
        CHECK(t, !fx_post(fx_server_with_flags(invalid[k]), "2025-11-25", NULL, NULL, k_list));
        CHECK_EQ_I64(t, fx_status(), 500);
        CHECK(t, !fx_has_body());
        CHECK_EQ_U64(t, fx_body().len, 0);
    }
}

CTEST_SUITE("mcp_annotations", {"read_only_tool_is_only_marked_read_only", t_read_only_tool_is_only_marked_read_only},
            {"write_tool_without_flags_states_all_three_hints_false",
             t_write_tool_without_flags_states_all_three_hints_false},
            {"destructive_tool_states_destructive_true", t_destructive_tool_states_destructive_true},
            {"idempotent_tool_states_idempotent_true_and_destructive_false",
             t_idempotent_tool_states_idempotent_true_and_destructive_false},
            {"destructive_idempotent_tool_states_both_true", t_destructive_idempotent_tool_states_both_true},
            {"read_only_with_another_flag_or_an_unknown_bit_is_invalid",
             t_read_only_with_another_flag_or_an_unknown_bit_is_invalid})

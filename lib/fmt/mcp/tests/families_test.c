#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/fmt/mcp/tests/famfx.h"

bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body);
uint16_t fx_status(void);
const json_value_t *fx_root(void);
const json_value_t *fx_at(const json_value_t *root, const char *path);
bool fx_str_is(const json_value_t *root, const char *path, const char *want);
bool fx_bool_is(const json_value_t *root, const char *path, bool want);
bool fx_is_error(const json_value_t *root, int64_t code);
const char *fx_join(const char *a, const char *b, const char *c);

static const char k_list[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}";
static const char k_call_head[] = "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":";

static const char k_things_description[] =
    "Example things.\n"
    "Give action and that action's arguments; others are refused. Answers may name an action by its old tool name, "
    "shown in parentheses.\n"
    "- list (list_things): Lists things. Arguments: offset, kind.\n"
    "- add (add_thing): Adds a thing. Arguments: name (required), kind, count.\n"
    "- drop (drop_thing): Drops a thing. Arguments: offset, name (required).";

static const char k_pings_description[] =
    "Example pings.\n"
    "Give action and that action's arguments; others are refused. Answers may name an action by its old tool name, "
    "shown in parentheses.\n"
    "- ping (ping_thing): Pings. No arguments.";

static const char k_things_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"action\":{\"type\":\"string\",\"enum\":[\"list\",\"add\",\"drop\"],"
    "\"description\":\"What to do: one of the actions in the tool description.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":512,"
    "\"description\":\"list: Things to skip; drop: Changes to skip.\"},"
    "\"kind\":{\"type\":\"string\",\"enum\":[\"a\",\"b\",\"c\"],\"description\":\"list, add: Only this kind.\"},"
    "\"name\":{\"type\":\"string\",\"description\":\"add, drop: The new name.\"},"
    "\"count\":{\"type\":\"integer\",\"minimum\":1,\"default\":1,\"description\":\"add.\"}},"
    "\"required\":[\"action\"],\"additionalProperties\":false}";

static char g_written[4096];

static const char *written(const json_value_t *value) {
    core_buf_t buffer;
    if (!core_buf_init(&buffer, g_written, sizeof g_written) || !json_write(&buffer, value)) {
        return "";
    }
    return core_buf_cstr(&buffer);
}

static const json_value_t *listed(ctest_t *t, size_t index) {
    CHECK(t, fx_post(famfx_server(FAMFX_FINE), "2025-11-25", NULL, NULL, k_list));
    CHECK_EQ_I64(t, fx_status(), 200);
    return json_at(fx_at(fx_root(), "result>tools"), index);
}

static void t_tools_list_lists_the_families_and_no_plain_tool(ctest_t *t) {
    const json_value_t *tools;
    CHECK(t, fx_post(famfx_server(FAMFX_FINE), "2025-11-25", NULL, NULL, k_list));
    tools = fx_at(fx_root(), "result>tools");
    CHECK_EQ_U64(t, json_len(tools), 3);
    CHECK(t, fx_str_is(json_at(tools, 0), "name", "things"));
    CHECK(t, fx_str_is(json_at(tools, 0), "title", "Things"));
    CHECK(t, fx_str_is(json_at(tools, 1), "name", "pings"));
    CHECK(t, fx_at(json_at(tools, 1), "title") == NULL);
    CHECK(t, fx_str_is(json_at(tools, 2), "name", "reads"));
}

static void t_the_description_is_the_summary_then_one_line_per_action(ctest_t *t) {
    CHECK(t, fx_str_is(listed(t, 0), "description", k_things_description));
    CHECK(t, fx_str_is(listed(t, 1), "description", k_pings_description));
}

static void t_the_schema_merges_the_properties_of_the_actions(ctest_t *t) {
    const char *got = written(fx_at(listed(t, 0), "inputSchema"));
    CHECK_EQ_MEM(t, got, strlen(got), k_things_schema, strlen(k_things_schema));
}

static void t_a_family_carries_the_union_of_its_flags(ctest_t *t) {
    CHECK(t, fx_bool_is(listed(t, 0), "annotations>readOnlyHint", false));
    CHECK(t, fx_bool_is(listed(t, 0), "annotations>destructiveHint", true));
    CHECK(t, fx_bool_is(listed(t, 0), "annotations>idempotentHint", false));
    CHECK(t, fx_bool_is(listed(t, 1), "annotations>readOnlyHint", false));
    CHECK(t, fx_bool_is(listed(t, 1), "annotations>destructiveHint", false));
    CHECK(t, fx_bool_is(listed(t, 1), "annotations>idempotentHint", true));
    CHECK(t, fx_bool_is(listed(t, 2), "annotations>readOnlyHint", true));
    CHECK(t, fx_at(listed(t, 2), "annotations>destructiveHint") == NULL);
}

static void expect_list_fails(ctest_t *t, famfx_variant_t variant) {
    CHECK(t, fx_post(famfx_server(variant), "2025-11-25", NULL, NULL, k_list));
    CHECK_EQ_I64(t, fx_status(), 500);
    CHECK(t, fx_is_error(fx_root(), -32603));
}

static void t_a_property_whose_uses_differ_in_type_fails_the_list(ctest_t *t) {
    expect_list_fails(t, FAMFX_INCOMPATIBLE_TYPE);
}

static void t_a_property_whose_uses_differ_in_another_keyword_fails_the_list(ctest_t *t) {
    expect_list_fails(t, FAMFX_INCOMPATIBLE_ITEMS);
}

static void t_an_incompatible_family_still_answers_calls(ctest_t *t) {
    const char *body = fx_join(k_call_head, "{\"name\":\"things\",\"arguments\":{\"action\":\"add\"}}", "}");
    CHECK(t, fx_post(famfx_server(FAMFX_INCOMPATIBLE_TYPE), "2025-11-25", NULL, NULL, body));
    CHECK_EQ_I64(t, fx_status(), 200);
    CHECK(t, fx_str_is(fx_root(), "result>content>0>text", "first:{}"));
}

static void expect_server_refused(ctest_t *t, famfx_variant_t variant) {
    CHECK(t, !fx_post(famfx_server(variant), "2025-11-25", NULL, NULL, k_list));
    CHECK_EQ_I64(t, fx_status(), 500);
}

static void t_every_broken_family_table_is_refused(ctest_t *t) {
    static const famfx_variant_t broken[] = {
        FAMFX_NULL_FAMILIES,     FAMFX_NO_ACTIONS, FAMFX_NULL_ACTIONS, FAMFX_EMPTY_FAMILY_NAME,
        FAMFX_EMPTY_ACTION_NAME, FAMFX_EMPTY_ACTION_TOOL, FAMFX_NULL_SUMMARY, FAMFX_TWIN_FAMILIES,
        FAMFX_TWIN_ACTIONS,      FAMFX_UNKNOWN_TOOL, FAMFX_TOOL_IN_NO_ACTION, FAMFX_TOOL_IN_TWO_ACTIONS};
    for (size_t index = 0; index < sizeof broken / sizeof broken[0]; index++) {
        expect_server_refused(t, broken[index]);
    }
}

CTEST_SUITE("mcp_families",
            {"tools_list_lists_the_families_and_no_plain_tool", t_tools_list_lists_the_families_and_no_plain_tool},
            {"the_description_is_the_summary_then_one_line_per_action",
             t_the_description_is_the_summary_then_one_line_per_action},
            {"the_schema_merges_the_properties_of_the_actions", t_the_schema_merges_the_properties_of_the_actions},
            {"a_family_carries_the_union_of_its_flags", t_a_family_carries_the_union_of_its_flags},
            {"a_property_whose_uses_differ_in_type_fails_the_list",
             t_a_property_whose_uses_differ_in_type_fails_the_list},
            {"a_property_whose_uses_differ_in_another_keyword_fails_the_list",
             t_a_property_whose_uses_differ_in_another_keyword_fails_the_list},
            {"an_incompatible_family_still_answers_calls", t_an_incompatible_family_still_answers_calls},
            {"every_broken_family_table_is_refused", t_every_broken_family_table_is_refused})

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"
#include "systems/club/reservations/resvtool/tests/rvtfx.h"

enum { TOOLS = 6, ARENA_BYTES = 262144, BODY_BYTES = 131072, PHRASE_BYTES = 256 };

static char g_arena_bytes[ARENA_BYTES];
static char g_body_bytes[BODY_BYTES];
static char g_text_bytes[RVTFX_TEXT_CAP];
static char g_phrase_bytes[PHRASE_BYTES];

static const char *const k_names[TOOLS] = {"list_reservations",  "get_reservation",       "update_reservation",
                                           "cancel_reservation", "reinstate_reservation", "book_reservation"};
static const char *const k_titles[TOOLS] = {"List table reservations",    "Show a table reservation",
                                            "Change a table reservation", "Cancel a table reservation",
                                            "Reinstate a table reservation", "Book a table"};
static const uint8_t k_flags[TOOLS] = {MCP_TOOL_READ_ONLY, MCP_TOOL_READ_ONLY, 0, MCP_TOOL_DESTRUCTIVE, 0, 0};

static bool same(core_str_t got, const char *want) {
    return core_str_eq(got, core_str_from_cstr(want));
}

static bool says(core_str_t text, const char *before, uint64_t number, const char *after) {
    core_buf_t phrase;
    core_buf_init(&phrase, g_phrase_bytes, sizeof g_phrase_bytes);
    core_buf_put_str(&phrase, core_str_from_cstr(before));
    core_buf_put_u64(&phrase, number);
    core_buf_put_str(&phrase, core_str_from_cstr(after));
    return core_str_find(text, core_buf_str(&phrase)) != CORE_NPOS;
}

static bool has_nul(core_str_t text) {
    return memchr(text.ptr, '\0', text.len) != NULL;
}

static void t_the_toolset_names_six_tools_in_a_fixed_order(ctest_t *test) {
    size_t at;
    CHECK(test, same(core_str_from_cstr(resvtool_toolset.name), "reservations"));
    CHECK_EQ_U64(test, resvtool_toolset.n_tools, TOOLS);
    CHECK_EQ_U64(test, resvtool_toolset.ctx_bytes, sizeof(resvtool_ctx_t));
    for (at = 0; at < TOOLS; at++) {
        const mcp_tool_t *tool = &resvtool_toolset.tools[at];
        CHECK(test, same(tool->name, k_names[at]));
        CHECK(test, same(tool->title, k_titles[at]));
        CHECK_EQ_U64(test, tool->flags, k_flags[at]);
        CHECK(test, tool->call != NULL);
    }
}

static void t_descriptions_and_schemas_are_clean_text_and_valid_json(ctest_t *test) {
    size_t at;
    for (at = 0; at < TOOLS; at++) {
        const mcp_tool_t *tool = &resvtool_toolset.tools[at];
        const json_value_t *schema = NULL;
        core_arena_t arena;
        bool closed = true;
        core_arena_init(&arena, g_arena_bytes, sizeof g_arena_bytes);
        CHECK(test, tool->description.len > 100 && !has_nul(tool->description) && !has_nul(tool->input_schema));
        CHECK(test, json_parse(&arena, tool->input_schema, NULL, &schema, NULL) == JSON_OK);
        CHECK(test, json_get_bool(json_obj_get(schema, core_str_from_cstr("additionalProperties")), &closed) &&
                        !closed);
    }
}

static void t_limits_in_the_texts_come_from_the_constants(ctest_t *test) {
    core_str_t list = rvtfx_tool("list_reservations")->description;
    core_str_t get = rvtfx_tool("get_reservation")->description;
    core_str_t update = rvtfx_tool("update_reservation")->description;
    core_str_t cancel = rvtfx_tool("cancel_reservation")->input_schema;
    core_str_t book = rvtfx_tool("book_reservation")->description;
    core_str_t book_schema = rvtfx_tool("book_reservation")->input_schema;
    CHECK(test, says(list, "Shows at most ", RESVTOOL_LIST_CAP, " reservations of one event per call"));
    CHECK(test, says(get, "(the newest ", RESVTOOL_HISTORY_CAP, ")"));
    CHECK(test, says(update, "party_size (", RESV_PARTY_MIN, " to "));
    CHECK(test, says(update, " to ", RESV_PARTY_MAX, "), arrival"));
    CHECK(test, says(update, "an id of 1 to ", RESV_TABLE_BYTES, " bytes"));
    CHECK(test, says(update, "notes (at most ", RESV_NOTES_MAX, " bytes"));
    CHECK(test, says(cancel, "1 to ", RESV_CANCEL_REASON_MAX, " bytes."));
    CHECK(test, says(book, "guest_name (1 to ", RESV_NAME_MAX, " bytes)"));
    CHECK(test, says(book, "phone (at most ", RESV_PHONE_MAX, " bytes)"));
    CHECK(test, says(book, "email (at most ", RESV_EMAIL_MAX, " bytes)"));
    CHECK(test, says(book_schema, "\"minimum\":", RESV_PARTY_MIN, ",\"maximum\":"));
    CHECK(test, says(book_schema, "\"maximum\":", RESV_PARTY_MAX, "},"));
    CHECK(test, core_str_find(update, core_str_from_cstr("UTC")) == CORE_NPOS);
}

static bool list_through_mcp(mcp_out_t *out, core_buf_t *body) {
    static const char request[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\",\"params\":{}}";
    mcp_toolset_t toolset = {resvtool_toolset.tools, resvtool_toolset.n_tools, NULL};
    mcp_server_t server;
    mcp_in_t in;
    core_arena_t arena;
    core_buf_t text;
    memset(&server, 0, sizeof server);
    memset(&in, 0, sizeof in);
    server.name = core_str_from_cstr("club");
    server.version = core_str_from_cstr("1");
    server.toolsets = &toolset;
    server.n_toolsets = 1;
    in.protocol_version = core_str_from_cstr("2025-11-25");
    in.body = core_str_from_cstr(request);
    core_arena_init(&arena, g_arena_bytes, sizeof g_arena_bytes);
    core_buf_init(&text, g_text_bytes, sizeof g_text_bytes);
    core_buf_init(body, g_body_bytes, sizeof g_body_bytes);
    return mcp_handle(&server, &in, &arena, &text, body, out);
}

static void t_the_mcp_layer_lists_the_tools_with_their_annotations(ctest_t *test) {
    mcp_out_t out;
    core_buf_t body;
    CHECK(test, list_through_mcp(&out, &body));
    CHECK_EQ_U64(test, out.status, 200);
    CHECK(test, core_str_find(core_buf_str(&body), core_str_from_cstr("\"name\":\"book_reservation\"")) != CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&body), core_str_from_cstr("\"readOnlyHint\":true")) != CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&body), core_str_from_cstr("\"destructiveHint\":true")) != CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&body), core_str_from_cstr("\"idempotentHint\":true")) == CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&body), core_str_from_cstr("-32603")) == CORE_NPOS);
}

CTEST_SUITE("resvtool_table",
            {"the_toolset_names_six_tools_in_a_fixed_order", t_the_toolset_names_six_tools_in_a_fixed_order},
            {"descriptions_and_schemas_are_clean_text_and_valid_json",
             t_descriptions_and_schemas_are_clean_text_and_valid_json},
            {"limits_in_the_texts_come_from_the_constants", t_limits_in_the_texts_come_from_the_constants},
            {"the_mcp_layer_lists_the_tools_with_their_annotations",
             t_the_mcp_layer_lists_the_tools_with_their_annotations})

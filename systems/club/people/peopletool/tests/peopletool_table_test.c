#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/peopletool/tests/ptfx.h"

enum { ARENA_BYTES = 262144, BODY_BYTES = 65536 };

static char g_arena_mem[ARENA_BYTES];
static char g_body_mem[BODY_BYTES];
static char g_text_mem[PTFX_TEXT_CAP];

static bool str_is(core_str_t s, const char *expected) {
    return core_str_eq(s, core_str_from_cstr(expected));
}

static bool contains(core_str_t s, const char *needle) {
    return core_str_find(s, core_str_from_cstr(needle)) != CORE_NPOS;
}

static void t_the_toolset_holds_four_tools_in_order(ctest_t *t) {
    CHECK_EQ_STR(t, peopletool_toolset.name, "people");
    CHECK_EQ_U64(t, peopletool_toolset.n_tools, 4);
    CHECK_EQ_U64(t, peopletool_toolset.ctx_bytes, sizeof(peopletool_ctx_t));
    CHECK(t, str_is(ptfx_tool(PTFX_LIST)->name, "list_people"));
    CHECK(t, str_is(ptfx_tool(PTFX_ADD)->name, "add_person"));
    CHECK(t, str_is(ptfx_tool(PTFX_UPDATE)->name, "update_person"));
    CHECK(t, str_is(ptfx_tool(PTFX_REMOVE)->name, "remove_person"));
}

static void t_titles_name_what_each_tool_does(ctest_t *t) {
    CHECK(t, str_is(ptfx_tool(PTFX_LIST)->title, "List people"));
    CHECK(t, str_is(ptfx_tool(PTFX_ADD)->title, "Add a person"));
    CHECK(t, str_is(ptfx_tool(PTFX_UPDATE)->title, "Update a person"));
    CHECK(t, str_is(ptfx_tool(PTFX_REMOVE)->title, "Remove a person"));
}

static void t_flags_say_read_only_destructive_and_idempotent(ctest_t *t) {
    CHECK_EQ_U64(t, ptfx_tool(PTFX_LIST)->flags, MCP_TOOL_READ_ONLY);
    CHECK_EQ_U64(t, ptfx_tool(PTFX_ADD)->flags, 0);
    CHECK_EQ_U64(t, ptfx_tool(PTFX_UPDATE)->flags, MCP_TOOL_IDEMPOTENT);
    CHECK_EQ_U64(t, ptfx_tool(PTFX_REMOVE)->flags, MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT);
}

static void t_schemas_are_the_contract(ctest_t *t) {
    CHECK(t, str_is(ptfx_tool(PTFX_LIST)->input_schema,
                    "{\"type\":\"object\",\"properties\":{\"include_removed\":{\"type\":\"boolean\",\"default\":false,"
                    "\"description\":\"Also list removed people.\"}},\"additionalProperties\":false}"));
    CHECK(t, str_is(ptfx_tool(PTFX_ADD)->input_schema,
                    "{\"type\":\"object\",\"properties\":{\"name\":{\"type\":\"string\",\"description\":\"Display "
                    "name, for example Ana Example.\"},\"email\":{\"type\":\"string\",\"description\":\"Sign-in "
                    "email address; leave out when the person does not sign in.\"}},\"required\":[\"name\"],"
                    "\"additionalProperties\":false}"));
    CHECK(t, str_is(ptfx_tool(PTFX_UPDATE)->input_schema,
                    "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1,"
                    "\"description\":\"The person's id.\"},\"name\":{\"type\":\"string\",\"description\":\"New "
                    "display name.\"},\"email\":{\"type\":\"string\",\"description\":\"New sign-in email; an empty "
                    "string clears it.\"}},\"required\":[\"person\"],\"additionalProperties\":false}"));
    CHECK(t, str_is(ptfx_tool(PTFX_REMOVE)->input_schema,
                    "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1,"
                    "\"description\":\"The person's id.\"}},\"required\":[\"person\"],"
                    "\"additionalProperties\":false}"));
}

static void t_add_description_states_the_limits_of_the_constants(ctest_t *t) {
    char name_limit[96];
    char email_limit[64];
    snprintf(name_limit, sizeof name_limit, "name is required: at most %d bytes, about %d Cyrillic letters.",
             PEOPLE_NAME_BYTES, PEOPLE_NAME_BYTES / 2);
    snprintf(email_limit, sizeof email_limit, "at most %d ASCII bytes", PEOPLE_EMAIL_BYTES);
    CHECK(t, contains(ptfx_tool(PTFX_ADD)->description, name_limit));
    CHECK(t, contains(ptfx_tool(PTFX_ADD)->description, email_limit));
}

static void t_write_tools_say_the_change_is_immediate(ctest_t *t) {
    static const char immediate[] = "The change is immediate and stays inside this server.";
    CHECK(t, contains(ptfx_tool(PTFX_ADD)->description, immediate));
    CHECK(t, contains(ptfx_tool(PTFX_UPDATE)->description, immediate));
    CHECK(t, contains(ptfx_tool(PTFX_REMOVE)->description, immediate));
    CHECK(t, contains(ptfx_tool(PTFX_LIST)->description, "Read-only."));
}

static void t_bind_copies_the_environment(ctest_t *t) {
    peopletool_ctx_t ctx;
    club_call_t caller = {7, 0};
    club_env_t env;
    memset(&env, 0, sizeof env);
    env.call = &caller;
    memset(&ctx, 0xA5, sizeof ctx);
    CHECK(t, peopletool_toolset.bind(&ctx, &env));
    CHECK(t, ctx.env.call == &caller);
    CHECK(t, ctx.env.slices.slice == NULL && ctx.env.sink.submit == NULL);
}

static void t_bind_refuses_null_arguments(ctest_t *t) {
    peopletool_ctx_t ctx;
    club_env_t env;
    memset(&env, 0, sizeof env);
    CHECK(t, !peopletool_toolset.bind(NULL, &env));
    CHECK(t, !peopletool_toolset.bind(&ctx, NULL));
}

static bool handle(const char *request, core_buf_t *body, mcp_out_t *out) {
    mcp_toolset_t set = {peopletool_toolset.tools, peopletool_toolset.n_tools, ptfx_ctx()};
    mcp_server_t srv = {core_str_from_cstr("clubd"), core_str_from_cstr("0"), core_str_from_cstr(""), &set, 1,
                        NULL, NULL, NULL, 0};
    mcp_in_t in = {{NULL, 0}, {NULL, 0}, {NULL, 0}, core_str_from_cstr(request)};
    core_arena_t arena;
    core_buf_t text;
    if (!core_arena_init(&arena, g_arena_mem, sizeof g_arena_mem)) return false;
    if (!core_buf_init(&text, g_text_mem, sizeof g_text_mem)) return false;
    if (!core_buf_init(body, g_body_mem, sizeof g_body_mem)) return false;
    return mcp_handle(&srv, &in, &arena, &text, body, out);
}

static void t_the_server_lists_the_tools_with_their_annotations(ctest_t *t) {
    core_buf_t body;
    mcp_out_t out;
    CHECK(t, ptfx_open());
    CHECK(t, handle("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}", &body, &out));
    CHECK_EQ_U64(t, out.status, 200);
    CHECK(t, contains(core_buf_str(&body), "\"name\":\"list_people\""));
    CHECK(t, contains(core_buf_str(&body), "\"annotations\":{\"readOnlyHint\":true}"));
    CHECK(t, contains(core_buf_str(&body),
                      "{\"readOnlyHint\":false,\"destructiveHint\":true,\"idempotentHint\":true}"));
}

static void t_the_server_calls_a_tool_and_marks_a_refusal_as_an_error(ctest_t *t) {
    core_buf_t body;
    mcp_out_t out;
    CHECK(t, ptfx_open());
    CHECK(t, handle("{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/call\",\"params\":{\"name\":"
                    "\"remove_person\",\"arguments\":{\"person\":4}}}",
                    &body, &out));
    CHECK_EQ_U64(t, out.status, 200);
    CHECK(t, contains(core_buf_str(&body), "\"text\":\"Refused: there is no person 4.\\u000a\""));
    CHECK(t, contains(core_buf_str(&body), "\"isError\":true"));
}

CTEST_SUITE("peopletool_table",
    {"the_toolset_holds_four_tools_in_order", t_the_toolset_holds_four_tools_in_order},
    {"titles_name_what_each_tool_does", t_titles_name_what_each_tool_does},
    {"flags_say_read_only_destructive_and_idempotent", t_flags_say_read_only_destructive_and_idempotent},
    {"schemas_are_the_contract", t_schemas_are_the_contract},
    {"add_description_states_the_limits_of_the_constants", t_add_description_states_the_limits_of_the_constants},
    {"write_tools_say_the_change_is_immediate", t_write_tools_say_the_change_is_immediate},
    {"bind_copies_the_environment", t_bind_copies_the_environment},
    {"bind_refuses_null_arguments", t_bind_refuses_null_arguments},
    {"the_server_lists_the_tools_with_their_annotations", t_the_server_lists_the_tools_with_their_annotations},
    {"the_server_calls_a_tool_and_marks_a_refusal_as_an_error",
     t_the_server_calls_a_tool_and_marks_a_refusal_as_an_error})

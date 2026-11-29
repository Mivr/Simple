#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

typedef struct {
    const char *name;
    const char *title;
    uint8_t flags;
} row_t;

static const row_t k_rows[] = {
    {"list_shifts", "List shifts", MCP_TOOL_READ_ONLY},
    {"my_shifts", "List my shifts", MCP_TOOL_READ_ONLY},
    {"assign_shift", "Assign a shift", MCP_TOOL_IDEMPOTENT},
    {"unassign_shift", "Unassign a shift", MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT},
    {"add_shift", "Add a shift", 0},
    {"remove_shift", "Remove a shift", MCP_TOOL_DESTRUCTIVE},
    {"list_default_shifts", "List default shifts", MCP_TOOL_READ_ONLY},
    {"set_default_shifts", "Set default shifts", MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT},
    {"list_positions", "List positions", MCP_TOOL_READ_ONLY},
    {"set_position", "Add or change a position", MCP_TOOL_IDEMPOTENT},
};

static _Alignas(64) unsigned char g_arena_memory[65536];

static void t_the_toolset_lists_ten_tools_with_their_flags(ctest_t *t) {
    size_t i;
    CHECK_EQ_STR(t, shifttool_toolset.name, "shifttool");
    CHECK_EQ_U64(t, shifttool_toolset.n_tools, sizeof k_rows / sizeof k_rows[0]);
    CHECK_EQ_U64(t, shifttool_toolset.ctx_bytes, sizeof(shifttool_ctx_t));
    for (i = 0; i < shifttool_toolset.n_tools && i < sizeof k_rows / sizeof k_rows[0]; i++) {
        const mcp_tool_t *tool = &shifttool_toolset.tools[i];
        CHECK(t, core_str_eq(tool->name, core_str_from_cstr(k_rows[i].name)));
        CHECK(t, core_str_eq(tool->title, core_str_from_cstr(k_rows[i].title)));
        CHECK_EQ_U64(t, tool->flags, k_rows[i].flags);
        CHECK(t, tool->call != NULL && tool->description.len > 0);
    }
}

static bool schema_is_object(core_str_t schema) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    core_str_t type;
    if (!core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory)) return false;
    if (json_parse(&arena, schema, NULL, &root, NULL) != JSON_OK) return false;
    if (!json_get_str(json_obj_get(root, core_str_from_cstr("type")), &type)) return false;
    return core_str_eq(type, core_str_from_cstr("object")) &&
           json_type(json_obj_get(root, core_str_from_cstr("properties"))) == JSON_OBJECT &&
           json_type(json_obj_get(root, core_str_from_cstr("additionalProperties"))) == JSON_BOOL;
}

static void t_every_schema_is_an_object_without_extra_properties(ctest_t *t) {
    size_t i;
    for (i = 0; i < shifttool_toolset.n_tools; i++) CHECK(t, schema_is_object(shifttool_toolset.tools[i].input_schema));
}

static bool mentions(core_str_t text, const char *needle) {
    size_t n = strlen(needle), at;
    for (at = 0; at + n <= text.len; at++) {
        if (memcmp(text.ptr + at, needle, n) == 0) return true;
    }
    return false;
}

static void t_descriptions_use_the_renamed_arguments_and_state_the_limits(ctest_t *t) {
    CHECK(t, mentions(shifttool_toolset.tools[0].description, "from_date and to_date (at most 31 nights)"));
    CHECK(t, mentions(shifttool_toolset.tools[0].input_schema, "\"offset\""));
    CHECK(t, mentions(shifttool_toolset.tools[2].description, "start_time and end_time"));
    CHECK(t, mentions(shifttool_toolset.tools[7].description, "At most 12 lines and 12 shifts."));
    CHECK(t, mentions(shifttool_toolset.tools[7].input_schema, "\"start_offset_min\""));
    CHECK(t, mentions(shifttool_toolset.tools[6].input_schema, "\"series_id\""));
    CHECK(t, mentions(shifttool_toolset.tools[9].description, "At most 32 positions"));
    CHECK(t, !mentions(shifttool_toolset.tools[2].input_schema, "\"start\""));
}

static void t_bind_copies_the_environment_and_refuses_null(ctest_t *t) {
    static shifttool_ctx_t ctx;
    club_env_t env;
    CHECK(t, stfx_scene());
    env = stfx_env();
    CHECK(t, !shifttool_toolset.bind(NULL, &env));
    CHECK(t, !shifttool_toolset.bind(&ctx, NULL));
    CHECK(t, shifttool_toolset.bind(&ctx, &env));
    CHECK(t, ctx.env.call == env.call && ctx.env.slices.ctx == env.slices.ctx);
}

static void t_a_call_without_a_text_buffer_fails(ctest_t *t) {
    bool is_error = false;
    core_buf_t text;
    char storage[64];
    CHECK(t, stfx_scene());
    CHECK(t, core_buf_init(&text, storage, sizeof storage));
    CHECK(t, !shifttool_toolset.tools[8].call(stfx_ctx(), NULL, NULL, &is_error));
    CHECK(t, !shifttool_toolset.tools[8].call(stfx_ctx(), NULL, &text, NULL));
    CHECK(t, !shifttool_toolset.tools[8].call(stfx_ctx(), NULL, &text, &is_error));
    CHECK(t, core_buf_overflow(&text));
}

CTEST_SUITE("shifttool_table",
            {"the_toolset_lists_ten_tools_with_their_flags", t_the_toolset_lists_ten_tools_with_their_flags},
            {"every_schema_is_an_object_without_extra_properties", t_every_schema_is_an_object_without_extra_properties},
            {"descriptions_use_the_renamed_arguments_and_state_the_limits",
             t_descriptions_use_the_renamed_arguments_and_state_the_limits},
            {"bind_copies_the_environment_and_refuses_null", t_bind_copies_the_environment_and_refuses_null},
            {"a_call_without_a_text_buffer_fails", t_a_call_without_a_text_buffer_fails})

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/root/synctool/synctool.h"
#include "systems/club/root/synctool/tests/stfx.h"

static _Alignas(16) unsigned char g_schema_memory[65536];

static bool str_is(core_str_t s, const char *expected) {
    return core_str_eq(s, core_str_from_cstr(expected));
}

static bool schema_is_an_object(core_str_t schema) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    core_str_t type;
    if (!core_arena_init(&arena, g_schema_memory, sizeof g_schema_memory)) return false;
    if (json_parse(&arena, schema, NULL, &root, NULL) != JSON_OK) return false;
    return json_get_str(json_obj_get(root, core_str_from_cstr("type")), &type) && str_is(type, "object");
}

static void t_toolset_is_named_and_sized(ctest_t *t) {
    CHECK_EQ_STR(t, synctool_toolset.name, "synctool");
    CHECK_EQ_U64(t, synctool_toolset.n_tools, 2);
    CHECK_EQ_U64(t, synctool_toolset.ctx_bytes, sizeof(synctool_ctx_t));
    CHECK(t, synctool_toolset.tools != NULL);
    CHECK(t, synctool_toolset.bind != NULL);
}

static void t_get_sync_status_is_read_only_alone(ctest_t *t) {
    const mcp_tool_t *tool = &synctool_toolset.tools[STFX_TOOL_STATUS];
    CHECK(t, str_is(tool->name, "get_sync_status"));
    CHECK(t, str_is(tool->title, "Show sync status of outside systems"));
    CHECK_EQ_U64(t, tool->flags, MCP_TOOL_READ_ONLY);
    CHECK(t, str_is(tool->input_schema, "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}"));
    CHECK(t, tool->call != NULL);
}

static void t_sync_now_is_idempotent_and_not_destructive(ctest_t *t) {
    const mcp_tool_t *tool = &synctool_toolset.tools[STFX_TOOL_NOW];
    CHECK(t, str_is(tool->name, "sync_now"));
    CHECK(t, str_is(tool->title, "Sync outside systems now"));
    CHECK_EQ_U64(t, tool->flags, MCP_TOOL_IDEMPOTENT);
    CHECK(t, str_is(tool->input_schema,
                    "{\"type\":\"object\",\"properties\":{\"system\":{\"type\":\"string\",\"description\":\"Name of "
                    "one outside system as get_sync_status lists it. Leave out to sync all.\"}},"
                    "\"additionalProperties\":false}"));
    CHECK(t, tool->call != NULL);
}

static void t_every_schema_parses_as_an_object(ctest_t *t) {
    size_t i;
    for (i = 0; i < synctool_toolset.n_tools; i++) {
        CHECK(t, schema_is_an_object(synctool_toolset.tools[i].input_schema));
    }
}

static void t_descriptions_speak_of_local_time_and_of_waiting(ctest_t *t) {
    core_str_t status = synctool_toolset.tools[STFX_TOOL_STATUS].description;
    core_str_t now = synctool_toolset.tools[STFX_TOOL_NOW].description;
    CHECK(t, core_str_find(status, core_str_from_cstr("local time as YYYY-MM-DD HH:MM")) != CORE_NPOS);
    CHECK(t, core_str_find(status, core_str_from_cstr("Read-only")) != CORE_NPOS);
    CHECK(t, core_str_find(status, core_str_from_cstr("UTC")) == CORE_NPOS);
    CHECK(t, core_str_find(now, core_str_from_cstr("does not wait for it")) != CORE_NPOS);
}

static void t_bind_refuses_null_arguments(ctest_t *t) {
    synctool_ctx_t ctx;
    club_env_t env;
    memset(&ctx, 0, sizeof ctx);
    memset(&env, 0, sizeof env);
    CHECK(t, !synctool_toolset.bind(NULL, &env));
    CHECK(t, !synctool_toolset.bind(&ctx, NULL));
}

static void t_bind_copies_the_environment_and_does_not_bind_adapters(ctest_t *t) {
    synctool_ctx_t ctx;
    club_call_t call = {7, 1796500800};
    club_env_t env;
    memset(&ctx, 0, sizeof ctx);
    memset(&env, 0, sizeof env);
    env.call = &call;
    env.slices.ctx = &call;
    CHECK(t, synctool_toolset.bind(&ctx, &env));
    CHECK(t, ctx.env.call == &call);
    CHECK(t, ctx.env.slices.ctx == &call);
    CHECK(t, !ctx.bound);
    CHECK_EQ_U64(t, ctx.n_adapters, 0);
}

static void t_use_adapters_refuses_bad_lists(ctest_t *t) {
    const club_adapter_t *five[] = {&stfx_till, &stfx_doors, &stfx_shop, &stfx_mute, &stfx_lost};
    synctool_ctx_t ctx;
    memset(&ctx, 0, sizeof ctx);
    CHECK(t, !synctool_use_adapters(NULL, five, 1));
    CHECK(t, !synctool_use_adapters(&ctx, NULL, 1));
    CHECK(t, !synctool_use_adapters(&ctx, five, 5));
    CHECK(t, !ctx.bound);
}

static void t_use_adapters_refuses_an_incomplete_adapter(ctest_t *t) {
    club_adapter_t unnamed = stfx_till;
    club_adapter_t silent = stfx_till;
    const club_adapter_t *with_null[] = {&stfx_doors, NULL};
    const club_adapter_t *with_unnamed[] = {&stfx_doors, &unnamed};
    const club_adapter_t *with_silent[] = {&silent, &stfx_doors};
    synctool_ctx_t ctx;
    unnamed.name = NULL;
    silent.status = NULL;
    memset(&ctx, 0, sizeof ctx);
    CHECK(t, !synctool_use_adapters(&ctx, with_null, 2));
    CHECK(t, !synctool_use_adapters(&ctx, with_unnamed, 2));
    CHECK(t, !synctool_use_adapters(&ctx, with_silent, 2));
    CHECK(t, !ctx.bound);
}

static void t_use_adapters_refuses_names_equal_ignoring_case(ctest_t *t) {
    const club_adapter_t *twins[] = {&stfx_till, &stfx_doors, &stfx_till_upper};
    synctool_ctx_t ctx;
    memset(&ctx, 0, sizeof ctx);
    CHECK(t, !synctool_use_adapters(&ctx, twins, 3));
    CHECK(t, !ctx.bound);
}

static void t_use_adapters_refusal_keeps_the_old_list(ctest_t *t) {
    const club_adapter_t *good[] = {&stfx_till};
    const club_adapter_t *twins[] = {&stfx_till, &stfx_till_upper};
    synctool_ctx_t ctx;
    memset(&ctx, 0, sizeof ctx);
    CHECK(t, synctool_use_adapters(&ctx, good, 1));
    CHECK(t, !synctool_use_adapters(&ctx, twins, 2));
    CHECK(t, ctx.bound);
    CHECK_EQ_U64(t, ctx.n_adapters, 1);
    CHECK(t, ctx.adapters[0] == &stfx_till);
}

static void t_use_adapters_copies_four_in_order(ctest_t *t) {
    const club_adapter_t *four[] = {&stfx_shop, &stfx_till, &stfx_mute, &stfx_doors};
    synctool_ctx_t ctx;
    memset(&ctx, 0, sizeof ctx);
    CHECK(t, synctool_use_adapters(&ctx, four, 4));
    CHECK(t, ctx.bound);
    CHECK_EQ_U64(t, ctx.n_adapters, 4);
    CHECK(t, ctx.adapters[0] == &stfx_shop);
    CHECK(t, ctx.adapters[1] == &stfx_till);
    CHECK(t, ctx.adapters[2] == &stfx_mute);
    CHECK(t, ctx.adapters[3] == &stfx_doors);
}

static void t_use_adapters_takes_an_empty_list(ctest_t *t) {
    const club_adapter_t *two[] = {&stfx_shop, &stfx_till};
    synctool_ctx_t ctx;
    memset(&ctx, 0, sizeof ctx);
    CHECK(t, synctool_use_adapters(&ctx, two, 2));
    CHECK(t, synctool_use_adapters(&ctx, NULL, 0));
    CHECK(t, ctx.bound);
    CHECK_EQ_U64(t, ctx.n_adapters, 0);
    CHECK(t, ctx.adapters[0] == NULL);
    CHECK(t, ctx.adapters[1] == NULL);
}

CTEST_SUITE("synctool_table",
    {"toolset_is_named_and_sized", t_toolset_is_named_and_sized},
    {"get_sync_status_is_read_only_alone", t_get_sync_status_is_read_only_alone},
    {"sync_now_is_idempotent_and_not_destructive", t_sync_now_is_idempotent_and_not_destructive},
    {"every_schema_parses_as_an_object", t_every_schema_parses_as_an_object},
    {"descriptions_speak_of_local_time_and_of_waiting", t_descriptions_speak_of_local_time_and_of_waiting},
    {"bind_refuses_null_arguments", t_bind_refuses_null_arguments},
    {"bind_copies_the_environment_and_does_not_bind_adapters",
     t_bind_copies_the_environment_and_does_not_bind_adapters},
    {"use_adapters_refuses_bad_lists", t_use_adapters_refuses_bad_lists},
    {"use_adapters_refuses_an_incomplete_adapter", t_use_adapters_refuses_an_incomplete_adapter},
    {"use_adapters_refuses_names_equal_ignoring_case", t_use_adapters_refuses_names_equal_ignoring_case},
    {"use_adapters_refusal_keeps_the_old_list", t_use_adapters_refusal_keeps_the_old_list},
    {"use_adapters_copies_four_in_order", t_use_adapters_copies_four_in_order},
    {"use_adapters_takes_an_empty_list", t_use_adapters_takes_an_empty_list})

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/calendar/caltool/tests/cthub.h"

enum { WAVE1_TEXT_CAP = 16384, WAVE1_ARGS_MEM = 4096, NOON_DEC_4 = 1796378400, EVENT_START = 1796414400,
       EVENT_END = 1796443200 };

static char g_wave1_text[WAVE1_TEXT_CAP];
static char g_wave1_args_mem[WAVE1_ARGS_MEM];

static const void *no_slice(void *ctx, uint8_t slice) {
    (void)ctx;
    (void)slice;
    return NULL;
}

static bool fill_calendar(void) {
    return cth_open() && cth_brand(1, "Party Hall") && cth_brand(2, "Garden Stage") &&
           cth_published(1, EVENT_START, EVENT_END, "Example Night") && cth_series(1, "Monthly Example") &&
           cth_in_series(1, 1) && cth_published(2, EVENT_START + 3600, EVENT_END + 3600, "Second Example");
}

static void t_bind_with_any_null_fails_and_leaves_the_context_alone(ctest_t *t) {
    caltool_bound_t b = {(const cal_slice_t *)&b, (const club_call_t *)&b};
    club_env_t env;
    CHECK(t, cth_open());
    env = *cth_env();
    CHECK(t, !caltool_toolset.bind(NULL, &env));
    CHECK(t, !caltool_toolset.bind(&b, NULL));
    env.call = NULL;
    CHECK(t, !caltool_toolset.bind(&b, &env));
    env = *cth_env();
    env.slices.slice = no_slice;
    CHECK(t, !caltool_toolset.bind(&b, &env));
    env.slices.slice = NULL;
    CHECK(t, !caltool_toolset.bind(&b, &env));
    CHECK(t, b.cal == (const cal_slice_t *)&b);
    CHECK(t, b.call == (const club_call_t *)&b);
}

static void t_bind_sets_the_calendar_slice_and_the_call(ctest_t *t) {
    caltool_bound_t b = {NULL, NULL};
    CHECK(t, cth_open());
    CHECK(t, caltool_toolset.bind(&b, cth_env()));
    CHECK(t, b.cal == cth_slice());
    CHECK(t, b.call == cth_call_info());
    CHECK(t, b.cal != NULL);
}

static void t_the_toolset_has_three_read_only_tools_in_order(ctest_t *t) {
    static const char *const names[] = {"list_upcoming_events", "find_events", "list_series"};
    size_t i;
    CHECK_EQ_STR(t, caltool_toolset.name, "caltool");
    CHECK_EQ_U64(t, caltool_toolset.n_tools, 3);
    CHECK_EQ_U64(t, caltool_toolset.ctx_bytes, sizeof(caltool_bound_t));
    for (i = 0; i < 3; i++) {
        const mcp_tool_t *tool = &caltool_toolset.tools[i];
        CHECK(t, core_str_eq(tool->name, core_str_from_cstr(names[i])));
        CHECK_EQ_U64(t, tool->flags, MCP_TOOL_READ_ONLY);
        CHECK(t, tool->call != NULL);
    }
    CHECK_EQ_U64(t, caltool_n_tools, 1);
}

static void t_the_upcoming_row_describes_the_wave1_tool(ctest_t *t) {
    const mcp_tool_t *row = &caltool_toolset.tools[CTH_UPCOMING];
    CHECK(t, core_str_eq(row->name, caltool_tools[0].name));
    CHECK(t, core_str_eq(row->title, caltool_tools[0].title));
    CHECK(t, core_str_eq(row->description, caltool_tools[0].description));
    CHECK(t, core_str_eq(row->input_schema, caltool_tools[0].input_schema));
    CHECK_EQ_U64(t, row->flags, caltool_tools[0].flags);
    CHECK_EQ_STR(t, caltool_toolset.tools[CTH_FIND].title.ptr, "Find events");
    CHECK_EQ_STR(t, caltool_toolset.tools[CTH_SERIES].title.ptr, "List event series");
}

static bool wave1_call(const char *args_json, int64_t now_utc, bool *is_error, core_buf_t *out) {
    core_arena_t arena;
    const json_value_t *args = NULL;
    caltool_ctx_t ctx = {cth_slice(), now_utc};
    core_arena_init(&arena, g_wave1_args_mem, sizeof g_wave1_args_mem);
    if (args_json != NULL && json_parse(&arena, core_str_from_cstr(args_json), NULL, &args, NULL) != JSON_OK) {
        return false;
    }
    core_buf_init(out, g_wave1_text, sizeof g_wave1_text);
    return caltool_tools[0].call(&ctx, args, out, is_error);
}

static void expect_same_as_wave1(ctest_t *t, const char *args_json) {
    core_buf_t wave1;
    bool error_now = true, error_then = false;
    CHECK(t, cth_call(CTH_UPCOMING, args_json, CTH_TEXT_CAP, &error_now));
    CHECK(t, wave1_call(args_json, NOON_DEC_4, &error_then, &wave1));
    CHECK_EQ_MEM(t, cth_text(), cth_text_len(), core_buf_cstr(&wave1), core_buf_len(&wave1));
    CHECK_EQ_U64(t, error_now, error_then);
}

static void t_the_toolset_upcoming_events_gives_the_wave1_text(ctest_t *t) {
    CHECK(t, fill_calendar());
    cth_set_now(NOON_DEC_4);
    expect_same_as_wave1(t, NULL);
    expect_same_as_wave1(t, "{}");
    expect_same_as_wave1(t, "{\"limit\":1}");
    expect_same_as_wave1(t, "{\"brand\":\"party hall\"}");
    expect_same_as_wave1(t, "{\"brand\":\"Garden Stage\"}");
    expect_same_as_wave1(t, "{\"brand\":\"Nobody\"}");
    expect_same_as_wave1(t, "{\"limit\":0}");
    expect_same_as_wave1(t, "[1]");
    CHECK_EQ_STR(t, cth_text(), "arguments must be an object");
}

static void t_a_new_call_time_changes_upcoming_events_and_list_series(ctest_t *t) {
    bool is_error = true;
    CHECK(t, fill_calendar());
    cth_set_now(NOON_DEC_4);
    CHECK(t, cth_call(CTH_SERIES, NULL, CTH_TEXT_CAP, &is_error));
    CHECK_EQ_STR(t, cth_text(),
                 "1 series.\nMonthly Example | upcoming: 1 | id: 5e000000-0000-0000-0000-000000000001\n");
    CHECK(t, cth_call(CTH_UPCOMING, NULL, CTH_TEXT_CAP, &is_error));
    CHECK(t, strstr(cth_text(), "\"count\":2") != NULL);
    cth_set_now(EVENT_END + 1);
    CHECK(t, cth_call(CTH_SERIES, NULL, CTH_TEXT_CAP, &is_error));
    CHECK_EQ_STR(t, cth_text(),
                 "1 series.\nMonthly Example | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000001\n");
    CHECK(t, cth_call(CTH_UPCOMING, NULL, CTH_TEXT_CAP, &is_error));
    CHECK(t, strstr(cth_text(), "\"count\":1") != NULL);
    CHECK(t, strstr(cth_text(), "\"now_utc\":\"2026-12-05T04:00:01Z\"") != NULL);
    CHECK(t, !is_error);
}

static void expect_unavailable(ctest_t *t, size_t tool, void *ctx, const char *args_json) {
    bool is_error = false;
    CHECK(t, cth_call_ctx(tool, ctx, args_json, &is_error));
    CHECK(t, is_error);
    CHECK_EQ_STR(t, cth_text(), "the calendar is not available");
}

static void t_a_context_without_calendar_or_call_is_unavailable_for_every_tool(ctest_t *t) {
    caltool_bound_t no_cal, no_call;
    size_t tool;
    CHECK(t, fill_calendar());
    no_cal = (caltool_bound_t){NULL, cth_call_info()};
    no_call = (caltool_bound_t){cth_slice(), NULL};
    for (tool = 0; tool < 3; tool++) {
        expect_unavailable(t, tool, NULL, "{\"x\":1}");
        expect_unavailable(t, tool, &no_cal, "{\"date\":\"2026-12-04\"}");
        expect_unavailable(t, tool, &no_call, NULL);
    }
}

static void t_a_null_text_or_error_flag_returns_false(ctest_t *t) {
    char storage[64];
    core_buf_t text;
    bool is_error = false;
    size_t tool;
    CHECK(t, fill_calendar());
    core_buf_init(&text, storage, sizeof storage);
    for (tool = 0; tool < 3; tool++) {
        CHECK(t, !caltool_toolset.tools[tool].call(cth_bound(), NULL, NULL, &is_error));
        CHECK(t, !caltool_toolset.tools[tool].call(cth_bound(), NULL, &text, NULL));
    }
    CHECK_EQ_U64(t, core_buf_len(&text), 0);
}

static int64_t number_after(core_str_t text, const char *phrase) {
    core_str_t p = core_str_from_cstr(phrase);
    size_t at = core_str_find(text, p);
    int64_t n = 0;
    if (at == CORE_NPOS) return -1;
    for (at += p.len; at < text.len && text.ptr[at] >= '0' && text.ptr[at] <= '9'; at++) {
        n = n * 10 + (text.ptr[at] - '0');
    }
    return n;
}

static void t_the_limits_in_the_descriptions_are_the_constants(ctest_t *t) {
    const mcp_tool_t *find = &caltool_toolset.tools[CTH_FIND];
    CHECK_EQ_I64(t, number_after(find->description, "a range of at most "), CALTOOL_FIND_NIGHTS_MAX);
    CHECK_EQ_I64(t, number_after(find->description, "Shows at most "), CALTOOL_FIND_SHOWN_MAX);
    CHECK_EQ_I64(t, number_after(find->input_schema, "At most "), CALTOOL_FIND_NIGHTS_MAX);
}

static void expect_schema_properties(ctest_t *t, size_t tool, const char *const *names, size_t n) {
    core_arena_t arena;
    const json_value_t *root = NULL, *props;
    bool closed = true;
    size_t i;
    core_arena_init(&arena, g_wave1_args_mem, sizeof g_wave1_args_mem);
    CHECK(t, json_parse(&arena, caltool_toolset.tools[tool].input_schema, NULL, &root, NULL) == JSON_OK);
    props = json_obj_get(root, core_str_from_cstr("properties"));
    CHECK_EQ_U64(t, json_len(props), n);
    for (i = 0; i < n && i < json_len(props); i++) {
        CHECK(t, core_str_eq(json_key_at(props, i), core_str_from_cstr(names[i])));
    }
    CHECK(t, json_get_bool(json_obj_get(root, core_str_from_cstr("additionalProperties")), &closed));
    CHECK(t, !closed);
}

static void t_the_input_schemas_list_exactly_the_arguments(ctest_t *t) {
    static const char *const find[] = {"date", "from_date", "to_date", "brand", "series_id", "offset"};
    expect_schema_properties(t, CTH_FIND, find, 6);
    expect_schema_properties(t, CTH_SERIES, NULL, 0);
}

CTEST_SUITE("caltool_toolset",
            { "bind_with_any_null_fails_and_leaves_the_context_alone",
              t_bind_with_any_null_fails_and_leaves_the_context_alone },
            { "bind_sets_the_calendar_slice_and_the_call", t_bind_sets_the_calendar_slice_and_the_call },
            { "the_toolset_has_three_read_only_tools_in_order", t_the_toolset_has_three_read_only_tools_in_order },
            { "the_upcoming_row_describes_the_wave1_tool", t_the_upcoming_row_describes_the_wave1_tool },
            { "the_toolset_upcoming_events_gives_the_wave1_text", t_the_toolset_upcoming_events_gives_the_wave1_text },
            { "a_new_call_time_changes_upcoming_events_and_list_series",
              t_a_new_call_time_changes_upcoming_events_and_list_series },
            { "a_context_without_calendar_or_call_is_unavailable_for_every_tool",
              t_a_context_without_calendar_or_call_is_unavailable_for_every_tool },
            { "a_null_text_or_error_flag_returns_false", t_a_null_text_or_error_flag_returns_false },
            { "the_limits_in_the_descriptions_are_the_constants", t_the_limits_in_the_descriptions_are_the_constants },
            { "the_input_schemas_list_exactly_the_arguments", t_the_input_schemas_list_exactly_the_arguments })

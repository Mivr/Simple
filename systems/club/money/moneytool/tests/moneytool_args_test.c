#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/money/moneytool/tests/mtfx.h"

static const char night_error[] = ": give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n";

static void check_error(ctest_t *t, const char *tool, const char *arguments, const char *message) {
    bool is_error = false;
    CHECK_EQ_STR(t, mtfx_call(tool, arguments, &is_error), message);
    CHECK(t, is_error);
}

static void check_night_error(ctest_t *t, const char *tool, const char *arguments, const char *name) {
    static char expected[160];
    strcpy(expected, name);
    strcat(expected, night_error);
    check_error(t, tool, arguments, expected);
}

static bool open_with_event(void) {
    return mtfx_open(mtfx_local("2026-12-08", 12, 0)) &&
           mtfx_event("3f1e9a52-7c4b-4d2e-9a61-0b5c8d7e2f10", "2026-12-05", 23, 7, "Deep Frequencies", 1) &&
           mtfx_event("11111111-2222-4333-8444-555555555555", "1999-12-31", 10, 1, "Old Party", 1) &&
           mtfx_draft_event("99999999-2222-4333-8444-555555555555", "Only A Name");
}

static void t_get_needs_exactly_one_of_date_and_event_id(ctest_t *t) {
    CHECK(t, open_with_event());
    check_error(t, "get_night_income", NULL, "give either date or event_id.\n");
    check_error(t, "get_night_income", "{}", "give either date or event_id.\n");
    check_error(t, "get_night_income", "{\"date\":\"2026-12-05\",\"event_id\":\"3f1e9a52-7c4b-4d2e-9a61-0b5c8d7e2f10\"}",
                "give either date or event_id.\n");
}

static void t_get_refuses_bad_dates(ctest_t *t) {
    CHECK(t, open_with_event());
    check_night_error(t, "get_night_income", "{\"date\":\"2026-12-5\"}", "date");
    check_night_error(t, "get_night_income", "{\"date\":\"1999-12-31\"}", "date");
    check_night_error(t, "get_night_income", "{\"date\":\"2100-01-01\"}", "date");
    check_night_error(t, "get_night_income", "{\"date\":\"2026-02-30\"}", "date");
    check_night_error(t, "get_night_income", "{\"date\":20261205}", "date");
    check_night_error(t, "get_night_income", "{\"date\":\"2026-12-05 \"}", "date");
}

static void t_get_refuses_bad_and_unknown_events(ctest_t *t) {
    CHECK(t, open_with_event());
    check_error(t, "get_night_income", "{\"event_id\":\"3f1e9a527c4b4d2e9a610b5c8d7e2f10\"}", "event_id: not a UUID.\n");
    check_error(t, "get_night_income", "{\"event_id\":7}", "event_id: not a UUID.\n");
    check_error(t, "get_night_income", "{\"event_id\":\"3f1e9a52-7c4b-4d2e-9a61-0b5c8d7e2f11\"}",
                "event_id: no event with this id in the calendar.\n");
    check_error(t, "get_night_income", "{\"event_id\":\"99999999-2222-4333-8444-555555555555\"}",
                "event_id: no event with this id in the calendar.\n");
    check_error(t, "get_night_income", "{\"event_id\":\"11111111-2222-4333-8444-555555555555\"}",
                "event_id: the event's night is not between 2000-01-01 and 2099-12-31.\n");
}

static void t_every_tool_names_an_unknown_argument(ctest_t *t) {
    CHECK(t, open_with_event());
    check_error(t, "get_night_income", "{\"date\":\"2026-12-05\",\"night\":1}", "unknown argument: night.\n");
    check_error(t, "list_income", "{\"from\":\"2026-12-05\",\"to_date\":\"2026-12-05\"}", "unknown argument: from.\n");
    check_error(t, "set_night_forecast", "{\"date\":\"2026-12-05\",\"expected\":1,\"source\":2}",
                "unknown argument: source.\n");
    check_error(t, "get_night_income", "{\"x\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\":1}",
                "unknown argument: x\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9.\n");
}

static void t_arguments_that_are_not_an_object_are_refused(ctest_t *t) {
    CHECK(t, open_with_event());
    check_error(t, "get_night_income", "[1]", "arguments: give a JSON object.\n");
    check_error(t, "list_income", "\"x\"", "arguments: give a JSON object.\n");
    check_error(t, "set_night_forecast", "null", "arguments: give a JSON object.\n");
}

static void t_list_needs_both_dates_in_order(ctest_t *t) {
    CHECK(t, open_with_event());
    check_error(t, "list_income", NULL, "from_date: required.\n");
    check_error(t, "list_income", "{\"to_date\":\"2026-12-05\"}", "from_date: required.\n");
    check_error(t, "list_income", "{\"from_date\":\"2026-12-05\"}", "to_date: required.\n");
    check_night_error(t, "list_income", "{\"from_date\":\"2026-13-05\",\"to_date\":\"2026-12-05\"}", "from_date");
    check_night_error(t, "list_income", "{\"from_date\":\"2026-12-05\",\"to_date\":\"2100-01-01\"}", "to_date");
    check_error(t, "list_income", "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-04\"}",
                "to_date: must not be before from_date.\n");
    check_error(t, "list_income", "{\"from_date\":\"2000-01-01\",\"to_date\":\"2099-12-31\"}",
                "from_date, to_date: the range holds 36525 nights; at most 62.\n");
}

static void t_list_offset_is_a_whole_number_up_to_the_range_limit(ctest_t *t) {
    static const char message[] = "offset: give a whole number from 0 to 62.\n";
    bool is_error = true;
    CHECK(t, open_with_event());
    check_error(t, "list_income", "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"offset\":-1}", message);
    check_error(t, "list_income", "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"offset\":63}", message);
    check_error(t, "list_income", "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"offset\":1.0}", message);
    check_error(t, "list_income", "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"offset\":\"1\"}", message);
    CHECK(t, strstr(mtfx_call("list_income", "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"offset\":62}",
                              &is_error),
                    "Totals over 1 night:") != NULL);
    CHECK(t, !is_error);
    CHECK(t, strstr(mtfx_call("list_income", "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"offset\":1}",
                              &is_error),
                    "2026-12-05 Sat") == NULL);
}

static void t_set_needs_date_and_expected(ctest_t *t) {
    CHECK(t, open_with_event());
    check_error(t, "set_night_forecast", NULL, "date: required.\n");
    check_error(t, "set_night_forecast", "{\"expected\":10}", "date: required.\n");
    check_error(t, "set_night_forecast", "{\"date\":\"2026-12-05\"}", "expected: required.\n");
    check_night_error(t, "set_night_forecast", "{\"date\":\"05.12.2026\",\"expected\":10}", "date");
}

static const void *missing_forecast(void *ctx, uint8_t slice) {
    club_slices_t *real = ctx;
    return slice == FORECAST_SLICE ? NULL : real->slice(real->ctx, slice);
}

static void t_bind_needs_every_slice_and_a_call(ctest_t *t) {
    club_env_t env;
    club_slices_t real;
    CHECK(t, open_with_event());
    env = mtfx_env();
    real = env.slices;
    env.slices.ctx = &real;
    env.slices.slice = missing_forecast;
    CHECK(t, !mtfx_bind(&env));
    check_error(t, "get_night_income", "{\"date\":\"2026-12-05\"}", "the money data is not available.\n");
    check_error(t, "list_income", "{}", "the money data is not available.\n");
    check_error(t, "set_night_forecast", "{}", "the money data is not available.\n");
    env = mtfx_env();
    env.call = NULL;
    CHECK(t, !mtfx_bind(&env));
    CHECK(t, !moneytool_toolset.bind(NULL, &env));
    check_error(t, "get_night_income", "{\"date\":\"2026-12-05\"}", "the money data is not available.\n");
    env = mtfx_env();
    CHECK(t, mtfx_bind(&env));
}

static bool schema_is_an_object(core_str_t schema) {
    static _Alignas(64) unsigned char memory[16384];
    core_arena_t arena;
    const json_value_t *root = NULL;
    if (!core_arena_init(&arena, memory, sizeof memory)) return false;
    if (json_parse(&arena, schema, NULL, &root, NULL) != JSON_OK) return false;
    return json_type(root) == JSON_OBJECT && json_obj_get(root, core_str_from_cstr("properties")) != NULL;
}

static bool mentions(core_str_t text, const char *words) {
    return core_str_find(text, core_str_from_cstr(words)) != CORE_NPOS;
}

static void t_toolset_declares_three_tools_with_their_flags(ctest_t *t) {
    const mcp_tool_t *tools = moneytool_toolset.tools;
    CHECK_EQ_STR(t, moneytool_toolset.name, "money");
    CHECK_EQ_U64(t, moneytool_toolset.n_tools, 3);
    CHECK_EQ_U64(t, moneytool_toolset.ctx_bytes, sizeof(moneytool_ctx_t));
    CHECK(t, core_str_eq(tools[0].name, core_str_from_cstr("get_night_income")));
    CHECK(t, core_str_eq(tools[0].title, core_str_from_cstr("Get one night's income")));
    CHECK_EQ_U64(t, tools[0].flags, MCP_TOOL_READ_ONLY);
    CHECK(t, core_str_eq(tools[1].name, core_str_from_cstr("list_income")));
    CHECK(t, core_str_eq(tools[1].title, core_str_from_cstr("List income by night")));
    CHECK_EQ_U64(t, tools[1].flags, MCP_TOOL_READ_ONLY);
    CHECK(t, core_str_eq(tools[2].name, core_str_from_cstr("set_night_forecast")));
    CHECK(t, core_str_eq(tools[2].title, core_str_from_cstr("Set a night's forecast")));
    CHECK_EQ_U64(t, tools[2].flags, MCP_TOOL_IDEMPOTENT);
    CHECK(t, schema_is_an_object(tools[0].input_schema));
    CHECK(t, schema_is_an_object(tools[1].input_schema));
    CHECK(t, schema_is_an_object(tools[2].input_schema));
}

static void t_descriptions_and_schemas_state_the_limits_of_the_constants(ctest_t *t) {
    const mcp_tool_t *tools = moneytool_toolset.tools;
    char nights[48], days[64], offset[32], euro[32];
    snprintf(nights, sizeof nights, "at most %d nights", MONEYTOOL_RANGE_MAX_NIGHTS);
    snprintf(days, sizeof days, "at most %d days after from_date", MONEYTOOL_RANGE_MAX_NIGHTS - 1);
    snprintf(offset, sizeof offset, "\"maximum\":%d,", MONEYTOOL_RANGE_MAX_NIGHTS);
    snprintf(euro, sizeof euro, "\"maximum\":%d,", MONEYTOOL_EURO_MAX);
    CHECK(t, mentions(tools[1].description, nights));
    CHECK(t, mentions(tools[1].input_schema, days));
    CHECK(t, mentions(tools[1].input_schema, offset));
    CHECK(t, mentions(tools[2].input_schema, euro));
    CHECK(t, mentions(tools[0].description, "Times are local time."));
    CHECK(t, !mentions(tools[0].description, "UTC"));
    CHECK(t, mentions(tools[1].description, "from_date and to_date"));
    CHECK(t, mentions(tools[2].description, "The change is immediate"));
}

CTEST_SUITE("moneytool_args",
            {"get_needs_exactly_one_of_date_and_event_id", t_get_needs_exactly_one_of_date_and_event_id},
            {"get_refuses_bad_dates", t_get_refuses_bad_dates},
            {"get_refuses_bad_and_unknown_events", t_get_refuses_bad_and_unknown_events},
            {"every_tool_names_an_unknown_argument", t_every_tool_names_an_unknown_argument},
            {"arguments_that_are_not_an_object_are_refused", t_arguments_that_are_not_an_object_are_refused},
            {"list_needs_both_dates_in_order", t_list_needs_both_dates_in_order},
            {"list_offset_is_a_whole_number_up_to_the_range_limit",
             t_list_offset_is_a_whole_number_up_to_the_range_limit},
            {"set_needs_date_and_expected", t_set_needs_date_and_expected},
            {"bind_needs_every_slice_and_a_call", t_bind_needs_every_slice_and_a_call},
            {"toolset_declares_three_tools_with_their_flags", t_toolset_declares_three_tools_with_their_flags},
            {"descriptions_and_schemas_state_the_limits_of_the_constants",
             t_descriptions_and_schemas_state_the_limits_of_the_constants})

#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/calendar/caltool/caltool.h"

void ctfx_reset(void);
void ctfx_set_brand(uint8_t brand, const char *name, const char *url_base);
cal_event_core_t ctfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
void ctfx_put(const cal_event_core_t *c, const char *name, size_t name_len, const char *slug);
void ctfx_add(unsigned n, int64_t start, int64_t end, uint8_t brand, const char *name, const char *slug);
void ctfx_set_now(int64_t now_utc);
bool ctfx_call(const char *args_json, size_t text_cap, bool *is_error);
bool ctfx_call_ctx(void *ctx, bool *is_error);
const char *ctfx_text(void);
const json_value_t *ctfx_result(void);
const json_value_t *ctfx_member(const json_value_t *obj, const char *key);
bool ctfx_member_is(const json_value_t *obj, const char *key, const char *expected);
bool ctfx_member_is_bytes(const json_value_t *obj, const char *key, const char *expected, size_t n);
int64_t ctfx_member_int(const json_value_t *obj, const char *key);
bool ctfx_member_bool(const json_value_t *obj, const char *key);
const cal_slice_t *ctfx_slice(void);

static void setup(void) {
    ctfx_reset();
    ctfx_set_brand(1, "Party Hall", "https://events.example/e/");
    ctfx_add(1, 100, 900, 1, "Night", "night");
}

static void expect_tool_error(ctest_t *t, const char *args_json, const char *message) {
    bool is_error = false;
    setup();
    CHECK(t, ctfx_call(args_json, 4096, &is_error));
    CHECK(t, is_error);
    CHECK_EQ_STR(t, ctfx_text(), message);
    CHECK(t, strchr(ctfx_text(), '\n') == NULL);
}

static void expect_accepted(ctest_t *t, const char *args_json) {
    bool is_error = true;
    setup();
    CHECK(t, ctfx_call(args_json, 4096, &is_error));
    CHECK(t, !is_error);
    CHECK(t, json_type(ctfx_result()) == JSON_OBJECT);
}

static void t_limit_zero_is_rejected(ctest_t *t) {
    expect_tool_error(t, "{\"limit\":0}", "limit must be an integer from 1 to 50");
}

static void t_limit_fifty_one_is_rejected(ctest_t *t) {
    expect_tool_error(t, "{\"limit\":51}", "limit must be an integer from 1 to 50");
}

static void t_negative_limit_is_rejected(ctest_t *t) {
    expect_tool_error(t, "{\"limit\":-3}", "limit must be an integer from 1 to 50");
}

static void t_limit_given_as_a_string_is_rejected(ctest_t *t) {
    expect_tool_error(t, "{\"limit\":\"5\"}", "limit must be an integer from 1 to 50");
}

static void t_limit_with_a_fraction_is_rejected(ctest_t *t) {
    expect_tool_error(t, "{\"limit\":2.5}", "limit must be an integer from 1 to 50");
}

static void t_limit_null_and_bool_are_rejected(ctest_t *t) {
    expect_tool_error(t, "{\"limit\":null}", "limit must be an integer from 1 to 50");
    expect_tool_error(t, "{\"limit\":true}", "limit must be an integer from 1 to 50");
}

static void t_limits_one_and_fifty_are_accepted(ctest_t *t) {
    expect_accepted(t, "{\"limit\":1}");
    expect_accepted(t, "{\"limit\":50}");
}

static void t_unknown_brand_is_a_tool_error(ctest_t *t) {
    expect_tool_error(t, "{\"brand\":\"No Such Brand\"}", "unknown brand");
    expect_tool_error(t, "{\"brand\":\"\"}", "unknown brand");
    expect_tool_error(t, "{\"brand\":\"Party Hal\"}", "unknown brand");
}

static void t_brand_that_is_not_a_string_is_a_tool_error(ctest_t *t) {
    expect_tool_error(t, "{\"brand\":1}", "brand must be a string");
    expect_tool_error(t, "{\"brand\":null}", "brand must be a string");
}

static void t_arguments_that_are_not_an_object_are_a_tool_error(ctest_t *t) {
    expect_tool_error(t, "[]", "arguments must be an object");
    expect_tool_error(t, "5", "arguments must be an object");
    expect_tool_error(t, "\"limit\"", "arguments must be an object");
    expect_tool_error(t, "null", "arguments must be an object");
}

static void t_unknown_argument_is_a_tool_error(ctest_t *t) {
    expect_tool_error(t, "{\"limits\":5}", "unknown argument; the arguments are limit and brand");
    expect_tool_error(t, "{\"limit\":5,\"Brand\":\"Party Hall\"}",
                      "unknown argument; the arguments are limit and brand");
}

static void t_null_or_empty_arguments_are_accepted(ctest_t *t) {
    expect_accepted(t, NULL);
    expect_accepted(t, "{}");
}

static void t_both_arguments_together_are_accepted(ctest_t *t) {
    expect_accepted(t, "{\"limit\":5,\"brand\":\"party hall\"}");
}

static void t_a_failing_call_leaves_nothing_but_the_message(ctest_t *t) {
    bool is_error = false;
    setup();
    CHECK(t, ctfx_call("{\"limit\":0}", 4096, &is_error));
    CHECK_EQ_U64(t, strlen(ctfx_text()), strlen("limit must be an integer from 1 to 50"));
}

static void t_a_text_buffer_too_small_for_the_result_returns_false(ctest_t *t) {
    bool is_error = false;
    setup();
    CHECK(t, ctfx_call(NULL, 4096, &is_error));
    CHECK(t, !ctfx_call(NULL, 30, &is_error));
    CHECK(t, !ctfx_call(NULL, 1, &is_error));
    CHECK(t, !ctfx_call(NULL, 0, &is_error));
}

static void t_the_smallest_sufficient_buffer_works(ctest_t *t) {
    bool is_error = false;
    size_t need, cap;
    setup();
    CHECK(t, ctfx_call(NULL, 4096, &is_error));
    need = strlen(ctfx_text());
    cap = need + 1;
    CHECK(t, ctfx_call(NULL, cap, &is_error));
    CHECK(t, !ctfx_call(NULL, cap - 1, &is_error));
}

static void t_a_text_buffer_too_small_for_an_error_message_returns_false(ctest_t *t) {
    bool is_error = false;
    setup();
    CHECK(t, !ctfx_call("{\"brand\":\"Nobody\"}", 5, &is_error));
}

static void t_missing_calendar_is_a_tool_error(ctest_t *t) {
    caltool_ctx_t none = {NULL, 0};
    bool is_error = false;
    CHECK(t, ctfx_call_ctx(&none, &is_error));
    CHECK(t, is_error);
    CHECK_EQ_STR(t, ctfx_text(), "the calendar is not available");
    is_error = false;
    CHECK(t, ctfx_call_ctx(NULL, &is_error));
    CHECK(t, is_error);
}

static void t_the_table_has_one_tool_with_utc_in_its_description(ctest_t *t) {
    const mcp_tool_t *tool = &caltool_tools[0];
    core_str_t utc = core_str_from_cstr("UTC");
    core_str_t props = core_str_from_cstr("\"limit\"");
    core_str_t brand = core_str_from_cstr("\"brand\"");
    CHECK_EQ_U64(t, caltool_n_tools, 1);
    CHECK(t, core_str_eq(tool->name, core_str_from_cstr("list_upcoming_events")));
    CHECK(t, tool->title.len > 0);
    CHECK(t, core_str_find(tool->description, utc) != CORE_NPOS);
    CHECK(t, core_str_find(tool->input_schema, props) != CORE_NPOS);
    CHECK(t, core_str_find(tool->input_schema, brand) != CORE_NPOS);
    CHECK(t, tool->call != NULL);
}

static void t_the_input_schema_is_a_json_object_with_the_two_properties(ctest_t *t) {
    static char mem[8192];
    core_arena_t a;
    const json_value_t *root = NULL;
    const json_value_t *props;
    core_arena_init(&a, mem, sizeof mem);
    CHECK(t, json_parse(&a, caltool_tools[0].input_schema, NULL, &root, NULL) == JSON_OK);
    CHECK(t, ctfx_member_is(root, "type", "object"));
    props = ctfx_member(root, "properties");
    CHECK(t, ctfx_member_is(ctfx_member(props, "limit"), "type", "integer"));
    CHECK_EQ_I64(t, ctfx_member_int(ctfx_member(props, "limit"), "minimum"), 1);
    CHECK_EQ_I64(t, ctfx_member_int(ctfx_member(props, "limit"), "maximum"), 50);
    CHECK_EQ_I64(t, ctfx_member_int(ctfx_member(props, "limit"), "default"), 20);
    CHECK(t, ctfx_member_is(ctfx_member(props, "brand"), "type", "string"));
}

CTEST_SUITE("caltool_args", { "limit_zero_is_rejected", t_limit_zero_is_rejected },
            { "limit_fifty_one_is_rejected", t_limit_fifty_one_is_rejected },
            { "negative_limit_is_rejected", t_negative_limit_is_rejected },
            { "limit_given_as_a_string_is_rejected", t_limit_given_as_a_string_is_rejected },
            { "limit_with_a_fraction_is_rejected", t_limit_with_a_fraction_is_rejected },
            { "limit_null_and_bool_are_rejected", t_limit_null_and_bool_are_rejected },
            { "limits_one_and_fifty_are_accepted", t_limits_one_and_fifty_are_accepted },
            { "unknown_brand_is_a_tool_error", t_unknown_brand_is_a_tool_error },
            { "brand_that_is_not_a_string_is_a_tool_error", t_brand_that_is_not_a_string_is_a_tool_error },
            { "arguments_that_are_not_an_object_are_a_tool_error",
              t_arguments_that_are_not_an_object_are_a_tool_error },
            { "unknown_argument_is_a_tool_error", t_unknown_argument_is_a_tool_error },
            { "null_or_empty_arguments_are_accepted", t_null_or_empty_arguments_are_accepted },
            { "both_arguments_together_are_accepted", t_both_arguments_together_are_accepted },
            { "a_failing_call_leaves_nothing_but_the_message", t_a_failing_call_leaves_nothing_but_the_message },
            { "a_text_buffer_too_small_for_the_result_returns_false",
              t_a_text_buffer_too_small_for_the_result_returns_false },
            { "the_smallest_sufficient_buffer_works", t_the_smallest_sufficient_buffer_works },
            { "a_text_buffer_too_small_for_an_error_message_returns_false",
              t_a_text_buffer_too_small_for_an_error_message_returns_false },
            { "missing_calendar_is_a_tool_error", t_missing_calendar_is_a_tool_error },
            { "the_table_has_one_tool_with_utc_in_its_description",
              t_the_table_has_one_tool_with_utc_in_its_description },
            { "the_input_schema_is_a_json_object_with_the_two_properties",
              t_the_input_schema_is_a_json_object_with_the_two_properties })

#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "systems/demo_tally/counts/counts_ask/counts_ask.h"

static const char add_description[] =
    "Adds an amount to one of the sample's 64 counters and answers the new total. A counter stays from -5000 to "
    "5000; an addition that would leave that range is refused and changes nothing.";

static const char add_schema[] =
    "{\"type\":\"object\",\"properties\":{\"counter\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64,"
    "\"description\":\"Which counter, 1 to 64.\"},\"amount\":{\"type\":\"integer\",\"minimum\":-1000,\"maximum\":1000,"
    "\"description\":\"What to add, -1000 to 1000.\"}},\"required\":[\"counter\",\"amount\"],"
    "\"additionalProperties\":false}";

static const char show_schema[] =
    "{\"type\":\"object\",\"properties\":{\"counter\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64,"
    "\"description\":\"Which counter, 1 to 64.\"}},\"required\":[\"counter\"],\"additionalProperties\":false}";

static void t_the_tool_rows_pass_declare_table_check(ctest_t *test) {
    CHECK_EQ_I64(test, declare_table_check(&counts_ask_table), DECLARE_FINE);
}

static void t_the_table_holds_the_two_tools_and_nothing_else(ctest_t *test) {
    CHECK_EQ_U64(test, counts_ask_table.tool_count, 2);
    CHECK_EQ_U64(test, counts_ask_table.family_count, 0);
    CHECK_EQ_U64(test, counts_ask_table.action_count, 0);
    CHECK_EQ_U64(test, counts_ask_table.endpoint_count, 0);
    CHECK(test, counts_ask_table.server == NULL);
    CHECK(test, counts_ask_table.families == NULL);
    CHECK(test, counts_ask_table.actions == NULL);
    CHECK(test, counts_ask_table.endpoints == NULL);
}

static void t_the_tool_rows_are_5_6s_bytes(ctest_t *test) {
    const declare_tool *add = &counts_ask_table.tools[COUNTS_TOOL_ADD];
    const declare_tool *show = &counts_ask_table.tools[COUNTS_TOOL_SHOW];
    CHECK_EQ_STR(test, add->name, "counter_add");
    CHECK_EQ_STR(test, add->title, "Add to a counter");
    CHECK_EQ_STR(test, add->description, add_description);
    CHECK_EQ_STR(test, add->schema, add_schema);
    CHECK_EQ_U64(test, add->annotations, 0);
    CHECK_EQ_STR(test, show->name, "counter_show");
    CHECK_EQ_STR(test, show->title, "Show a counter");
    CHECK_EQ_STR(test, show->description, "Answers the total of one of the sample's 64 counters.");
    CHECK_EQ_STR(test, show->schema, show_schema);
    CHECK_EQ_U64(test, show->annotations, DECLARE_READ_ONLY);
}

static void t_the_show_annotations_are_read_only_alone(ctest_t *test) {
    CHECK_EQ_U64(test, counts_ask_table.tools[COUNTS_TOOL_SHOW].annotations, 1);
}

static void t_read_only_with_idempotent_would_fail_the_check_as_wire(ctest_t *test) {
    declare_tool rows[2] = {counts_ask_table.tools[0], counts_ask_table.tools[1]};
    declare_table copy = counts_ask_table;
    copy.tools = rows;
    rows[1].annotations = DECLARE_READ_ONLY | DECLARE_IDEMPOTENT;
    CHECK_EQ_I64(test, declare_table_check(&copy), DECLARE_E_WIRE);
}

static void t_the_tool_numbers_are_the_row_numbers(ctest_t *test) {
    CHECK_EQ_U64(test, COUNTS_TOOL_ADD, 0);
    CHECK_EQ_U64(test, COUNTS_TOOL_SHOW, 1);
    CHECK_EQ_U64(test, COUNTS_TOOL_COUNT, 2);
}

static void t_the_scratch_is_the_recommended_size(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(counts_ask_scratch), 266240);
    CHECK_EQ_U64(test, counts_ask_module.scratch_bytes, 266240);
    CHECK_EQ_U64(test, counts_ask_module.state_bytes, 0);
}

CTEST_SUITE("counts_ask_table",
            {"the_tool_rows_pass_declare_table_check", t_the_tool_rows_pass_declare_table_check},
            {"the_table_holds_the_two_tools_and_nothing_else", t_the_table_holds_the_two_tools_and_nothing_else},
            {"the_tool_rows_are_5_6s_bytes", t_the_tool_rows_are_5_6s_bytes},
            {"the_show_annotations_are_read_only_alone", t_the_show_annotations_are_read_only_alone},
            {"read_only_with_idempotent_would_fail_the_check_as_wire",
             t_read_only_with_idempotent_would_fail_the_check_as_wire},
            {"the_tool_numbers_are_the_row_numbers", t_the_tool_numbers_are_the_row_numbers},
            {"the_scratch_is_the_recommended_size", t_the_scratch_is_the_recommended_size})

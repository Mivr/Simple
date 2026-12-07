#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "tools/parity/golden/rows_labour.h"
#include "tools/parity/golden/rows_shifts.h"

enum { LINE_MAX_BYTES = 40000, SHIFT_TOOLS = 10, LABOUR_TOOLS = 7 };

typedef struct golden_rows {
    const unsigned char *bytes;
    size_t length;
} golden_rows;

static char decoded[LINE_MAX_BYTES];

static int hex_value(char digit) {
    if (digit >= '0' && digit <= '9') return digit - '0';
    return digit - 'a' + 10;
}

static size_t unescape(const char *text, size_t length) {
    size_t used = 0;
    for (size_t position = 0; position < length && used + 1 < sizeof decoded; used++) {
        if (text[position] != '\\') {
            decoded[used] = text[position++];
            continue;
        }
        if (text[position + 1] == 'x') {
            decoded[used] = (char)(hex_value(text[position + 2]) * 16 + hex_value(text[position + 3]));
            position += 4;
            continue;
        }
        decoded[used] = text[position + 1] == 'n' ? '\n' : text[position + 1] == 'r' ? '\r' : text[position + 1] == 't' ? '\t' : text[position + 1];
        position += 2;
    }
    decoded[used] = 0;
    return used;
}

static const char *golden_value(const golden_rows *rows, const char *key, size_t order, size_t *length) {
    size_t found = 0;
    size_t keylen = strlen(key);
    const char *text = (const char *)rows->bytes;
    for (size_t position = 0; position < rows->length;) {
        const char *end = memchr(text + position, '\n', rows->length - position);
        size_t line = (size_t)(end - (text + position));
        if (line > keylen && memcmp(text + position, key, keylen) == 0 && text[position + keylen] == ' ') {
            if (found++ == order) {
                *length = line - keylen - 1;
                return text + position + keylen + 1;
            }
        }
        position += line + 1;
    }
    return NULL;
}

static int same_text(const golden_rows *rows, const char *key, size_t order, const char *actual) {
    size_t length = 0;
    const char *value = golden_value(rows, key, order, &length);
    if (value == NULL) return 0;
    return unescape(value, length) == strlen(actual) && strcmp(decoded, actual) == 0;
}

static void check_row(ctest_t *test, const declare_tool *tool, const golden_rows *rows, size_t order) {
    size_t length = 0;
    const char *flags = golden_value(rows, "tool.flags", order, &length);
    CHECK(test, same_text(rows, "tool.name", order, tool->name));
    CHECK(test, same_text(rows, "tool.title", order, tool->title));
    CHECK(test, same_text(rows, "tool.description", order, tool->description));
    CHECK(test, same_text(rows, "tool.schema", order, tool->schema));
    CHECK(test, flags != NULL && length == 1);
    CHECK_EQ_I64(test, flags[0] - '0', tool->annotations);
}

static void t_the_table_holds_seventeen_tools_in_the_old_order(ctest_t *test) {
    CHECK_EQ_U64(test, staff_tool_table.tool_count, STAFF_TOOL_COUNT);
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_LIST_SHIFTS].name, "list_shifts");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_MY_SHIFTS].name, "my_shifts");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_ASSIGN_SHIFT].name, "assign_shift");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_UNASSIGN_SHIFT].name, "unassign_shift");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_ADD_SHIFT].name, "add_shift");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_REMOVE_SHIFT].name, "remove_shift");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_LIST_DEFAULT_SHIFTS].name, "list_default_shifts");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_SET_DEFAULT_SHIFTS].name, "set_default_shifts");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_LIST_POSITIONS].name, "list_positions");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_SET_POSITION].name, "set_position");
}

static void t_the_labour_tools_follow_the_shift_tools(ctest_t *test) {
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_LIST_CONTRACTS].name, "list_contracts");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_SET_CONTRACT].name, "set_contract");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_SET_ROLE].name, "set_role");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_GET_LABOUR_REPORT].name, "get_labour_report");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_GET_STAFF_COVERAGE].name, "get_staff_coverage");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_APPROVE_SCHEDULE].name, "approve_schedule");
    CHECK_EQ_STR(test, staff_tool_table.tools[STAFF_TOOL_EXPORT_SCHEDULE].name, "export_schedule");
}

static void t_tool_rows_equal_golden(ctest_t *test) {
    golden_rows shifts = {golden_rows_shifts, golden_rows_shifts_len};
    golden_rows labour = {golden_rows_labour, golden_rows_labour_len};
    for (size_t row = 0; row < SHIFT_TOOLS; row++) check_row(test, &staff_tool_table.tools[row], &shifts, row);
    for (size_t row = 0; row < LABOUR_TOOLS; row++) {
        check_row(test, &staff_tool_table.tools[SHIFT_TOOLS + row], &labour, row);
    }
}

static void t_the_golden_has_no_tool_beyond_these(ctest_t *test) {
    golden_rows shifts = {golden_rows_shifts, golden_rows_shifts_len};
    golden_rows labour = {golden_rows_labour, golden_rows_labour_len};
    size_t length = 0;
    CHECK(test, golden_value(&shifts, "tool.name", SHIFT_TOOLS - 1, &length) != NULL);
    CHECK(test, golden_value(&shifts, "tool.name", SHIFT_TOOLS, &length) == NULL);
    CHECK(test, golden_value(&labour, "tool.name", LABOUR_TOOLS - 1, &length) != NULL);
    CHECK(test, golden_value(&labour, "tool.name", LABOUR_TOOLS, &length) == NULL);
    CHECK_EQ_U64(test, SHIFT_TOOLS + LABOUR_TOOLS, STAFF_TOOLS);
}

static void t_the_row_count_enum_equals_the_table_count(ctest_t *test) {
    CHECK_EQ_U64(test, STAFF_TOOLS, staff_tool_table.tool_count);
    CHECK_EQ_U64(test, STAFF_TOOLS, STAFF_TOOL_COUNT);
    CHECK(test, staff_tool_table.tools == staff_tool_rows);
}

static void t_the_table_passes_the_declare_check(ctest_t *test) {
    CHECK_EQ_I64(test, declare_table_check(&staff_tool_table), DECLARE_FINE);
}

static void t_annotations_keep_the_marks_of_the_old_tools(ctest_t *test) {
    CHECK_EQ_U64(test, staff_tool_table.tools[STAFF_TOOL_LIST_SHIFTS].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, staff_tool_table.tools[STAFF_TOOL_ASSIGN_SHIFT].annotations, DECLARE_IDEMPOTENT);
    CHECK_EQ_U64(test, staff_tool_table.tools[STAFF_TOOL_UNASSIGN_SHIFT].annotations, DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT);
    CHECK_EQ_U64(test, staff_tool_table.tools[STAFF_TOOL_ADD_SHIFT].annotations, 0);
    CHECK_EQ_U64(test, staff_tool_table.tools[STAFF_TOOL_REMOVE_SHIFT].annotations, DECLARE_DESTRUCTIVE);
    CHECK_EQ_U64(test, staff_tool_table.tools[STAFF_TOOL_SET_ROLE].annotations, DECLARE_IDEMPOTENT);
    CHECK_EQ_U64(test, staff_tool_table.tools[STAFF_TOOL_APPROVE_SCHEDULE].annotations, 0);
}

static void t_the_table_holds_no_family_action_or_server_row(ctest_t *test) {
    CHECK_EQ_U64(test, staff_tool_table.family_count, 0);
    CHECK_EQ_U64(test, staff_tool_table.action_count, 0);
    CHECK_EQ_U64(test, staff_tool_table.endpoint_count, 0);
    CHECK(test, staff_tool_table.server == NULL);
}

CTEST_SUITE("staff_table",
            {"the_table_holds_seventeen_tools_in_the_old_order", t_the_table_holds_seventeen_tools_in_the_old_order},
            {"the_labour_tools_follow_the_shift_tools", t_the_labour_tools_follow_the_shift_tools},
            {"tool_rows_equal_golden", t_tool_rows_equal_golden},
            {"the_golden_has_no_tool_beyond_these", t_the_golden_has_no_tool_beyond_these},
            {"the_row_count_enum_equals_the_table_count", t_the_row_count_enum_equals_the_table_count},
            {"the_table_passes_the_declare_check", t_the_table_passes_the_declare_check},
            {"annotations_keep_the_marks_of_the_old_tools", t_annotations_keep_the_marks_of_the_old_tools},
            {"the_table_holds_no_family_action_or_server_row", t_the_table_holds_no_family_action_or_server_row})

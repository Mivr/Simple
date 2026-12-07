#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "tools/parity/golden/rows_calendar.h"

enum { VALUE_CAP = 2048 };

typedef struct golden_value {
    char bytes[VALUE_CAP];
    size_t length;
} golden_value;

typedef struct golden_tally {
    size_t tools;
    size_t fields;
    size_t wrong;
} golden_tally;

static int hex_digit(unsigned char letter) {
    if (letter >= '0' && letter <= '9') return letter - '0';
    if (letter >= 'a' && letter <= 'f') return letter - 'a' + 10;
    return letter >= 'A' && letter <= 'F' ? letter - 'A' + 10 : -1;
}

static bool hex_byte(const unsigned char *text, size_t length, size_t *position, char *byte) {
    int high = *position + 3 < length ? hex_digit(text[*position + 2]) : -1;
    int low = *position + 3 < length ? hex_digit(text[*position + 3]) : -1;
    if (high < 0 || low < 0) return false;
    *byte = (char)(high * 16 + low);
    *position += 4;
    return true;
}

static bool escape_byte(const unsigned char *text, size_t length, size_t *position, char *byte) {
    static const char letters[] = "nrt\\";
    static const char plain[] = "\n\r\t\\";
    unsigned char letter = *position + 1 < length ? text[*position + 1] : 0;
    const char *found = letter == 0 ? NULL : strchr(letters, letter);
    if (letter == 'x') return hex_byte(text, length, position, byte);
    if (found == NULL) return false;
    *byte = plain[found - letters];
    *position += 2;
    return true;
}

static bool unescape(const unsigned char *text, size_t length, golden_value *out) {
    size_t position = 0;
    out->length = 0;
    while (position < length) {
        char byte = (char)text[position];
        if (out->length >= VALUE_CAP) return false;
        if (byte == '\\') {
            if (!escape_byte(text, length, &position, &byte)) return false;
        } else {
            position++;
        }
        out->bytes[out->length++] = byte;
    }
    return true;
}

static bool equals_text(const golden_value *value, const char *expected) {
    return value->length == strlen(expected) && memcmp(value->bytes, expected, value->length) == 0;
}

static bool field_matches(const declare_tool *tool, const char *key, const golden_value *value) {
    if (strcmp(key, "tool.name") == 0) return equals_text(value, tool->name);
    if (strcmp(key, "tool.title") == 0) return equals_text(value, tool->title);
    if (strcmp(key, "tool.description") == 0) return equals_text(value, tool->description);
    if (strcmp(key, "tool.schema") == 0) return equals_text(value, tool->schema);
    return value->length == 1 && value->bytes[0] == (char)('0' + tool->annotations);
}

static void judge_line(golden_tally *tally, const char *key, const golden_value *value) {
    if (strcmp(key, "tool.order") == 0) {
        tally->tools++;
        return;
    }
    if (strncmp(key, "tool.", 5) != 0 || tally->tools == 0) return;
    tally->fields++;
    if (tally->tools > calendar_table.tool_count) tally->wrong++;
    else if (!field_matches(&calendar_table.tools[tally->tools - 1], key, value)) tally->wrong++;
}

static bool split_line(const unsigned char *line, size_t length, char *key, size_t *value_start) {
    size_t space = 0;
    while (space < length && line[space] != ' ') space++;
    if (space == length || space >= 31) return false;
    memcpy(key, line, space);
    key[space] = '\0';
    *value_start = space + 1;
    return true;
}

static golden_tally read_golden(void) {
    golden_tally tally = {0, 0, 0};
    static golden_value value;
    char key[32];
    size_t position = 0;
    while (position < golden_rows_calendar_len) {
        size_t start = position;
        size_t value_start = 0;
        while (position < golden_rows_calendar_len && golden_rows_calendar[position] != '\n') position++;
        size_t length = position - start;
        position++;
        if (!split_line(golden_rows_calendar + start, length, key, &value_start)) continue;
        if (!unescape(golden_rows_calendar + start + value_start, length - value_start, &value)) tally.wrong++;
        else judge_line(&tally, key, &value);
    }
    return tally;
}

static void t_tool_rows_equal_golden(ctest_t *test) {
    golden_tally tally = read_golden();
    CHECK_EQ_U64(test, tally.tools, 3);
    CHECK_EQ_U64(test, calendar_table.tool_count, 3);
    CHECK_EQ_U64(test, tally.fields, 15);
    CHECK_EQ_U64(test, tally.wrong, 0);
}

static void t_the_tool_rows_are_the_three_calendar_tools_in_golden_order(ctest_t *test) {
    CHECK_EQ_STR(test, calendar_table.tools[0].name, "list_upcoming_events");
    CHECK_EQ_STR(test, calendar_table.tools[1].name, "find_events");
    CHECK_EQ_STR(test, calendar_table.tools[2].name, "list_series");
    for (uint16_t index = 0; index < calendar_table.tool_count; index++)
        CHECK_EQ_U64(test, calendar_table.tools[index].annotations, DECLARE_READ_ONLY);
}

static void t_the_tool_count_enum_equals_the_table_count(ctest_t *test) {
    CHECK_EQ_U64(test, CALENDAR_TOOLS, calendar_table.tool_count);
    CHECK(test, calendar_table.tools == calendar_rows);
}

static void t_the_table_holds_tool_rows_only(ctest_t *test) {
    CHECK(test, calendar_table.families == NULL);
    CHECK(test, calendar_table.actions == NULL);
    CHECK(test, calendar_table.server == NULL);
    CHECK(test, calendar_table.endpoints == NULL);
    CHECK_EQ_U64(test, calendar_table.family_count, 0);
    CHECK_EQ_U64(test, calendar_table.action_count, 0);
    CHECK_EQ_U64(test, calendar_table.endpoint_count, 0);
}

static void t_the_tool_rows_pass_declare_table_check(ctest_t *test) {
    CHECK_EQ_I64(test, declare_table_check(&calendar_table), DECLARE_FINE);
}

static void t_a_changed_byte_would_be_found_by_the_comparison(ctest_t *test) {
    static golden_value value;
    value.length = 4;
    memcpy(value.bytes, "Find", 4);
    CHECK(test, !field_matches(&calendar_table.tools[1], "tool.title", &value));
    memcpy(value.bytes, "Find events", 11);
    value.length = 11;
    CHECK(test, field_matches(&calendar_table.tools[1], "tool.title", &value));
    value.bytes[3] = 'D';
    CHECK(test, !field_matches(&calendar_table.tools[1], "tool.title", &value));
}

CTEST_SUITE("calendar_table",
            {"tool_rows_equal_golden", t_tool_rows_equal_golden},
            {"the_tool_rows_are_the_three_calendar_tools_in_golden_order",
             t_the_tool_rows_are_the_three_calendar_tools_in_golden_order},
            {"the_tool_count_enum_equals_the_table_count", t_the_tool_count_enum_equals_the_table_count},
            {"the_table_holds_tool_rows_only", t_the_table_holds_tool_rows_only},
            {"the_tool_rows_pass_declare_table_check", t_the_tool_rows_pass_declare_table_check},
            {"a_changed_byte_would_be_found_by_the_comparison", t_a_changed_byte_would_be_found_by_the_comparison})

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "tools/parity/golden/rows_cash.h"
#include "tools/parity/golden/rows_money.h"

enum { VALUE_CAP = 4096 };

typedef struct golden_value {
    char bytes[VALUE_CAP];
    size_t length;
} golden_value;

typedef struct golden_tally {
    uint16_t first;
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
    size_t index;
    if (strcmp(key, "tool.order") == 0) {
        tally->tools++;
        return;
    }
    if (strncmp(key, "tool.", 5) != 0 || tally->tools == 0) return;
    tally->fields++;
    index = tally->first + tally->tools - 1;
    if (index >= money_table.tool_count) tally->wrong++;
    else if (!field_matches(&money_table.tools[index], key, value)) tally->wrong++;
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

static golden_tally read_golden(const unsigned char *text, size_t text_length, uint16_t first) {
    golden_tally tally = {first, 0, 0, 0};
    static golden_value value;
    char key[32];
    size_t position = 0;
    while (position < text_length) {
        size_t start = position;
        size_t value_start = 0;
        while (position < text_length && text[position] != '\n') position++;
        size_t length = position - start;
        position++;
        if (!split_line(text + start, length, key, &value_start)) continue;
        if (!unescape(text + start + value_start, length - value_start, &value)) tally.wrong++;
        else judge_line(&tally, key, &value);
    }
    return tally;
}

static void t_tool_rows_equal_golden(ctest_t *test) {
    golden_tally money = read_golden(golden_rows_money, golden_rows_money_len, MONEY_TOOL_GET_NIGHT_INCOME);
    golden_tally cash = read_golden(golden_rows_cash, golden_rows_cash_len, MONEY_TOOLS_OF_MONEY);
    CHECK_EQ_U64(test, money.tools, MONEY_TOOLS_OF_MONEY);
    CHECK_EQ_U64(test, money.fields, 5 * MONEY_TOOLS_OF_MONEY);
    CHECK_EQ_U64(test, money.wrong, 0);
    CHECK_EQ_U64(test, cash.tools, MONEY_TOOLS - MONEY_TOOLS_OF_MONEY);
    CHECK_EQ_U64(test, cash.fields, 5 * (MONEY_TOOLS - MONEY_TOOLS_OF_MONEY));
    CHECK_EQ_U64(test, cash.wrong, 0);
    CHECK_EQ_U64(test, money_table.tool_count, money.tools + cash.tools);
}

static void t_the_tool_rows_are_money_then_cash_in_golden_order(ctest_t *test) {
    static const char *const names[] = {"get_night_income", "list_income", "set_night_forecast", "list_cash_ledger",
                                        "get_cash_balance", "get_cash_summary", "list_cash_counts", "add_cash_entry",
                                        "void_cash_entry", "record_cash_count", "book_till_cash"};
    CHECK_EQ_U64(test, money_table.tool_count, 11);
    for (uint16_t index = 0; index < 11 && index < money_table.tool_count; index++)
        CHECK_EQ_STR(test, money_table.tools[index].name, names[index]);
    CHECK_EQ_STR(test, money_table.tools[MONEY_TOOL_BOOK_TILL_CASH].name, "book_till_cash");
    CHECK_EQ_STR(test, money_table.tools[MONEY_TOOL_SET_NIGHT_FORECAST].name, "set_night_forecast");
    CHECK_EQ_STR(test, money_table.tools[MONEY_TOOL_ADD_CASH_ENTRY].name, "add_cash_entry");
    CHECK_EQ_STR(test, money_table.tools[MONEY_TOOL_VOID_CASH_ENTRY].name, "void_cash_entry");
    CHECK_EQ_STR(test, money_table.tools[MONEY_TOOL_RECORD_CASH_COUNT].name, "record_cash_count");
}

static void t_the_tool_count_enum_equals_the_table_count(ctest_t *test) {
    CHECK_EQ_U64(test, MONEY_TOOLS, money_table.tool_count);
    CHECK(test, money_table.tools == money_rows);
}

static void t_the_table_holds_tool_rows_only(ctest_t *test) {
    CHECK(test, money_table.families == NULL);
    CHECK(test, money_table.actions == NULL);
    CHECK(test, money_table.server == NULL);
    CHECK(test, money_table.endpoints == NULL);
    CHECK_EQ_U64(test, money_table.family_count, 0);
    CHECK_EQ_U64(test, money_table.action_count, 0);
    CHECK_EQ_U64(test, money_table.endpoint_count, 0);
}

static void t_the_tool_rows_pass_declare_table_check(ctest_t *test) {
    CHECK_EQ_I64(test, declare_table_check(&money_table), DECLARE_FINE);
}

static void t_a_changed_byte_would_be_found_by_the_comparison(ctest_t *test) {
    static golden_value value;
    const declare_tool *tool = &money_table.tools[MONEY_TOOL_BOOK_TILL_CASH];
    value.length = strlen(tool->name);
    memcpy(value.bytes, tool->name, value.length);
    CHECK(test, field_matches(tool, "tool.name", &value));
    value.bytes[0] = 'B';
    CHECK(test, !field_matches(tool, "tool.name", &value));
    value.length = 1;
    value.bytes[0] = '0';
    CHECK(test, field_matches(tool, "tool.flags", &value));
    value.bytes[0] = '1';
    CHECK(test, !field_matches(tool, "tool.flags", &value));
}

CTEST_SUITE("money_table",
            {"tool_rows_equal_golden", t_tool_rows_equal_golden},
            {"the_tool_rows_are_money_then_cash_in_golden_order", t_the_tool_rows_are_money_then_cash_in_golden_order},
            {"the_tool_count_enum_equals_the_table_count", t_the_tool_count_enum_equals_the_table_count},
            {"the_table_holds_tool_rows_only", t_the_table_holds_tool_rows_only},
            {"the_tool_rows_pass_declare_table_check", t_the_tool_rows_pass_declare_table_check},
            {"a_changed_byte_would_be_found_by_the_comparison", t_a_changed_byte_would_be_found_by_the_comparison})

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "tools/parity/golden/rows_invoices.h"

enum { VALUE_CAP = 4096, KEY_CAP = 32 };

typedef struct golden_value {
    char bytes[VALUE_CAP];
    size_t length;
} golden_value;

typedef struct golden_tally {
    size_t tools;
    size_t fields;
    size_t wrong;
    uint16_t first;
} golden_tally;

typedef struct golden_file {
    const unsigned char *text;
    size_t length;
} golden_file;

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
    size_t row = tally->first + tally->tools - 1;
    if (strcmp(key, "tool.order") == 0) {
        tally->tools++;
        return;
    }
    if (strncmp(key, "tool.", 5) != 0 || tally->tools == 0) return;
    tally->fields++;
    if (row >= invoices_table.tool_count) tally->wrong++;
    else if (!field_matches(&invoices_table.tools[row], key, value)) tally->wrong++;
}

static bool split_line(const unsigned char *line, size_t length, char *key, size_t *value_start) {
    size_t space = 0;
    while (space < length && line[space] != ' ') space++;
    if (space == length || space >= KEY_CAP - 1) return false;
    memcpy(key, line, space);
    key[space] = '\0';
    *value_start = space + 1;
    return true;
}

static golden_tally read_golden(golden_file file, uint16_t first) {
    golden_tally tally = {0, 0, 0, first};
    static golden_value value;
    char key[KEY_CAP];
    size_t position = 0;
    while (position < file.length) {
        size_t start = position;
        size_t value_start = 0;
        while (position < file.length && file.text[position] != '\n') position++;
        size_t length = position - start;
        position++;
        if (!split_line(file.text + start, length, key, &value_start)) continue;
        if (!unescape(file.text + start + value_start, length - value_start, &value)) tally.wrong++;
        else judge_line(&tally, key, &value);
    }
    return tally;
}

static void t_tool_rows_equal_golden_invoices(ctest_t *test) {
    golden_file file = {golden_rows_invoices, golden_rows_invoices_len};
    golden_tally tally = read_golden(file, 0);
    CHECK_EQ_U64(test, tally.tools, INVOICES_TOOLS);
    CHECK_EQ_U64(test, tally.fields, 5 * INVOICES_TOOLS);
    CHECK_EQ_U64(test, tally.wrong, 0);
}

static void t_the_nine_invoices_tools_come_in_toolset_order(ctest_t *test) {
    CHECK_EQ_STR(test, invoices_table.tools[0].name, "submit_invoice_file");
    CHECK_EQ_STR(test, invoices_table.tools[1].name, "list_invoice_files_to_read");
    CHECK_EQ_STR(test, invoices_table.tools[2].name, "submit_invoice_reading");
    CHECK_EQ_STR(test, invoices_table.tools[3].name, "list_invoices");
    CHECK_EQ_STR(test, invoices_table.tools[4].name, "get_invoice");
    CHECK_EQ_STR(test, invoices_table.tools[5].name, "correct_invoice");
    CHECK_EQ_STR(test, invoices_table.tools[6].name, "link_invoice_payment");
    CHECK_EQ_STR(test, invoices_table.tools[7].name, "unlink_invoice_payment");
    CHECK_EQ_STR(test, invoices_table.tools[8].name, "mark_not_an_invoice");
}

static void t_annotations_follow_the_old_flags(ctest_t *test) {
    CHECK_EQ_U64(test, invoices_table.tools[0].annotations, DECLARE_IDEMPOTENT);
    CHECK_EQ_U64(test, invoices_table.tools[1].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, invoices_table.tools[2].annotations, DECLARE_IDEMPOTENT);
    CHECK_EQ_U64(test, invoices_table.tools[3].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, invoices_table.tools[4].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, invoices_table.tools[5].annotations, 0);
    CHECK_EQ_U64(test, invoices_table.tools[6].annotations, 0);
    CHECK_EQ_U64(test, invoices_table.tools[7].annotations, DECLARE_DESTRUCTIVE);
    CHECK_EQ_U64(test, invoices_table.tools[8].annotations, DECLARE_DESTRUCTIVE);
}

static void t_the_tool_count_enum_equals_the_table_count(ctest_t *test) {
    CHECK_EQ_U64(test, INVOICES_TOOLS, invoices_table.tool_count);
    CHECK(test, invoices_table.tools == invoices_rows);
}

static void t_the_table_holds_tool_rows_only(ctest_t *test) {
    CHECK(test, invoices_table.families == NULL);
    CHECK(test, invoices_table.actions == NULL);
    CHECK(test, invoices_table.server == NULL);
    CHECK(test, invoices_table.endpoints == NULL);
    CHECK_EQ_U64(test, invoices_table.family_count, 0);
    CHECK_EQ_U64(test, invoices_table.action_count, 0);
    CHECK_EQ_U64(test, invoices_table.endpoint_count, 0);
}

static void t_the_tool_rows_pass_declare_table_check(ctest_t *test) {
    CHECK_EQ_I64(test, declare_table_check(&invoices_table), DECLARE_FINE);
}

static void t_a_changed_byte_would_be_found_by_the_comparison(ctest_t *test) {
    static golden_value value;
    value.length = 13;
    memcpy(value.bytes, "Correct an in", 13);
    CHECK(test, !field_matches(&invoices_table.tools[5], "tool.title", &value));
    memcpy(value.bytes, "Correct an invoice", 18);
    value.length = 18;
    CHECK(test, field_matches(&invoices_table.tools[5], "tool.title", &value));
    value.bytes[0] = 'c';
    CHECK(test, !field_matches(&invoices_table.tools[5], "tool.title", &value));
}

CTEST_SUITE("invoices_table",
            {"tool_rows_equal_golden_invoices", t_tool_rows_equal_golden_invoices},
            {"the_nine_invoices_tools_come_in_toolset_order", t_the_nine_invoices_tools_come_in_toolset_order},
            {"annotations_follow_the_old_flags",
             t_annotations_follow_the_old_flags},
            {"the_tool_count_enum_equals_the_table_count", t_the_tool_count_enum_equals_the_table_count},
            {"the_table_holds_tool_rows_only", t_the_table_holds_tool_rows_only},
            {"the_tool_rows_pass_declare_table_check", t_the_tool_rows_pass_declare_table_check},
            {"a_changed_byte_would_be_found_by_the_comparison", t_a_changed_byte_would_be_found_by_the_comparison})

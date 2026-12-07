#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "tools/parity/golden/rows_pos.h"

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
    if (index >= pos_table.tool_count) tally->wrong++;
    else if (!field_matches(&pos_table.tools[index], key, value)) tally->wrong++;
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
    golden_tally pos = read_golden(golden_rows_pos, golden_rows_pos_len, POS_TOOL_LIST_PRODUCTS);
    CHECK_EQ_U64(test, pos.tools, POS_TOOLS);
    CHECK_EQ_U64(test, pos.fields, 5 * POS_TOOLS);
    CHECK_EQ_U64(test, pos.wrong, 0);
    CHECK_EQ_U64(test, pos_table.tool_count, pos.tools);
}

static void t_the_tool_rows_are_the_ten_of_postool_in_golden_order(ctest_t *test) {
    static const char *const names[] = {"list_products", "list_categories", "add_product", "update_product",
                                        "remove_product", "restore_product", "get_product_change", "add_category",
                                        "update_category", "remove_category"};
    CHECK_EQ_U64(test, pos_table.tool_count, 10);
    for (uint16_t index = 0; index < 10 && index < pos_table.tool_count; index++)
        CHECK_EQ_STR(test, pos_table.tools[index].name, names[index]);
    CHECK_EQ_STR(test, pos_table.tools[POS_TOOL_LIST_PRODUCTS].name, "list_products");
    CHECK_EQ_STR(test, pos_table.tools[POS_TOOL_LIST_CATEGORIES].name, "list_categories");
    CHECK_EQ_STR(test, pos_table.tools[POS_TOOL_ADD_PRODUCT].name, "add_product");
    CHECK_EQ_STR(test, pos_table.tools[POS_TOOL_UPDATE_PRODUCT].name, "update_product");
    CHECK_EQ_STR(test, pos_table.tools[POS_TOOL_REMOVE_PRODUCT].name, "remove_product");
    CHECK_EQ_STR(test, pos_table.tools[POS_TOOL_RESTORE_PRODUCT].name, "restore_product");
    CHECK_EQ_STR(test, pos_table.tools[POS_TOOL_GET_PRODUCT_CHANGE].name, "get_product_change");
    CHECK_EQ_STR(test, pos_table.tools[POS_TOOL_ADD_CATEGORY].name, "add_category");
    CHECK_EQ_STR(test, pos_table.tools[POS_TOOL_UPDATE_CATEGORY].name, "update_category");
    CHECK_EQ_STR(test, pos_table.tools[POS_TOOL_REMOVE_CATEGORY].name, "remove_category");
}

static void t_the_annotations_are_the_old_flags(ctest_t *test) {
    CHECK_EQ_U64(test, pos_table.tools[POS_TOOL_LIST_PRODUCTS].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, pos_table.tools[POS_TOOL_LIST_CATEGORIES].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, pos_table.tools[POS_TOOL_ADD_PRODUCT].annotations, 0);
    CHECK_EQ_U64(test, pos_table.tools[POS_TOOL_UPDATE_PRODUCT].annotations, DECLARE_IDEMPOTENT);
    CHECK_EQ_U64(test, pos_table.tools[POS_TOOL_REMOVE_PRODUCT].annotations, DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT);
    CHECK_EQ_U64(test, pos_table.tools[POS_TOOL_RESTORE_PRODUCT].annotations, DECLARE_IDEMPOTENT);
    CHECK_EQ_U64(test, pos_table.tools[POS_TOOL_GET_PRODUCT_CHANGE].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, pos_table.tools[POS_TOOL_ADD_CATEGORY].annotations, 0);
    CHECK_EQ_U64(test, pos_table.tools[POS_TOOL_UPDATE_CATEGORY].annotations, DECLARE_IDEMPOTENT);
    CHECK_EQ_U64(test, pos_table.tools[POS_TOOL_REMOVE_CATEGORY].annotations, DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT);
}

static void t_the_tool_count_enum_equals_the_table_count(ctest_t *test) {
    CHECK_EQ_U64(test, POS_TOOLS, pos_table.tool_count);
    CHECK(test, pos_table.tools == pos_rows);
}

static void t_the_table_holds_tool_rows_only(ctest_t *test) {
    CHECK(test, pos_table.families == NULL);
    CHECK(test, pos_table.actions == NULL);
    CHECK(test, pos_table.server == NULL);
    CHECK(test, pos_table.endpoints == NULL);
    CHECK_EQ_U64(test, pos_table.family_count, 0);
    CHECK_EQ_U64(test, pos_table.action_count, 0);
    CHECK_EQ_U64(test, pos_table.endpoint_count, 0);
}

static void t_the_tool_rows_pass_declare_table_check(ctest_t *test) {
    CHECK_EQ_I64(test, declare_table_check(&pos_table), DECLARE_FINE);
}

static void t_the_cyrillic_words_of_remove_category_are_stored_as_utf8(ctest_t *test) {
    const char *text = pos_table.tools[POS_TOOL_REMOVE_CATEGORY].description;
    const char *found = strstr(text, "\xd0\xa1\xd1\x82\xd0\xbe\xd0\xba\xd0\xb8");
    CHECK(test, found != NULL);
    CHECK(test, strstr(text, "back office (") != NULL);
}

static void t_a_changed_byte_would_be_found_by_the_comparison(ctest_t *test) {
    static golden_value value;
    const declare_tool *tool = &pos_table.tools[POS_TOOL_REMOVE_PRODUCT];
    value.length = strlen(tool->name);
    memcpy(value.bytes, tool->name, value.length);
    CHECK(test, field_matches(tool, "tool.name", &value));
    value.bytes[0] = 'R';
    CHECK(test, !field_matches(tool, "tool.name", &value));
    value.length = 1;
    value.bytes[0] = '6';
    CHECK(test, field_matches(tool, "tool.flags", &value));
    value.bytes[0] = '4';
    CHECK(test, !field_matches(tool, "tool.flags", &value));
}

CTEST_SUITE("pos_table",
            {"tool_rows_equal_golden", t_tool_rows_equal_golden},
            {"the_tool_rows_are_the_ten_of_postool_in_golden_order", t_the_tool_rows_are_the_ten_of_postool_in_golden_order},
            {"the_annotations_are_the_old_flags", t_the_annotations_are_the_old_flags},
            {"the_tool_count_enum_equals_the_table_count", t_the_tool_count_enum_equals_the_table_count},
            {"the_table_holds_tool_rows_only", t_the_table_holds_tool_rows_only},
            {"the_tool_rows_pass_declare_table_check", t_the_tool_rows_pass_declare_table_check},
            {"the_cyrillic_words_of_remove_category_are_stored_as_utf8",
             t_the_cyrillic_words_of_remove_category_are_stored_as_utf8},
            {"a_changed_byte_would_be_found_by_the_comparison", t_a_changed_byte_would_be_found_by_the_comparison})

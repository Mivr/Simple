#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/catalog/reservations_tools.h"
#include "tools/parity/golden/rows_reservations.h"

enum { LINE_MAX_BYTES = 40000 };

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

static const char *golden_value(const char *key, size_t order, size_t *length) {
    size_t found = 0;
    size_t keylen = strlen(key);
    const char *text = (const char *)golden_rows_reservations;
    for (size_t position = 0; position < golden_rows_reservations_len;) {
        const char *end = memchr(text + position, '\n', golden_rows_reservations_len - position);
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

static int same_text(const char *key, size_t order, const char *actual) {
    size_t length = 0;
    const char *value = golden_value(key, order, &length);
    if (value == NULL) return 0;
    return unescape(value, length) == strlen(actual) && strcmp(decoded, actual) == 0;
}

static void t_the_table_holds_six_tools_in_the_old_order(ctest_t *test) {
    CHECK_EQ_U64(test, reservations_tool_table.tool_count, RESERVATIONS_TOOL_COUNT);
    CHECK_EQ_STR(test, reservations_tool_table.tools[RESERVATIONS_TOOL_LIST].name, "list_reservations");
    CHECK_EQ_STR(test, reservations_tool_table.tools[RESERVATIONS_TOOL_GET].name, "get_reservation");
    CHECK_EQ_STR(test, reservations_tool_table.tools[RESERVATIONS_TOOL_UPDATE].name, "update_reservation");
    CHECK_EQ_STR(test, reservations_tool_table.tools[RESERVATIONS_TOOL_CANCEL].name, "cancel_reservation");
    CHECK_EQ_STR(test, reservations_tool_table.tools[RESERVATIONS_TOOL_REINSTATE].name, "reinstate_reservation");
    CHECK_EQ_STR(test, reservations_tool_table.tools[RESERVATIONS_TOOL_BOOK].name, "book_reservation");
}

static void t_tool_rows_equal_golden(ctest_t *test) {
    for (size_t row = 0; row < reservations_tool_table.tool_count; row++) {
        const declare_tool *tool = &reservations_tool_table.tools[row];
        size_t length = 0;
        CHECK(test, same_text("tool.name", row, tool->name));
        CHECK(test, same_text("tool.title", row, tool->title));
        CHECK(test, same_text("tool.description", row, tool->description));
        CHECK(test, same_text("tool.schema", row, tool->schema));
        CHECK(test, golden_value("tool.flags", row, &length) != NULL);
        CHECK_EQ_I64(test, golden_value("tool.flags", row, &length)[0] - '0', tool->annotations);
    }
}

static void t_the_golden_has_no_seventh_tool(ctest_t *test) {
    size_t length = 0;
    CHECK(test, golden_value("tool.name", reservations_tool_table.tool_count - 1, &length) != NULL);
    CHECK(test, golden_value("tool.name", reservations_tool_table.tool_count, &length) == NULL);
}

static void t_the_row_count_enum_equals_the_table_count(ctest_t *test) {
    CHECK_EQ_U64(test, RESERVATIONS_TOOLS, reservations_tool_table.tool_count);
    CHECK_EQ_U64(test, RESERVATIONS_TOOLS, RESERVATIONS_TOOL_COUNT);
    CHECK(test, reservations_tool_table.tools == reservations_tool_rows);
}

static void t_the_table_passes_the_declare_check(ctest_t *test) {
    CHECK_EQ_I64(test, declare_table_check(&reservations_tool_table), DECLARE_FINE);
}

static void t_annotations_keep_the_read_only_and_destructive_marks(ctest_t *test) {
    CHECK_EQ_U64(test, reservations_tool_table.tools[RESERVATIONS_TOOL_LIST].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, reservations_tool_table.tools[RESERVATIONS_TOOL_GET].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, reservations_tool_table.tools[RESERVATIONS_TOOL_UPDATE].annotations, 0);
    CHECK_EQ_U64(test, reservations_tool_table.tools[RESERVATIONS_TOOL_CANCEL].annotations, DECLARE_DESTRUCTIVE);
    CHECK_EQ_U64(test, reservations_tool_table.tools[RESERVATIONS_TOOL_REINSTATE].annotations, 0);
    CHECK_EQ_U64(test, reservations_tool_table.tools[RESERVATIONS_TOOL_BOOK].annotations, 0);
}

static void t_the_table_holds_no_family_action_or_server_row(ctest_t *test) {
    CHECK_EQ_U64(test, reservations_tool_table.family_count, 0);
    CHECK_EQ_U64(test, reservations_tool_table.action_count, 0);
    CHECK_EQ_U64(test, reservations_tool_table.endpoint_count, 0);
    CHECK(test, reservations_tool_table.server == NULL);
}

CTEST_SUITE("reservations_table",
            {"the_table_holds_six_tools_in_the_old_order", t_the_table_holds_six_tools_in_the_old_order},
            {"tool_rows_equal_golden", t_tool_rows_equal_golden},
            {"the_golden_has_no_seventh_tool", t_the_golden_has_no_seventh_tool},
            {"the_row_count_enum_equals_the_table_count", t_the_row_count_enum_equals_the_table_count},
            {"the_table_passes_the_declare_check", t_the_table_passes_the_declare_check},
            {"annotations_keep_the_read_only_and_destructive_marks", t_annotations_keep_the_read_only_and_destructive_marks},
            {"the_table_holds_no_family_action_or_server_row", t_the_table_holds_no_family_action_or_server_row})

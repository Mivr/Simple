#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "tools/parity/golden/rows_people.h"

enum { BLOCK_BYTES = 16384 };

static size_t escape(const char *text, char *line, size_t cap) {
    size_t used = 0;
    for (size_t index = 0; text[index] != '\0' && used + 5 < cap; index++) {
        unsigned char byte = (unsigned char)text[index];
        if (byte == '\\') used += (size_t)snprintf(line + used, cap - used, "\\\\");
        else if (byte == '\n') used += (size_t)snprintf(line + used, cap - used, "\\n");
        else if (byte == '\r') used += (size_t)snprintf(line + used, cap - used, "\\r");
        else if (byte == '\t') used += (size_t)snprintf(line + used, cap - used, "\\t");
        else if (byte < 0x20 || byte == 0x7f) used += (size_t)snprintf(line + used, cap - used, "\\x%02X", byte);
        else line[used++] = (char)byte;
    }
    line[used] = '\0';
    return used;
}

static size_t add_line(char *block, size_t used, const char *key, const char *text) {
    used += (size_t)snprintf(block + used, BLOCK_BYTES - used, "%s ", key);
    used += escape(text, block + used, BLOCK_BYTES - used);
    block[used++] = '\n';
    block[used] = '\0';
    return used;
}

static size_t golden_block(unsigned order, const declare_tool *tool, char *block) {
    char number[16];
    size_t used = (size_t)snprintf(block, BLOCK_BYTES, "tool.order %u\n", order);
    used = add_line(block, used, "tool.name", tool->name);
    used = add_line(block, used, "tool.title", tool->title);
    used = add_line(block, used, "tool.description", tool->description);
    used = add_line(block, used, "tool.schema", tool->schema);
    snprintf(number, sizeof number, "%u", (unsigned)tool->annotations);
    return add_line(block, used, "tool.flags", number);
}

static size_t count_found(const char *needle, size_t length) {
    size_t found = 0;
    for (size_t position = 0; position + length <= golden_rows_people_len; position++)
        if (memcmp(golden_rows_people + position, needle, length) == 0) found++;
    return found;
}

static void t_tool_rows_equal_golden(ctest_t *test) {
    static char block[BLOCK_BYTES];
    CHECK_EQ_U64(test, people_table.tool_count, count_found("tool.order ", 11));
    for (uint16_t index = 0; index < people_table.tool_count; index++) {
        size_t length = golden_block(index, &people_table.tools[index], block);
        CHECK_EQ_U64(test, count_found(block, length), 1);
    }
}

static void t_a_changed_row_is_not_found_in_the_golden(ctest_t *test) {
    static char block[BLOCK_BYTES];
    declare_tool changed = people_table.tools[PEOPLE_TOOL_ADD];
    size_t length;
    changed.title = "Add a person.";
    length = golden_block(PEOPLE_TOOL_ADD, &changed, block);
    CHECK_EQ_U64(test, count_found(block, length), 0);
    changed = people_table.tools[PEOPLE_TOOL_ADD];
    changed.annotations = DECLARE_READ_ONLY;
    length = golden_block(PEOPLE_TOOL_ADD, &changed, block);
    CHECK_EQ_U64(test, count_found(block, length), 0);
}

static void t_the_tool_indexes_name_the_four_tools(ctest_t *test) {
    CHECK_EQ_STR(test, people_table.tools[PEOPLE_TOOL_LIST].name, "list_people");
    CHECK_EQ_STR(test, people_table.tools[PEOPLE_TOOL_ADD].name, "add_person");
    CHECK_EQ_STR(test, people_table.tools[PEOPLE_TOOL_UPDATE].name, "update_person");
    CHECK_EQ_STR(test, people_table.tools[PEOPLE_TOOL_REMOVE].name, "remove_person");
    CHECK_EQ_U64(test, PEOPLE_TOOL_COUNT, people_table.tool_count);
}

static void t_people_tools_equals_the_table_count(ctest_t *test) {
    CHECK_EQ_U64(test, PEOPLE_TOOLS, people_table.tool_count);
    CHECK(test, people_table.tools == people_rows);
    CHECK_EQ_U64(test, PEOPLE_TOOLS, PEOPLE_TOOL_COUNT);
}

static void t_the_tool_rows_pass_declare_table_check(ctest_t *test) {
    CHECK_EQ_I64(test, declare_table_check(&people_table), DECLARE_FINE);
}

static void t_the_table_holds_tools_and_nothing_else(ctest_t *test) {
    CHECK_EQ_U64(test, people_table.family_count, 0);
    CHECK_EQ_U64(test, people_table.action_count, 0);
    CHECK_EQ_U64(test, people_table.endpoint_count, 0);
    CHECK(test, people_table.server == NULL);
    CHECK(test, people_table.families == NULL);
    CHECK(test, people_table.actions == NULL);
    CHECK(test, people_table.endpoints == NULL);
}

static void t_the_annotations_are_the_old_flags(ctest_t *test) {
    CHECK_EQ_U64(test, people_table.tools[PEOPLE_TOOL_LIST].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, people_table.tools[PEOPLE_TOOL_ADD].annotations, 0);
    CHECK_EQ_U64(test, people_table.tools[PEOPLE_TOOL_UPDATE].annotations, DECLARE_IDEMPOTENT);
    CHECK_EQ_U64(test, people_table.tools[PEOPLE_TOOL_REMOVE].annotations, DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT);
}

CTEST_SUITE("people_table",
            {"tool_rows_equal_golden", t_tool_rows_equal_golden},
            {"a_changed_row_is_not_found_in_the_golden", t_a_changed_row_is_not_found_in_the_golden},
            {"the_tool_indexes_name_the_four_tools", t_the_tool_indexes_name_the_four_tools},
            {"people_tools_equals_the_table_count", t_people_tools_equals_the_table_count},
            {"the_tool_rows_pass_declare_table_check", t_the_tool_rows_pass_declare_table_check},
            {"the_table_holds_tools_and_nothing_else", t_the_table_holds_tools_and_nothing_else},
            {"the_annotations_are_the_old_flags", t_the_annotations_are_the_old_flags})

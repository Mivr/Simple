#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/loggen/loggen.h"
#include "tools/parity/golden/rows_bank.h"
#include "tools/parity/golden/rows_books.h"
#include "tools/parity/golden/rows_calendar.h"
#include "tools/parity/golden/rows_cash.h"
#include "tools/parity/golden/rows_feedback.h"
#include "tools/parity/golden/rows_invoices.h"
#include "tools/parity/golden/rows_labour.h"
#include "tools/parity/golden/rows_money.h"
#include "tools/parity/golden/rows_monthend.h"
#include "tools/parity/golden/rows_notifications.h"
#include "tools/parity/golden/rows_people.h"
#include "tools/parity/golden/rows_pos.h"
#include "tools/parity/golden/rows_reservations.h"
#include "tools/parity/golden/rows_shifts.h"
#include "tools/parity/golden/rows_sync.h"

enum { ROW_FILES = 15, FORM_BYTES = 80, FORMS_MAX = 128, TOOLS_MAX = 160, WRITE_TOOLS = 58, FILE_ROOM = LOGGEN_FILE_BYTES + 1, LINE_BYTES = 512 };

typedef struct row_file {
    const unsigned char *bytes;
    const size_t *length;
} row_file;

typedef struct tool_row {
    char name[FORM_BYTES];
    unsigned flags;
} tool_row;

typedef struct action_row {
    char form[FORM_BYTES];
    char tool[FORM_BYTES];
} action_row;

static const row_file row_files[ROW_FILES] = {
    {golden_rows_bank, &golden_rows_bank_len},         {golden_rows_books, &golden_rows_books_len},
    {golden_rows_calendar, &golden_rows_calendar_len}, {golden_rows_cash, &golden_rows_cash_len},
    {golden_rows_feedback, &golden_rows_feedback_len}, {golden_rows_invoices, &golden_rows_invoices_len},
    {golden_rows_labour, &golden_rows_labour_len},     {golden_rows_money, &golden_rows_money_len},
    {golden_rows_monthend, &golden_rows_monthend_len}, {golden_rows_notifications, &golden_rows_notifications_len},
    {golden_rows_people, &golden_rows_people_len},     {golden_rows_pos, &golden_rows_pos_len},
    {golden_rows_reservations, &golden_rows_reservations_len}, {golden_rows_shifts, &golden_rows_shifts_len},
    {golden_rows_sync, &golden_rows_sync_len}};

static tool_row tools[TOOLS_MAX];
static action_row actions[TOOLS_MAX];
static uint32_t tool_total;
static uint32_t action_total;
static char family_name[FORM_BYTES];
static char action_name[FORM_BYTES];
static char seen_forms[FORMS_MAX][FORM_BYTES];
static uint32_t seen_total;
static loggen_t generator;
static char file_room[FILE_ROOM];

static void copy_value(char *into, const char *line, size_t length) {
    size_t width = length < FORM_BYTES - 1u ? length : FORM_BYTES - 1u;
    memcpy(into, line, width);
    into[width] = '\0';
}

static void take_action(const char *key, const char *value, size_t length) {
    if (strcmp(key, "action.family") == 0) {
        copy_value(family_name, value, length);
    } else if (strcmp(key, "action.name") == 0) {
        copy_value(action_name, value, length);
    } else if (strcmp(key, "action.tool") == 0 && action_total < TOOLS_MAX) {
        snprintf(actions[action_total].form, FORM_BYTES, "%s.%s", family_name, action_name);
        copy_value(actions[action_total].tool, value, length);
        action_total++;
    }
}

static void take_tool(const char *key, const char *value, size_t length) {
    if (strcmp(key, "tool.name") == 0 && tool_total < TOOLS_MAX) {
        copy_value(tools[tool_total].name, value, length);
        tool_total++;
    } else if (strcmp(key, "tool.flags") == 0 && tool_total > 0) {
        tools[tool_total - 1u].flags = (unsigned)strtoul(value, NULL, 10);
    }
}

static void take_line(const char *line, size_t length) {
    char key[FORM_BYTES];
    const char *space = memchr(line, ' ', length);
    size_t key_bytes = space == NULL ? 0 : (size_t)(space - line);
    if (key_bytes == 0 || key_bytes >= FORM_BYTES) {
        return;
    }
    memcpy(key, line, key_bytes);
    key[key_bytes] = '\0';
    take_action(key, space + 1, length - key_bytes - 1u);
    take_tool(key, space + 1, length - key_bytes - 1u);
}

static void read_rows(void) {
    tool_total = 0;
    action_total = 0;
    for (size_t file = 0; file < ROW_FILES; file++) {
        const char *text = (const char *)row_files[file].bytes;
        size_t left = *row_files[file].length;
        while (left > 0) {
            const char *end = memchr(text, '\n', left);
            size_t length = end == NULL ? left : (size_t)(end - text);
            take_line(text, length);
            text += end == NULL ? left : length + 1u;
            left -= end == NULL ? left : length + 1u;
        }
    }
}

static bool tool_writes(const char *name) {
    for (uint32_t index = 0; index < tool_total; index++) {
        if (strcmp(tools[index].name, name) == 0) {
            return (tools[index].flags & 1u) == 0;
        }
    }
    return false;
}

static bool form_seen(const char *form) {
    for (uint32_t index = 0; index < seen_total; index++) {
        if (strcmp(seen_forms[index], form) == 0) {
            return true;
        }
    }
    return false;
}

static void note_form(const char *line) {
    const char *first = strchr(line + 5, ' ');
    const char *second = first == NULL ? NULL : strchr(first + 1, ' ');
    size_t length = second == NULL ? 0 : (size_t)(second - first - 1);
    if (length > 0 && length < FORM_BYTES) {
        char form[FORM_BYTES];
        memcpy(form, first + 1, length);
        form[length] = '\0';
        if (!form_seen(form) && seen_total < FORMS_MAX) {
            strcpy(seen_forms[seen_total++], form);
        }
    }
}

static void note_forms(const char *text) {
    const char *line = text;
    while (line != NULL && *line != '\0') {
        if (strncmp(line, "call ", 5) == 0) {
            note_form(line);
        }
        line = strchr(line, '\n');
        line = line == NULL ? NULL : line + 1;
    }
}

static void collect_forms(const loggen_config *config) {
    core_buf_t file;
    seen_total = 0;
    loggen_start(&generator, config);
    for (;;) {
        core_buf_init(&file, file_room, sizeof file_room);
        if (loggen_next_file(&generator, &file) != LOGGEN_OK) {
            return;
        }
        note_forms(core_buf_cstr(&file));
    }
}

static uint32_t write_tool_count(void) {
    uint32_t total = 0;
    for (uint32_t index = 0; index < action_total; index++) {
        total += tool_writes(actions[index].tool) ? 1u : 0u;
    }
    return total;
}

static void t_every_write_tool_appears(ctest_t *test) {
    loggen_config config = {3, 30, LOGGEN_NORMAL, LOGGEN_ALL_STAGES};
    uint32_t missing = 0;
    read_rows();
    collect_forms(&config);
    CHECK_EQ_U64(test, write_tool_count(), 58);
    for (uint32_t index = 0; index < action_total; index++) {
        if (tool_writes(actions[index].tool) && !form_seen(actions[index].form)) {
            missing++;
        }
    }
    CHECK_EQ_U64(test, missing, 0);
}

static void t_the_forms_are_golden_actions(ctest_t *test) {
    loggen_config config = {3, 30, LOGGEN_NORMAL, LOGGEN_ALL_STAGES};
    uint32_t unknown = 0;
    read_rows();
    collect_forms(&config);
    for (uint32_t form = 0; form < seen_total; form++) {
        bool found = false;
        for (uint32_t index = 0; index < action_total; index++) {
            found = found || strcmp(actions[index].form, seen_forms[form]) == 0;
        }
        unknown += found ? 0u : 1u;
    }
    CHECK_EQ_U64(test, unknown, 0);
    CHECK_EQ_U64(test, seen_total, 58);
}

CTEST_SUITE("loggen_tools",
            {"every_write_tool_appears", t_every_write_tool_appears},
            {"the_forms_are_golden_actions", t_the_forms_are_golden_actions})

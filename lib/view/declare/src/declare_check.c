#include <string.h>

#include "lib/view/declare/src/declare_internal.h"

enum { DECLARE_KEY_NAME = 0, DECLARE_KEY_FAMILY = 0, DECLARE_KEY_ACTION = 1, DECLARE_KEY_TOOL = 3 };

static bool declare_counts_held(const declare_table *table) {
    if (table->tools == NULL && table->tool_count > 0) return false;
    if (table->families == NULL && table->family_count > 0) return false;
    if (table->actions == NULL && table->action_count > 0) return false;
    return table->endpoints != NULL || table->endpoint_count == 0;
}

static bool declare_counts_fit(const declare_table *table) {
    if (table->tool_count > ENDPOINTS_TOOLS_MAX || table->family_count > ENDPOINTS_FAMILIES_MAX) return false;
    return table->action_count <= ENDPOINTS_ACTIONS_MAX && table->endpoint_count <= ENDPOINTS_ROWS_MAX;
}

static declare_problem declare_rows_fine(const declare_table *table, uint8_t row_kind) {
    uint16_t count = declare_row_count(table, row_kind);
    for (uint16_t row = 0; row < count; row++) {
        declare_view view;
        declare_problem problem = declare_prepare(table, (declare_ref){.row_kind = row_kind, .row = row}, &view);
        if (problem != DECLARE_FINE) return problem;
    }
    return DECLARE_FINE;
}

static const char *declare_text_at(const declare_table *table, uint8_t row_kind, uint16_t row, uint8_t index) {
    declare_gathered gathered;
    if (!declare_gather(table, (declare_ref){.row_kind = row_kind, .row = row}, &gathered)) return "";
    return gathered.texts[index] == NULL ? "" : gathered.texts[index];
}

static bool declare_same_key(const declare_table *table, uint8_t row_kind, const uint16_t *rows, const uint8_t *keys) {
    const char *first = declare_text_at(table, row_kind, rows[0], keys[0]);
    if (first[0] == '\0' || strcmp(first, declare_text_at(table, row_kind, rows[1], keys[0])) != 0) return false;
    return strcmp(declare_text_at(table, row_kind, rows[0], keys[1]), declare_text_at(table, row_kind, rows[1], keys[1])) ==
           0;
}

static bool declare_held_twice(const declare_table *table, uint8_t row_kind, uint8_t key, uint8_t scope) {
    uint16_t count = declare_row_count(table, row_kind);
    const uint8_t keys[2] = {key, scope};
    for (uint16_t first = 0; first < count; first++) {
        for (uint16_t second = (uint16_t)(first + 1); second < count; second++) {
            const uint16_t rows[2] = {first, second};
            if (declare_same_key(table, row_kind, rows, keys)) return true;
        }
    }
    return false;
}

static bool declare_names_once(const declare_table *table) {
    if (declare_held_twice(table, DECLARE_TOOL, DECLARE_KEY_NAME, DECLARE_KEY_NAME)) return false;
    if (declare_held_twice(table, DECLARE_FAMILY, DECLARE_KEY_NAME, DECLARE_KEY_NAME)) return false;
    if (declare_held_twice(table, DECLARE_ACTION, DECLARE_KEY_ACTION, DECLARE_KEY_FAMILY)) return false;
    if (declare_held_twice(table, DECLARE_ACTION, DECLARE_KEY_TOOL, DECLARE_KEY_TOOL)) return false;
    return !declare_held_twice(table, DECLARE_ENDPOINT, DECLARE_KEY_NAME, DECLARE_KEY_NAME);
}

declare_problem declare_table_check(const declare_table *table) {
    if (table == NULL || !declare_counts_fit(table) || !declare_counts_held(table)) return DECLARE_E_COUNT;
    for (uint8_t row_kind = DECLARE_TOOL; row_kind <= DECLARE_ENDPOINT; row_kind++) {
        declare_problem problem = declare_rows_fine(table, row_kind);
        if (problem != DECLARE_FINE) return problem;
    }
    return declare_names_once(table) ? DECLARE_FINE : DECLARE_E_TWICE;
}

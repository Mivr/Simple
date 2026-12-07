#include <string.h>

#include "lib/view/declare/src/declare_internal.h"

typedef struct declare_set {
    const declare_table *const *tables;
    uint16_t count;
} declare_set;

static bool declare_live(const char *name) {
    return name != NULL && name[0] != '\0';
}

static bool declare_same(const char *left, const char *right) {
    return declare_live(left) && declare_live(right) && strcmp(left, right) == 0;
}

static bool declare_tables_counted(const declare_table *const *tables, uint16_t count, declare_clash *clash) {
    uint32_t tools = 0;
    if (tables == NULL || clash == NULL || count == 0 || count > DECLARE_TABLES_MAX) return false;
    for (uint16_t index = 0; index < count; index++) {
        if (tables[index] == NULL) return false;
        tools += tables[index]->tool_count;
    }
    return tools <= ENDPOINTS_TOOLS_MAX;
}

static declare_problem declare_each_table(const declare_set *set, declare_clash *found) {
    for (uint16_t index = 0; index < set->count; index++) {
        declare_problem problem = declare_table_check(set->tables[index]);
        if (problem == DECLARE_FINE) continue;
        *found = (declare_clash){.first_table = index, .second_table = index};
        return problem;
    }
    return DECLARE_FINE;
}

static bool declare_tool_from(const declare_set *set, const char *name, declare_clash *place) {
    for (uint16_t table = place->second_table; table < set->count; table++) {
        const declare_table *held = set->tables[table];
        uint16_t row = table == place->second_table ? place->second_row : 0;
        for (; row < held->tool_count; row++) {
            if (!declare_same(held->tools[row].name, name)) continue;
            place->second_table = table;
            place->second_row = row;
            return true;
        }
    }
    return false;
}

static bool declare_tool_shared(const declare_set *set, uint16_t table, uint16_t row, declare_clash *found) {
    const char *name = set->tables[table]->tools[row].name;
    declare_clash place = {.first_table = table, .first_row = row, .second_table = table, .second_row = (uint16_t)(row + 1)};
    if (!declare_live(name) || !declare_tool_from(set, name, &place)) return false;
    *found = place;
    return true;
}

static declare_problem declare_tools_shared(const declare_set *set, declare_clash *found) {
    for (uint16_t table = 0; table < set->count; table++) {
        for (uint16_t row = 0; row < set->tables[table]->tool_count; row++) {
            if (declare_tool_shared(set, table, row, found)) return DECLARE_E_SHARED;
        }
    }
    return DECLARE_FINE;
}

static bool declare_tool_declared(const declare_set *set, const char *name) {
    declare_clash place = {0};
    return declare_live(name) && declare_tool_from(set, name, &place);
}

static declare_problem declare_actions_known(const declare_set *set, declare_clash *found) {
    for (uint16_t table = 0; table < set->count; table++) {
        const declare_table *held = set->tables[table];
        for (uint16_t row = 0; row < held->action_count; row++) {
            if (!declare_live(held->actions[row].name) || declare_tool_declared(set, held->actions[row].tool)) continue;
            *found = (declare_clash){.first_table = table, .first_row = row, .second_table = table, .second_row = row};
            return DECLARE_E_UNRUN;
        }
    }
    return DECLARE_FINE;
}

static uint8_t declare_runs(const declare_set *set, const char *tool, declare_clash *found) {
    uint8_t runs = 0;
    for (uint16_t table = 0; table < set->count; table++) {
        const declare_table *held = set->tables[table];
        for (uint16_t row = 0; row < held->action_count; row++) {
            if (!declare_live(held->actions[row].name) || !declare_same(held->actions[row].tool, tool)) continue;
            runs++;
            if (runs < 2) continue;
            found->second_table = table;
            found->second_row = row;
            return runs;
        }
    }
    return runs;
}

static bool declare_tool_runs_once(const declare_set *set, uint16_t table, uint16_t row, declare_clash *found) {
    const char *name = set->tables[table]->tools[row].name;
    declare_clash place = {.first_table = table, .first_row = row, .second_table = table, .second_row = row};
    if (!declare_live(name) || declare_runs(set, name, &place) == 1) return true;
    *found = place;
    return false;
}

static declare_problem declare_tools_run(const declare_set *set, declare_clash *found) {
    for (uint16_t table = 0; table < set->count; table++) {
        for (uint16_t row = 0; row < set->tables[table]->tool_count; row++) {
            if (!declare_tool_runs_once(set, table, row, found)) return DECLARE_E_UNRUN;
        }
    }
    return DECLARE_FINE;
}

declare_problem declare_tables_check(const declare_table *const *tables, uint16_t count, declare_clash *clash) {
    declare_clash found = {0};
    declare_set set = {.tables = tables, .count = count};
    declare_problem problem = declare_tables_counted(tables, count, clash) ? DECLARE_FINE : DECLARE_E_COUNT;
    if (problem == DECLARE_FINE) problem = declare_each_table(&set, &found);
    if (problem == DECLARE_FINE) problem = declare_tools_shared(&set, &found);
    if (problem == DECLARE_FINE) problem = declare_actions_known(&set, &found);
    if (problem == DECLARE_FINE) problem = declare_tools_run(&set, &found);
    if (clash != NULL) *clash = found;
    return problem;
}

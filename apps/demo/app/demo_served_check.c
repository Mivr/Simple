#include <stddef.h>

#include "apps/demo/app/demo_app.h"
#include "lib/base/core/buf.h"
#include "systems/demo_front/system/demo_front_table.h"
#include "systems/demo_tally/counts/counts_ask/counts_ask.h"

const declare_table *const demo_served_tables[DEMO_SERVED_TABLES] = {&counts_ask_table, &demo_front_table};

static const demo_served_list served_list = {.tables = demo_served_tables, .count = DEMO_SERVED_TABLES};

static bool tool_declared(const demo_served_list *list, const char *name) {
    core_str_t wanted = core_str_from_cstr(name);
    for (uint16_t table = 0; table < list->count; table++) {
        for (uint16_t row = 0; row < list->tables[table]->tool_count; row++) {
            if (core_str_eq(core_str_from_cstr(list->tables[table]->tools[row].name), wanted)) return true;
        }
    }
    return false;
}

static const char *unrun_name(const demo_served_list *list, const declare_clash *clash) {
    const declare_table *table = list->tables[clash->first_table];
    if (clash->first_row < table->action_count && !tool_declared(list, table->actions[clash->first_row].tool)) {
        return table->actions[clash->first_row].tool;
    }
    return table->tools[clash->first_row].name;
}

static void say_tool(core_buf_t *line, const char *name, const char *rest) {
    core_buf_put_str(line, core_str_from_cstr("tool "));
    core_buf_put_str(line, core_str_from_cstr(name));
    core_buf_put_str(line, core_str_from_cstr(rest));
}

static void say_problem(core_buf_t *line, const demo_served_list *list, declare_problem problem,
                        const declare_clash *clash) {
    if (problem == DECLARE_E_SHARED) {
        say_tool(line, list->tables[clash->first_table]->tools[clash->first_row].name, " is declared twice");
    } else if (problem == DECLARE_E_UNRUN) {
        say_tool(line, unrun_name(list, clash), " does not run from exactly one action");
    } else if (problem == DECLARE_E_COUNT) {
        core_buf_put_str(line, core_str_from_cstr("the tool tables are too many or too large"));
    } else {
        core_buf_put_str(line, core_str_from_cstr("a tool table is not well formed"));
    }
}

bool demo_served_check(void *context, char *problem, uint32_t capacity) {
    const demo_served_list *list = context == NULL ? &served_list : context;
    declare_clash clash = {0};
    core_buf_t line;
    declare_problem found = declare_tables_check(list->tables, list->count, &clash);
    if (found == DECLARE_FINE) return true;
    if (core_buf_init(&line, problem, capacity)) say_problem(&line, list, found, &clash);
    return false;
}

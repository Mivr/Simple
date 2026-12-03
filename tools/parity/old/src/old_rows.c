#include "systems/club/root/app/src/registry.h"
#include "tools/parity/old/src/old_internal.h"

enum { ROW_NAME_BYTES = 80 };

static const char server_name[] = "server.txt";
static const char row_suffix[] = ".txt";

static void put_text(core_buf_t *out, const char *key, core_str_t value) {
    core_buf_put_str(out, core_str_from_cstr(key));
    core_buf_put_char(out, ' ');
    case_put_escaped(out, value);
    core_buf_put_char(out, '\n');
}

static void put_number(core_buf_t *out, const char *key, uint64_t value) {
    core_buf_put_str(out, core_str_from_cstr(key));
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, value);
    core_buf_put_char(out, '\n');
}

static size_t toolset_of(const mcp_family_t *family) {
    core_str_t first = family->n_actions > 0 ? family->actions[0].tool : (core_str_t){NULL, 0};
    for (size_t index = 0; index < app_n_toolsets; index++) {
        const club_toolset_t *set = app_toolsets[index];
        for (size_t slot = 0; set != NULL && slot < set->n_tools; slot++) {
            if (core_str_eq(set->tools[slot].name, first)) {
                return index;
            }
        }
    }
    return app_n_toolsets;
}

static void put_family(core_buf_t *out, const mcp_family_t *family, size_t order) {
    put_number(out, "family.order", order);
    put_text(out, "family.name", family->name);
    put_text(out, "family.title", family->title);
    put_text(out, "family.summary", family->summary);
    for (size_t slot = 0; slot < family->n_actions; slot++) {
        put_number(out, "action.order", slot);
        put_text(out, "action.family", family->name);
        put_text(out, "action.name", family->actions[slot].name);
        put_text(out, "action.summary", family->actions[slot].summary);
        put_text(out, "action.tool", family->actions[slot].tool);
    }
}

static void put_tools(core_buf_t *out, size_t index) {
    const club_toolset_t *set = app_toolsets[index];
    put_number(out, "toolset.order", index);
    put_text(out, "toolset.name", core_str_from_cstr(set->name));
    for (size_t slot = 0; slot < set->n_tools; slot++) {
        put_number(out, "tool.order", slot);
        put_text(out, "tool.name", set->tools[slot].name);
        put_text(out, "tool.title", set->tools[slot].title);
        put_text(out, "tool.description", set->tools[slot].description);
        put_text(out, "tool.schema", set->tools[slot].input_schema);
        put_number(out, "tool.flags", set->tools[slot].flags);
    }
}

static parity_old_rc write_family(parity_old_runner *runner, ports_kfs_t rows, size_t order) {
    const mcp_family_t *family = &app_families[order];
    size_t index = toolset_of(family);
    char name_room[ROW_NAME_BYTES];
    core_buf_t name;
    core_buf_t out;
    if (index == app_n_toolsets || app_toolsets[index] == NULL || !core_buf_init(&name, name_room, sizeof name_room) ||
        !core_buf_init(&out, runner->request, sizeof runner->request)) {
        return PARITY_OLD_E_ARG;
    }
    put_family(&out, family, order);
    put_tools(&out, index);
    core_buf_put_str(&name, family->name);
    core_buf_put_str(&name, core_str_from_cstr(row_suffix));
    if (core_buf_overflow(&out) || core_buf_overflow(&name)) {
        return PARITY_OLD_E_FULL;
    }
    return old_write_file(rows, core_buf_cstr(&name), core_buf_str(&out));
}

static parity_old_rc write_server(parity_old_runner *runner, ports_kfs_t rows) {
    const mcp_server_t *server = &runner->app.server_;
    core_buf_t out;
    if (!core_buf_init(&out, runner->request, sizeof runner->request)) {
        return PARITY_OLD_E_ARG;
    }
    put_text(&out, "server.name", server->name);
    put_text(&out, "server.version", server->version);
    put_text(&out, "server.instructions", server->instructions);
    put_number(&out, "server.families", server->n_families);
    put_number(&out, "server.toolsets", server->n_toolsets);
    if (core_buf_overflow(&out)) {
        return PARITY_OLD_E_FULL;
    }
    return old_write_file(rows, server_name, core_buf_str(&out));
}

parity_old_rc old_write_rows(parity_old_runner *runner, ports_kfs_t rows) {
    parity_old_rc result = PARITY_OLD_OK;
    for (size_t order = 0; order < app_n_families && result == PARITY_OLD_OK; order++) {
        result = write_family(runner, rows, order);
    }
    return result == PARITY_OLD_OK ? write_server(runner, rows) : result;
}

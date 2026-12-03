#include <string.h>

#include "lib/mod/endpoints/src/endpoints_internal.h"

uint8_t endpoints_span_count(uint8_t row_kind) {
    switch (row_kind) {
    case DECLARE_TOOL: return 4;
    case DECLARE_FAMILY: return 3;
    case DECLARE_ACTION: return 4;
    case DECLARE_SERVER: return 5;
    default: return 0;
    }
}

uint8_t endpoints_key_index(uint8_t row_kind) {
    return row_kind == DECLARE_ACTION ? 1 : 0;
}

uint16_t endpoints_slot_cap(uint8_t row_kind) {
    switch (row_kind) {
    case DECLARE_TOOL: return ENDPOINTS_TOOLS_MAX;
    case DECLARE_FAMILY: return ENDPOINTS_FAMILIES_MAX;
    case DECLARE_ACTION: return ENDPOINTS_ACTIONS_MAX;
    case DECLARE_SERVER: return 1;
    case DECLARE_ENDPOINT: return ENDPOINTS_ROWS_MAX;
    default: return 0;
    }
}

static void run_get_tool(const endpoints_tool *tool, endpoints_run *run) {
    run->spans[0] = tool->name;
    run->spans[1] = tool->title;
    run->spans[2] = tool->description;
    run->spans[3] = tool->schema;
}

static void run_get_family(const endpoints_family *family, endpoints_run *run) {
    run->spans[0] = family->name;
    run->spans[1] = family->title;
    run->spans[2] = family->summary;
}

static void run_get_action(const endpoints_action *action, endpoints_run *run) {
    run->spans[0] = action->family;
    run->spans[1] = action->name;
    run->spans[2] = action->summary;
    run->spans[3] = action->tool;
}

static void run_get_server(const endpoints_server *server, endpoints_run *run) {
    run->spans[0] = server->name;
    run->spans[1] = server->version;
    run->spans[2] = server->instructions;
    run->spans[3] = server->service_email;
    run->spans[4] = server->service_name;
}

void endpoints_run_get(const endpoints_menu *menu, uint8_t row_kind, uint16_t slot, endpoints_run *run) {
    memset(run, 0, sizeof *run);
    if (slot >= endpoints_slot_cap(row_kind)) return;
    run->count = endpoints_span_count(row_kind);
    switch (row_kind) {
    case DECLARE_TOOL: run_get_tool(&menu->tools[slot], run); break;
    case DECLARE_FAMILY: run_get_family(&menu->families[slot], run); break;
    case DECLARE_ACTION: run_get_action(&menu->actions[slot], run); break;
    case DECLARE_SERVER: run_get_server(&menu->server, run); break;
    default: run->count = 0; break;
    }
}

static void run_put_tool(endpoints_tool *tool, const endpoints_run *run) {
    tool->name = run->spans[0];
    tool->title = run->spans[1];
    tool->description = run->spans[2];
    tool->schema = run->spans[3];
}

static void run_put_family(endpoints_family *family, const endpoints_run *run) {
    family->name = run->spans[0];
    family->title = run->spans[1];
    family->summary = run->spans[2];
}

static void run_put_action(endpoints_action *action, const endpoints_run *run) {
    action->family = run->spans[0];
    action->name = run->spans[1];
    action->summary = run->spans[2];
    action->tool = run->spans[3];
}

static void run_put_server(endpoints_server *server, const endpoints_run *run) {
    server->name = run->spans[0];
    server->version = run->spans[1];
    server->instructions = run->spans[2];
    server->service_email = run->spans[3];
    server->service_name = run->spans[4];
}

void endpoints_run_put(endpoints_menu *menu, uint8_t row_kind, uint16_t slot, const endpoints_run *run) {
    if (slot >= endpoints_slot_cap(row_kind)) return;
    switch (row_kind) {
    case DECLARE_TOOL: run_put_tool(&menu->tools[slot], run); break;
    case DECLARE_FAMILY: run_put_family(&menu->families[slot], run); break;
    case DECLARE_ACTION: run_put_action(&menu->actions[slot], run); break;
    case DECLARE_SERVER: run_put_server(&menu->server, run); break;
    default: break;
    }
}

uint32_t endpoints_run_bytes(const endpoints_run *run) {
    uint64_t total = 0;
    for (uint8_t index = 0; index < run->count && index < ENDPOINTS_SPANS; index++) total += run->spans[index].bytes;
    return total > UINT32_MAX ? UINT32_MAX : (uint32_t)total;
}

uint32_t endpoints_run_start(const endpoints_run *run) {
    for (uint8_t index = 0; index < run->count && index < ENDPOINTS_SPANS; index++) {
        if (run->spans[index].bytes > 0) return run->spans[index].start;
    }
    return 0;
}

bool endpoints_run_inside(const endpoints_run *run, uint32_t used) {
    uint64_t end = (uint64_t)endpoints_run_start(run) + endpoints_run_bytes(run);
    return used <= ENDPOINTS_TEXT_MAX && end <= used;
}

core_str_t endpoints_text_of(const endpoints_texts *texts, endpoints_text span) {
    core_str_t none = {NULL, 0};
    if (span.bytes == 0 || texts->used > ENDPOINTS_TEXT_MAX || span.start > texts->used) return none;
    if (span.bytes > texts->used - span.start) return none;
    return (core_str_t){texts->bytes + span.start, span.bytes};
}

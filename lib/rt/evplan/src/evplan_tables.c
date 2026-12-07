#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/src/evplan_internal.h"

static uint32_t input_entry_bytes(const ev_system *system) {
    uint16_t inputs = evplan_listed(system->inputs, system->input_count, EV_MAX_INPUTS);
    uint64_t largest = 0;
    for (uint16_t input = 0; input < inputs; input++) {
        uint64_t record = evplan_record_bytes(system->inputs[input].entry);
        uint64_t entry = evplan_add(record - EV_RECORD_EVENT_OVERHEAD, EV_INBOX_ENTRY_OVERHEAD);
        if (record == UINT64_MAX) entry = UINT64_MAX;
        if (entry > largest) largest = entry;
    }
    return largest > UINT32_MAX ? UINT32_MAX : (uint32_t)largest;
}

static void fill_scope(evplan_work *work, const ev_catalog *catalog, uint32_t *next) {
    evplan_tables *tables = &work->plan->tables;
    uint16_t entries = catalog == NULL ? 0 : evplan_listed(catalog->entries, catalog->entry_count, EV_MAX_ENTRIES);
    if (catalog != NULL && entries != catalog->entry_count) work->broken = true;
    for (uint16_t index = 0; index < entries; index++) {
        if (*next >= tables->kind_cap) {
            work->broken = true;
            return;
        }
        tables->kinds[*next] = (evplan_kind){.entry = catalog->entries[index]};
        *next += 1;
    }
}

static void fill_system(evplan_work *work, uint16_t system, uint32_t *next) {
    const ev_system *decl = evplan_system_decl(work->plan->application, system);
    evplan_system *layout = &work->plan->systems[system];
    if (decl == NULL) {
        work->broken = true;
        return;
    }
    for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        uint32_t first = *next;
        fill_scope(work, evplan_scope_catalog(decl, scope), next);
        layout->first_kind[scope] = first;
        layout->scope_entries[scope] = (uint16_t)(*next - first);
    }
    layout->step_bytes = decl->step_bytes;
    layout->largest_input = input_entry_bytes(decl);
}

void evplan_fill_kinds(evplan_work *work) {
    uint32_t next = 0;
    for (uint16_t system = 0; system < work->plan->system_count; system++) fill_system(work, system, &next);
}

static void mark(evplan_work *work, uint16_t system, uint16_t kind, uint16_t flag) {
    evplan_kind *row = evplan_kind_row(work->plan, system, kind);
    if (row == NULL) {
        work->broken = true;
        return;
    }
    row->flags = (uint16_t)(row->flags | flag);
}

typedef struct evplan_marks {
    const ev_kind_ref *refs;
    uint16_t count;
    uint16_t flag;
} evplan_marks;

static void mark_list(evplan_work *work, uint16_t system, const evplan_marks *marks) {
    for (uint16_t index = 0; index < marks->count; index++) mark(work, system, marks->refs[index].kind, marks->flag);
}

static void mark_emits(evplan_work *work, const evplan_instance *instance) {
    const ev_module *module = instance->module;
    uint16_t handlers = module == NULL ? 0 : evplan_listed(module->handlers, module->handler_count, EV_MAX_HANDLERS);
    for (uint16_t handler = 0; handler < handlers; handler++) {
        const ev_handler *row = &module->handlers[handler];
        uint16_t emits = evplan_listed(row->emits, row->emit_count, EV_MAX_EMITS);
        for (uint16_t emit = 0; emit < emits; emit++) {
            uint16_t kind = evplan_emit_kind(instance->slots, row->emits[emit].kind);
            if (kind != EV_NO_KIND) mark(work, instance->system, kind, EVPLAN_EMITTED);
        }
    }
}

static void mark_system(evplan_work *work, uint16_t system) {
    const ev_system *decl = evplan_system_decl(work->plan->application, system);
    evplan_marks inputs = {decl->inputs, evplan_listed(decl->inputs, decl->input_count, EV_MAX_INPUTS), EVPLAN_INPUT};
    evplan_marks outlets = {decl->outlets, evplan_listed(decl->outlets, decl->outlet_count, EV_MAX_OUTLETS),
                            EVPLAN_OUTLET};
    mark(work, system, EV_KIND_STARTED, EVPLAN_INPUT);
    mark(work, system, EV_KIND_STEP_REFUSED, EVPLAN_OUTLET);
    mark_list(work, system, &inputs);
    mark_list(work, system, &outlets);
    for (uint16_t number = 0; number < work->plan->systems[system].instance_count; number++) {
        const evplan_instance *instance = evplan_instance_row(work->plan, system, number);
        if (instance == NULL) work->broken = true;
        if (instance != NULL) mark_emits(work, instance);
    }
}

void evplan_fill_flags(evplan_work *work) {
    const ev_application *application = work->plan->application;
    uint16_t routes = evplan_listed(application->routes, application->route_count, EV_MAX_ROUTES);
    for (uint16_t system = 0; system < work->plan->system_count; system++) {
        if (evplan_system_decl(application, system) == NULL) work->broken = true;
        else mark_system(work, system);
    }
    for (uint16_t route = 0; route < routes; route++) {
        mark(work, application->routes[route].into, application->routes[route].into_kind, EVPLAN_ROUTED_IN);
    }
}

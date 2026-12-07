#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/rt/evwire/evwire.h"
#include "lib/rt/evwire/tests/fixtures/clockwork.h"
#include "lib/rt/evwire/tests/fixtures/fixtures.h"
#include "lib/rt/evwire/tests/kit.h"

enum { CHUNK_BYTES = 4, MAX_CHUNKS = 64 };

typedef void (*mutation)(kit_app *kit, const uint8_t *chunk);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const ev_entry *const ENTRIES[] = {
    NULL, &evwire_counts_add_entry, &evwire_counts_added_entry, &evwire_roll_present_entry, &evwire_desk_ask_entry, &evwire_desk_answer_entry,
    &money_sale_entry, &bank_note_entry, &ev_rt_started_entry, &ev_rt_step_refused_entry,
    &work_wake_entry, &work_tick_entry, &calendar_event_entry, &staff_roster_entry, &lookalike_wake_entry,
};

static const ev_catalog *const CATALOGS[] = {
    NULL, &evwire_counts_catalog, &evwire_desk_catalog, &kiosk_foreign_catalog, &evwire_roll_library, &evwire_money_catalog, &evwire_bank_catalog,
    &ev_rt_catalog, &work_clock_library, &evwire_calendar_catalog, &evwire_staff_catalog, &lookalike_catalog, &post_catalog,
};

static const uint16_t SCOPES[] = {EV_SCOPE_RUNTIME, 1, 2, 3, EV_SCOPE_FOREIGN, EV_SCOPE_SLOT};

static const char *const NAMES[] = {NULL, "", "desk", "desk.desk", "roll.call", "Bad", "kiosk", "money.sales",
                                    "a_name_that_runs_well_past_the_forty_seven_byte_cap"};

static void require(bool holds) {
    if (!holds) abort();
}

static uint16_t value_of(const uint8_t *chunk) {
    return (uint16_t)(chunk[2] | (chunk[3] << 8));
}

static kit_module *module_of(kit_app *kit, const uint8_t *chunk) {
    return &kit->modules[chunk[1] % kit->module_count];
}

static const ev_entry *entry_of(const uint8_t *chunk) {
    return ENTRIES[chunk[2] % (sizeof ENTRIES / sizeof ENTRIES[0])];
}

static evwire_place place_of(const kit_app *kit, const uint8_t *chunk) {
    uint16_t system = (uint16_t)(chunk[1] % (kit->application.system_count + 1u));
    uint16_t subsystem = (chunk[2] & 1u) ? EVWIRE_NONE : (uint16_t)(chunk[2] % KIT_SUBSYSTEMS);
    evwire_place place = {.system = system, .subsystem = subsystem, .instance = (uint16_t)(chunk[3] % KIT_SHARED)};
    return place;
}

static void handler_kind(kit_app *kit, const uint8_t *chunk) {
    module_of(kit, chunk)->handlers[chunk[1] % KIT_ROWS].kind = value_of(chunk);
}

static void emit_kind(kit_app *kit, const uint8_t *chunk) {
    module_of(kit, chunk)->emits[chunk[1] % KIT_ROWS][chunk[2] % KIT_ROWS].kind = value_of(chunk);
}

static void fold_kind(kit_app *kit, const uint8_t *chunk) {
    module_of(kit, chunk)->folds[chunk[1] % KIT_ROWS][chunk[3] % KIT_ROWS].kind = value_of(chunk);
}

static void row_entry(kit_app *kit, const uint8_t *chunk) {
    kit_module *module = module_of(kit, chunk);
    module->handlers[chunk[3] % KIT_ROWS].entry = entry_of(chunk);
    module->slots[chunk[3] % KIT_ROWS] = entry_of(chunk);
}

static void bind_set(kit_app *kit, const uint8_t *chunk) {
    evwire_place place = place_of(kit, chunk);
    place.system = (uint16_t)(place.system % kit->application.system_count);
    if (place.subsystem != EVWIRE_NONE) place.instance = (uint16_t)(place.instance % KIT_INSTANCES);
    kit_binds(kit, &place)[chunk[0] % KIT_BINDS] = (ev_bind){.slot = (uint16_t)(chunk[3] % 5), .kind = value_of(chunk)};
    kit_instance(kit, &place)->bind_count = (uint16_t)(chunk[1] % (KIT_BINDS + 1));
}

static uint16_t near_kind(uint8_t byte) {
    uint16_t scope = SCOPES[byte % (sizeof SCOPES / sizeof SCOPES[0])];
    return (uint16_t)(scope * EV_SCOPE_KINDS + (byte / 8u) % 4u);
}

static void near_bind(kit_app *kit, const uint8_t *chunk) {
    evwire_place place = place_of(kit, chunk);
    place.system = (uint16_t)(place.system % kit->application.system_count);
    if (place.subsystem != EVWIRE_NONE) place.instance = (uint16_t)(place.instance % KIT_INSTANCES);
    kit_binds(kit, &place)[chunk[0] % KIT_BINDS] = (ev_bind){.slot = (uint16_t)(chunk[3] % 3), .kind = near_kind(chunk[2])};
    kit_instance(kit, &place)->bind_count = (uint16_t)(1u + chunk[1] % KIT_BINDS);
}

static void near_emit(kit_app *kit, const uint8_t *chunk) {
    kit_module *module = module_of(kit, chunk);
    ev_handler *handler = &module->handlers[chunk[2] % KIT_ROWS];
    module->emits[chunk[2] % KIT_ROWS][chunk[3] % KIT_ROWS] =
        (ev_emit){.kind = near_kind(chunk[3]), .most = 1, .entry = entry_of(chunk)};
    handler->emit_count = (uint16_t)(chunk[1] % (KIT_ROWS + 1));
    if (chunk[1] & 1u) handler->kind = near_kind(chunk[1]);
}

static void route_set(kit_app *kit, const uint8_t *chunk) {
    ev_route *route = &kit->routes[chunk[1] % KIT_ROUTES];
    *route = (ev_route){(uint16_t)(chunk[3] % 3), value_of(chunk), (uint16_t)(chunk[1] % 3), value_of(chunk),
                        route->entry, false};
    kit->application.route_count = (uint16_t)(chunk[3] % (KIT_ROUTES + 1));
}

static void system_lists(kit_app *kit, const uint8_t *chunk) {
    kit_system_copy *copy = &kit->copies[chunk[1] % kit->application.system_count];
    copy->inputs[chunk[1] % KIT_REFS].kind = value_of(chunk);
    copy->system.input_count = (uint16_t)(chunk[2] % (KIT_REFS + 1));
    copy->system.shared_count = (uint16_t)(chunk[3] % (KIT_SHARED + 1));
    copy->system.subsystem_count = (uint16_t)(chunk[2] % (KIT_SUBSYSTEMS + 1));
}

static void catalog_swap(kit_app *kit, const uint8_t *chunk) {
    kit_system_copy *copy = &kit->copies[chunk[1] % kit->application.system_count];
    const ev_catalog *catalog = CATALOGS[chunk[2] % (sizeof CATALOGS / sizeof CATALOGS[0])];
    if (chunk[3] & 1u) copy->system.foreign = catalog;
    if (!(chunk[3] & 1u)) copy->subsystems[chunk[3] % KIT_SUBSYSTEMS].catalog = catalog;
}

static void name_swap(kit_app *kit, const uint8_t *chunk) {
    kit_module *module = module_of(kit, chunk);
    const char *name = NAMES[chunk[2] % (sizeof NAMES / sizeof NAMES[0])];
    if (chunk[3] % 3 == 0) module->module.name = name;
    if (chunk[3] % 3 == 1) module->selectors[chunk[3] % KIT_ROWS].name = name;
    if (chunk[3] % 3 == 2) kit->copies[chunk[1] % kit->application.system_count].system.name = name;
}

static void counts_set(kit_app *kit, const uint8_t *chunk) {
    kit_module *module = module_of(kit, chunk);
    module->module.handler_count = (uint16_t)(chunk[2] % (KIT_ROWS + 1));
    module->module.selector_count = (uint16_t)(chunk[3] % (KIT_ROWS + 1));
    module->handlers[chunk[2] % KIT_ROWS].emit_count = (uint16_t)(chunk[3] % (KIT_ROWS + 1));
    module->module.slot_count = (uint16_t)(chunk[2] % (KIT_ROWS + 1));
}

static void sizes_set(kit_app *kit, const uint8_t *chunk) {
    kit_module *module = module_of(kit, chunk);
    ev_selector *selector = &module->selectors[chunk[2] % KIT_ROWS];
    selector->offset = (uint32_t)value_of(chunk) << (chunk[2] % 17);
    selector->bytes = (uint32_t)value_of(chunk) << (chunk[3] % 17);
    module->emits[chunk[2] % KIT_ROWS][chunk[3] % KIT_ROWS].most = value_of(chunk);
    module->module.state_bytes = (uint32_t)value_of(chunk) * chunk[3];
}

static const mutation MUTATIONS[] = {handler_kind, emit_kind,    fold_kind,  row_entry, bind_set, route_set,
                                     system_lists, catalog_swap, name_swap, counts_set, sizes_set, near_bind, near_emit};

static void probe(const kit_app *kit, const uint8_t *chunk) {
    evwire_place place = place_of(kit, chunk);
    const ev_instance *instance = evwire_instance(&kit->application, &place);
    uint16_t kind = evwire_slot_kind(&kit->application, &place, chunk[0]);
    require(instance != NULL || kind == EV_NO_KIND);
    (void)evwire_kind_entry(&kit->application, chunk[1], value_of(chunk));
}

static void check_both_modes(const kit_app *kit) {
    for (int mode = EVWIRE_STRICT; mode <= EVWIRE_BENCH; mode++) {
        evwire_args args = {.application = &kit->application, .mode = (evwire_mode)mode};
        evwire_report report;
        evwire_finding finding = evwire_check(&args, &report);
        require(finding <= EVWIRE_MODULE_CLASH && report.finding == finding);
        require(evwire_finding_name(finding) != NULL);
    }
}

static kit_app *kit_base(uint8_t byte) {
    if (byte % 3u == 2u) return kit_clockwork();
    return (byte & 1u) ? kit_money() : kit_demo();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    kit_app *kit;
    if (size < 1) return 0;
    kit = kit_base(data[0]);
    require(kit != NULL);
    for (size_t at_chunk = 1; at_chunk + CHUNK_BYTES <= size && at_chunk < 1 + CHUNK_BYTES * MAX_CHUNKS;
         at_chunk += CHUNK_BYTES) {
        MUTATIONS[data[at_chunk] % (sizeof MUTATIONS / sizeof MUTATIONS[0])](kit, &data[at_chunk]);
        probe(kit, &data[at_chunk]);
    }
    check_both_modes(kit);
    return 0;
}

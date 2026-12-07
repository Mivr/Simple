#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/tests/box.h"
#include "lib/rt/evplan/tests/fixtures/fixtures.h"
#include "lib/rt/evplan/tests/kit.h"
#include "lib/rt/evreach/evreach.h"

enum { CHUNK_BYTES = 4, MAX_CHUNKS = 64, FIXTURES = 4 };

typedef void (*mutation)(kit_app *kit, const uint8_t *chunk);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static _Alignas(8) unsigned char spare_state[2048];

static const ev_entry *const ENTRIES[] = {
    NULL, &evplan_counts_add_entry, &evplan_counts_added_entry, &evplan_roll_present_entry, &evplan_desk_answer_entry, &evplan_money_sale_entry,
    &evplan_bank_slip_entry, &evplan_bank_stub_entry, &ev_rt_started_entry, &evplan_bank_paid_entry, &evplan_money_note_entry,
};

static const uint16_t KINDS[] = {COUNTS_ADD,  COUNTS_ADDED, COUNTS_ROLL_PRESENT, STOCK_ROLL_PRESENT,     BANK_SLIP,
                                 BANK_STUB,   BANK_PAID,    MONEY_NOTE,          FOREIGN_COUNTS_ADD,     DESK_WAITING,
                                 SLOT_FIRST,  SLOT_SECOND,  EV_KIND_STARTED,     FOREIGN_COUNTS_REFUSED, EV_NO_KIND};

static void require(bool holds) {
    if (!holds) abort();
}

static uint16_t kind_of(const uint8_t *chunk) {
    if (chunk[3] & 0x80u) return (uint16_t)(chunk[2] | (chunk[3] << 8));
    return KINDS[chunk[2] % (sizeof KINDS / sizeof KINDS[0])];
}

static kit_module *module_of(kit_app *kit, const uint8_t *chunk) {
    return &kit->modules[chunk[1] % kit->module_count];
}

static kit_system_copy *system_of(kit_app *kit, const uint8_t *chunk) {
    return &kit->copies[chunk[1] % kit->application.system_count];
}

static void row_kinds(kit_app *kit, const uint8_t *chunk) {
    kit_module *module = module_of(kit, chunk);
    if (chunk[0] & 0x10u) module->handlers[chunk[3] % KIT_ROWS].kind = kind_of(chunk);
    if (chunk[0] & 0x20u) module->emits[chunk[3] % KIT_ROWS][chunk[1] % KIT_ROWS].kind = kind_of(chunk);
    if (chunk[0] & 0x40u) module->folds[chunk[3] % KIT_ROWS][chunk[1] % KIT_ROWS].kind = kind_of(chunk);
    if (chunk[0] & 0x80u) module->emits[chunk[3] % KIT_ROWS][chunk[1] % KIT_ROWS].most = (uint16_t)(chunk[2] % 70u);
}

static void row_counts(kit_app *kit, const uint8_t *chunk) {
    kit_module *module = module_of(kit, chunk);
    module->module.handler_count = (uint16_t)(chunk[2] % (KIT_ROWS + 1));
    module->handlers[chunk[2] % KIT_ROWS].emit_count = (uint16_t)(chunk[3] % (KIT_ROWS + 1));
    module->selectors[chunk[3] % KIT_ROWS].fold_count = (uint16_t)(chunk[2] % (KIT_ROWS + 1));
}

static void route_set(kit_app *kit, const uint8_t *chunk) {
    ev_route *route = &kit->routes[chunk[1] % KIT_ROUTES];
    route->from = (uint16_t)(chunk[3] % 4);
    route->into = (uint16_t)(chunk[1] % 4);
    route->from_kind = kind_of(chunk);
    route->into_kind = KINDS[chunk[0] % (sizeof KINDS / sizeof KINDS[0])];
    route->entry = ENTRIES[1 + chunk[2] % (sizeof ENTRIES / sizeof ENTRIES[0] - 1)];
    kit->application.route_count = (uint16_t)(chunk[3] % (KIT_ROUTES + 1));
}

static void refs_set(kit_app *kit, const uint8_t *chunk) {
    kit_system_copy *copy = system_of(kit, chunk);
    ev_kind_ref ref = {.kind = kind_of(chunk), .entry = ENTRIES[1 + chunk[0] % 10]};
    if (chunk[0] & 1u) copy->inputs[chunk[1] % KIT_REFS] = ref;
    if (!(chunk[0] & 1u)) copy->outlets[chunk[1] % KIT_REFS] = ref;
    copy->system.input_count = (uint16_t)(chunk[3] % (KIT_REFS + 1));
    copy->system.outlet_count = (uint16_t)(chunk[2] % (KIT_REFS + 1));
    copy->system.inputs = copy->inputs;
    copy->system.outlets = copy->outlets;
}

static void sizes_set(kit_app *kit, const uint8_t *chunk) {
    kit_system_copy *copy = system_of(kit, chunk);
    uint32_t value = (uint32_t)chunk[2] << (chunk[3] % 26u);
    if (chunk[0] & 1u) copy->system.step_bytes = value;
    if (chunk[0] & 2u) copy->system.inbox_bytes = value;
    if (chunk[0] & 4u) copy->system.inbox_inputs = chunk[3];
}

static void states_set(kit_app *kit, const uint8_t *chunk) {
    kit_system_copy *copy = system_of(kit, chunk);
    uint16_t subsystem = (uint16_t)(chunk[2] % (copy->system.subsystem_count + 1u));
    ev_instance *instance = subsystem < copy->system.subsystem_count ? &copy->instances[subsystem][chunk[3] % 2u]
                                                                     : &copy->shared[0];
    instance->state = &spare_state[(chunk[0] % 64u) * 8u];
    if (chunk[0] & 0x80u) instance->initial = &spare_state[512];
}

static void binds_set(kit_app *kit, const uint8_t *chunk) {
    kit_system_copy *copy = system_of(kit, chunk);
    evwire_place place = {.system = (uint16_t)(chunk[1] % kit->application.system_count), .subsystem = 0,
                          .instance = (uint16_t)(chunk[0] % 2u)};
    if (copy->system.subsystem_count == 0) return;
    evplan_kit_binds(kit, &place)[chunk[0] % KIT_BINDS] = (ev_bind){.slot = (uint16_t)(chunk[3] % 3u), .kind = kind_of(chunk)};
    evplan_kit_instance(kit, &place)->bind_count = (uint16_t)(chunk[2] % (KIT_BINDS + 1));
}

static void blank_set(kit_app *kit, const uint8_t *chunk) {
    bool demo = strcmp(kit->application.name, "demo") == 0 || strcmp(kit->application.name, "fleet") == 0;
    ev_system *kiosk = evplan_kit_system(kit, DEMO_KIOSK);
    if (!demo || chunk[1] % 2u == 0) return;
    evplan_kit_subsystem(kit, DEMO_TALLY, 0)->catalog = &counts_blank_catalog;
    kiosk->foreign = &kiosk_foreign_blank_catalog;
    kit->copies[DEMO_KIOSK].inputs[1] = (ev_kind_ref){FOREIGN_COUNTS_NOTED, &counts_blank_entry};
    kiosk->input_count = 2;
    kit->routes[4] = (ev_route){DEMO_KIOSK, FOREIGN_COUNTS_NOTED, DEMO_TALLY, COUNTS_NOTED, &counts_blank_entry, false};
    kit->application.route_count = (uint16_t)(chunk[2] % 2u == 0 ? 5 : kit->application.route_count);
}

static const mutation MUTATIONS[] = {row_kinds, row_counts, route_set, refs_set, sizes_set, states_set, binds_set,
                                     blank_set};

static uint32_t row_refs(const evplan *plan, uint16_t system, uint16_t kind) {
    const evplan_kind *row = evplan_kind_of(plan, system, kind);
    uint32_t refs;
    if (row == NULL) return 0;
    refs = (uint32_t)row->handler_count + row->fold_count + row->target_count;
    require(refs == 0 || evplan_ref_at(plan, row->handlers + refs - 1u) != NULL);
    for (uint32_t index = 0; index < row->handler_count; index++) {
        const evplan_ref *ref = evplan_ref_at(plan, row->handlers + index);
        require(ref->instance < evplan_instance_count(plan, system) && ref->route == EVPLAN_NONE);
    }
    return refs;
}

static uint64_t model_sum(uint64_t base, uint64_t extra) {
    return base > UINT64_MAX - extra ? UINT64_MAX : base + extra;
}

static uint64_t model_record(const ev_entry *entry) {
    uint64_t payload = (uint64_t)entry->fixed_bytes + entry->tail_max_bytes;
    return 48u + (payload + 7u) / 8u * 8u;
}

static uint64_t model_routed(const evplan_kind *row) {
    uint64_t record = model_record(row->entry);
    uint64_t running = record + 16u < 72u ? 72u : record + 16u;
    if ((row->flags & EVPLAN_ROUTED_IN) == 0) return 0;
    return model_sum(row->bound, running - record);
}

static void check_bound_row(const evplan *plan, uint16_t system, uint16_t kind) {
    const evplan_kind *row = evplan_kind_of(plan, system, kind);
    if (row == NULL || row->entry == NULL) return;
    if (row->handler_count == 0) require(row->bound == model_record(row->entry));
    require(evplan_step_bound(plan, system, kind, false) == ((row->flags & EVPLAN_INPUT) != 0 ? row->bound : 0));
    if (kind == EV_KIND_STEP_REFUSED) return;
    require(evplan_step_bound(plan, system, kind, true) == model_routed(row));
}

static void check_bounds(const evplan *plan) {
    for (uint16_t system = 0; system < evplan_system_count(plan); system++) {
        for (uint32_t kind = 0; kind < EV_SCOPE_COUNT * EV_SCOPE_KINDS; kind += kind % 8u == 7u ? EV_SCOPE_KINDS - 7u : 1u) {
            check_bound_row(plan, system, (uint16_t)kind);
        }
    }
}

static void check_tables(const evplan *plan, const evplan_counts *need) {
    uint32_t refs = 0;
    for (uint16_t system = 0; system < evplan_system_count(plan); system++) {
        for (uint32_t kind = 0; kind < EV_SCOPE_COUNT * EV_SCOPE_KINDS; kind += kind % 8u == 7u ? EV_SCOPE_KINDS - 7u : 1u) {
            refs += row_refs(plan, system, (uint16_t)kind);
        }
        for (uint16_t number = 0; number < evplan_instance_count(plan, system); number++) {
            const evplan_instance *instance = evplan_instance_at(plan, system, number);
            require(instance->number == number && instance->view.system == system + 1u);
        }
    }
    require(refs == need->refs && evplan_ref_at(plan, need->refs) == NULL);
    check_bounds(plan);
}

static void check_mode(const kit_app *kit, evwire_mode mode) {
    evwire_args args = {.application = &kit->application, .mode = mode};
    evplan_counts need;
    bool counted = evplan_need(&kit->application, &need);
    evwire_finding wiring = evreach_check(&args, NULL);
    evplan_rc result = box_build(&kit->application, mode);
    require(counted || wiring != EVWIRE_OK);
    require(result != EVPLAN_ARG);
    require(box_guards_hold());
    require(box_build(&kit->application, mode) == result && box_guards_hold());
    if (wiring != EVWIRE_OK) require(result == EVPLAN_WIRING && box_report()->finding == wiring);
    if (result == EVPLAN_WIRING) require(box_report()->finding != EVWIRE_OK);
    if (result != EVPLAN_WIRING) require(box_report()->finding == EVWIRE_OK);
    if (mode == EVWIRE_BENCH) require(result < EVPLAN_ROUTED_UNREAD);
    if (result == EVPLAN_OK) check_tables(box_plan(), &need);
    if (result != EVPLAN_OK) require(evplan_system_count(box_plan()) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    kit_app *kit;
    if (size < 1) return 0;
    if (data[0] % FIXTURES == 0) kit = evplan_kit_demo();
    else if (data[0] % FIXTURES == 1) kit = evplan_kit_fleet();
    else if (data[0] % FIXTURES == 2) kit = evplan_kit_ledger();
    else kit = evplan_kit_copy(&evplan_wide_application);
    require(kit != NULL);
    for (size_t chunk = 1; chunk + CHUNK_BYTES <= size && chunk < 1 + CHUNK_BYTES * MAX_CHUNKS; chunk += CHUNK_BYTES) {
        MUTATIONS[data[chunk] % (sizeof MUTATIONS / sizeof MUTATIONS[0])](kit, &data[chunk]);
    }
    check_mode(kit, EVWIRE_STRICT);
    check_mode(kit, EVWIRE_BENCH);
    return 0;
}

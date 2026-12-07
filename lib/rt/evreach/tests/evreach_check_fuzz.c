#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/rt/evreach/evreach.h"
#include "lib/rt/evreach/tests/fixtures/fixtures.h"
#include "lib/rt/evreach/tests/kit.h"

enum { CHUNK_BYTES = 4, MAX_CHUNKS = 64, FIXTURES = 3 };

typedef void (*mutation)(kit_app *kit, const uint8_t *chunk);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const ev_entry *const ENTRIES[] = {
    NULL, &evreach_counts_add_entry, &evreach_counts_added_entry, &evreach_roll_present_entry, &evreach_desk_answer_entry, &evreach_money_sale_entry,
    &bank_slip_entry, &bank_stub_entry, &ev_rt_started_entry,
};

static const char *const NAMES[] = {NULL,          "",           "desk.book", "desk.roster", "roll.label",
                                    "money.book", "money.totals", "bank.ledger", "roll.memo",
                                    "a_name_that_runs_well_past_the_forty_seven_byte_cap"};

static const uint16_t KINDS[] = {COUNTS_ADD,     COUNTS_ADDED,       COUNTS_ROLL_PRESENT, STOCK_ROLL_PRESENT,
                                 BANK_SLIP,      BANK_STUB,          FOREIGN_COUNTS_ADD,  FOREIGN_COUNTS_ADDED,
                                 FOREIGN_COUNTS_REFUSED, SLOT_FIRST, SLOT_SECOND,         EV_KIND_STARTED,
                                 EV_NO_KIND,     BANK_ROLL_PRESENT};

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
}

static void row_counts(kit_app *kit, const uint8_t *chunk) {
    kit_module *module = module_of(kit, chunk);
    module->module.handler_count = (uint16_t)(chunk[2] % (KIT_ROWS + 1));
    module->handlers[chunk[2] % KIT_ROWS].emit_count = (uint16_t)(chunk[3] % (KIT_ROWS + 1));
    module->selectors[chunk[3] % KIT_ROWS].fold_count = (uint16_t)(chunk[2] % (KIT_ROWS + 1));
}

static void read_set(kit_app *kit, const uint8_t *chunk) {
    kit_module *module = module_of(kit, chunk);
    ev_read *read = &module->reads[chunk[3] % KIT_ROWS];
    read->selector = NAMES[chunk[2] % (sizeof NAMES / sizeof NAMES[0])];
    read->bytes = (uint32_t)chunk[3] << (chunk[0] % 8);
    module->module.read_count = (uint16_t)(chunk[0] % (KIT_ROWS + 1));
    module->module.reads = module->reads;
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
    ev_kind_ref ref = {.kind = kind_of(chunk), .entry = ENTRIES[1 + chunk[0] % 8]};
    if (chunk[0] & 1u) copy->inputs[chunk[1] % KIT_REFS] = ref;
    if (!(chunk[0] & 1u)) copy->outlets[chunk[1] % KIT_REFS] = ref;
    copy->system.input_count = (uint16_t)(chunk[3] % (KIT_REFS + 1));
    copy->system.outlet_count = (uint16_t)(chunk[2] % (KIT_REFS + 1));
    copy->system.inputs = copy->inputs;
    copy->system.outlets = copy->outlets;
}

static void instances_set(kit_app *kit, const uint8_t *chunk) {
    kit_system_copy *copy = system_of(kit, chunk);
    uint16_t subsystem = (uint16_t)(chunk[2] % (copy->system.subsystem_count + 1u));
    if (subsystem < copy->system.subsystem_count) copy->subsystems[subsystem].instance_count = chunk[3] % 3u;
    if (chunk[0] & 2u) copy->system.shared_count = (uint16_t)(chunk[3] % 2u);
    if (chunk[0] & 4u) copy->shared[0] = kiosk_copy_instance;
}

static void binds_set(kit_app *kit, const uint8_t *chunk) {
    kit_system_copy *copy = system_of(kit, chunk);
    evwire_place place = {.system = (uint16_t)(chunk[1] % kit->application.system_count), .subsystem = 0,
                          .instance = (uint16_t)(chunk[0] % 2u)};
    if (copy->system.subsystem_count == 0) return;
    evreach_kit_binds(kit, &place)[chunk[0] % KIT_BINDS] = (ev_bind){.slot = (uint16_t)(chunk[3] % 3u), .kind = kind_of(chunk)};
    evreach_kit_instance(kit, &place)->bind_count = (uint16_t)(chunk[2] % (KIT_BINDS + 1));
}

static void uses_set(kit_app *kit, const uint8_t *chunk) {
    kit_module *module = module_of(kit, chunk);
    module->emits[chunk[2] % KIT_ROWS][chunk[3] % KIT_ROWS].entry = ENTRIES[chunk[0] % 8];
    module->handlers[chunk[3] % KIT_ROWS].entry = ENTRIES[chunk[2] % 8];
    module->slots[chunk[0] % KIT_ROWS] = ENTRIES[chunk[3] % 8];
}

static const mutation MUTATIONS[] = {row_kinds, row_counts, read_set,  route_set,
                                     refs_set,  instances_set, binds_set, uses_set};

static void check_mode(const kit_app *kit, evwire_mode mode) {
    evwire_args args = {.application = &kit->application, .mode = mode};
    evwire_report wired;
    evwire_report reached;
    evwire_report again;
    evwire_finding wiring = evwire_check(&args, &wired);
    evwire_finding reach = evreach_check(&args, &reached);
    require(reached.finding == reach && evreach_check(&args, &again) == reach);
    require(again.system == reached.system && again.kind == reached.kind && again.other == reached.other);
    if (wiring != EVWIRE_OK) {
        require(reach == wiring && reached.system == wired.system && reached.kind == wired.kind);
        return;
    }
    require(reach == EVWIRE_OK || (reach > EVWIRE_MODULE_CLASH && reach <= EVWIRE_NO_SUBSCRIBER));
    require(mode == EVWIRE_STRICT || reach < EVWIRE_CROSS_WITHOUT_LINK);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    kit_app *kit;
    if (size < 1) return 0;
    if (data[0] % FIXTURES == 0) kit = evreach_kit_demo();
    else if (data[0] % FIXTURES == 1) kit = kit_fleet();
    else kit = kit_ledger();
    require(kit != NULL);
    for (size_t chunk = 1; chunk + CHUNK_BYTES <= size && chunk < 1 + CHUNK_BYTES * MAX_CHUNKS; chunk += CHUNK_BYTES) {
        MUTATIONS[data[chunk] % (sizeof MUTATIONS / sizeof MUTATIONS[0])](kit, &data[chunk]);
    }
    check_mode(kit, EVWIRE_STRICT);
    check_mode(kit, EVWIRE_BENCH);
    return 0;
}

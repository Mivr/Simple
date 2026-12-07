#include "lib/rt/evwire/tests/fixtures/bulk.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evwire/tests/fixtures/fixtures.h"

static bulk_parts bulk;
static wide_parts wide;
static char entry_names[BULK_ENTRIES][BULK_NAME_BYTES];
static char selector_names[EV_MAX_SELECTORS + 1][BULK_NAME_BYTES];
static char system_names[BULK_SYSTEMS][BULK_NAME_BYTES];
static char plain_names[BULK_PLAIN][BULK_NAME_BYTES];
static char shared_names[BULK_SHARED][BULK_NAME_BYTES];
static char mark_names[BULK_SUBSYSTEMS][BULK_NAME_BYTES];
static _Alignas(8) unsigned char bulk_state[BULK_STATE_BYTES];
static _Alignas(8) unsigned char wide_roll_state[ROLL_LABEL_BYTES];

static const char *const WORDS[BULK_SUBSYSTEMS] = {"one", "two", "three", "four", "five", "six"};
static const char *const CATALOG_NAMES[BULK_SUBSYSTEMS] = {"wide.one", "wide.two", "wide.three",
                                                           "wide.four", "wide.five", "wide.six"};
static const ev_field mark_fields[] = {{.name = "value", .scalar = EV_U64, .offset = 0, .count = 1}};
static const ev_catalog *const listed_roll[] = {&evwire_roll_library};

static const char *numbered(char *buffer, const char *prefix, uint32_t number, uint32_t digits) {
    size_t used = strlen(prefix);
    memcpy(buffer, prefix, used);
    for (uint32_t place = digits; place > 0; place--) {
        buffer[used + place - 1] = (char)('0' + number % 10);
        number /= 10;
    }
    buffer[used + digits] = '\0';
    return buffer;
}

static void mark_entry(ev_entry *entry, const char *name) {
    *entry = (ev_entry){.name = name, .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fix_mark),
                        .fields = mark_fields, .field_count = 1};
}

static void bulk_row(uint16_t index) {
    uint16_t kind = (uint16_t)(EV_SCOPE_KINDS + index);
    const ev_entry *entry = &bulk.entries[index];
    bulk.handlers[index] = (ev_handler){.kind = kind, .least = sizeof(fix_mark), .entry = entry, .handle = fix_handle};
    bulk.folds[index] = (ev_fold){.kind = kind, .least = sizeof(fix_mark), .entry = entry, .fold = fix_fold};
    bulk.slots[index] = entry;
    bulk.binds[index] = (ev_bind){.slot = index, .kind = kind};
    if (index <= EV_MAX_EMITS) bulk.emits[index] = (ev_emit){.kind = kind, .most = 1, .entry = entry};
    if (index <= EV_MAX_READS) bulk.reads[index] = (ev_read){.selector = "big.s0", .bytes = 8};
}

static void bulk_rows(void) {
    for (uint16_t index = 0; index < BULK_ENTRIES; index++) {
        mark_entry(&bulk.entries[index], numbered(entry_names[index], "big.e", index, 2));
        bulk.listed[index] = &bulk.entries[index];
    }
    _Static_assert(EV_MAX_HANDLERS == EV_MAX_FOLDS && EV_MAX_FOLDS == EV_MAX_SLOTS, "one row table for the 64 caps");
    _Static_assert(EV_MAX_SLOTS == EV_MAX_BINDS, "one row table for the 64 caps");
    for (uint16_t index = 0; index <= EV_MAX_HANDLERS; index++) bulk_row(index);
    for (uint16_t index = 0; index <= EV_MAX_SELECTORS; index++) {
        bulk.selectors[index] = (ev_selector){.name = numbered(selector_names[index], "big.s", index, 1),
                                              .offset = 8u * index, .bytes = 8};
    }
    for (uint16_t index = 0; index < BULK_REFS; index++) {
        bulk.refs[index] = (ev_kind_ref){.kind = EV_SCOPE_KINDS, .entry = &bulk.entries[0]};
    }
}

static void bulk_module(void) {
    bulk.catalog = (ev_catalog){.name = "bulk.big", .scope = 1, .entries = bulk.listed, .entry_count = BULK_ENTRIES};
    bulk.module = (ev_module){.name = "big.module", .handlers = bulk.handlers, .reads = bulk.reads,
                              .selectors = bulk.selectors, .slots = bulk.slots};
    bulk.instance = (ev_instance){.module = &bulk.module, .state = bulk_state, .binds = bulk.binds};
    bulk.subsystem = (ev_subsystem){.name = "big", .catalog = &bulk.catalog, .instances = &bulk.instance,
                                    .instance_count = 1};
}

static void bulk_systems(void) {
    const ev_route route = {0, EV_SCOPE_KINDS, 1, EV_SCOPE_KINDS, &bulk.entries[0], false};
    for (uint16_t index = 0; index < BULK_SYSTEMS; index++) {
        bulk.systems[index] = (ev_system){.name = numbered(system_names[index], "bulk", index, 2),
                                          .subsystems = &bulk.subsystem, .subsystem_count = 1,
                                          .inputs = bulk.refs, .outlets = bulk.refs, .step_bytes = 1024};
        bulk.system_list[index] = &bulk.systems[index];
    }
    for (uint16_t index = 0; index < BULK_ROUTES; index++) bulk.routes[index] = route;
    bulk.application = (ev_application){.name = "bulk", .systems = bulk.system_list, .system_count = 1,
                                        .routes = bulk.routes};
}

bulk_parts *bulk_build(void) {
    memset(&bulk, 0, sizeof bulk);
    bulk_rows();
    bulk_module();
    bulk_systems();
    return &bulk;
}

static void wide_catalogs(void) {
    for (uint16_t index = 0; index < BULK_SUBSYSTEMS; index++) {
        size_t used = strlen(WORDS[index]);
        memcpy(mark_names[index], WORDS[index], used);
        memcpy(mark_names[index] + used, ".mark", sizeof ".mark");
        mark_entry(&wide.marks[index], mark_names[index]);
        wide.listed[index][0] = &wide.marks[index];
        wide.listed[index][1] = &evwire_roll_present_entry;
        wide.catalogs[index] = (ev_catalog){.name = CATALOG_NAMES[index], .scope = (uint16_t)(index + 1),
                                            .entries = wide.listed[index], .entry_count = 2,
                                            .libraries = listed_roll, .library_count = 1};
        wide.subsystems[index] = (ev_subsystem){.name = WORDS[index], .catalog = &wide.catalogs[index]};
    }
}

static void wide_instances(void) {
    wide.instances[0] = (ev_instance){.module = &evwire_roll_module, .state = wide_roll_state,
                                      .state_bytes = ROLL_LABEL_BYTES};
    wide.instances[1] = (ev_instance){.module = &roll_quiet_module};
    for (uint16_t index = 0; index < BULK_PLAIN; index++) {
        wide.plain[index] = (ev_module){.name = numbered(plain_names[index], "one.m", index, 2)};
        wide.instances[index + 2] = (ev_instance){.module = &wide.plain[index]};
    }
    for (uint16_t index = 0; index < BULK_SHARED; index++) {
        wide.shared_modules[index] = (ev_module){.name = numbered(shared_names[index], "wide.s", index, 1)};
        wide.shared[index] = (ev_instance){.module = &wide.shared_modules[index]};
    }
    wide.subsystems[0].instances = wide.instances;
    wide.subsystems[0].instance_count = 2;
}

wide_parts *wide_build(void) {
    memset(&wide, 0, sizeof wide);
    wide_catalogs();
    wide_instances();
    wide.system = (ev_system){.name = "wide", .subsystems = wide.subsystems, .subsystem_count = 1,
                              .shared = wide.shared, .step_bytes = 1024};
    wide.system_list[0] = &wide.system;
    wide.application = (ev_application){.name = "wide", .systems = wide.system_list, .system_count = 1};
    return &wide;
}

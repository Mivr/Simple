#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evlink/tests/link_apps.h"

static const ev_field plain_fields[] = {
    {.name = "value", .scalar = EV_U64, .role = EV_PLAIN, .offset = 0, .count = 1},
};

static const ev_entry desk_ask_entry = {.name = "desk.ask", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                        .fixed_bytes = 8, .fields = plain_fields, .field_count = 1};
static const ev_entry desk_answer_entry = {.name = "desk.answer", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                           .fixed_bytes = 8, .fields = plain_fields, .field_count = 1};
static const ev_entry counts_add_entry = {.name = "counts.add", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                          .fixed_bytes = 8, .fields = plain_fields, .field_count = 1};
static const ev_entry counts_added_entry = {.name = "counts.added", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                            .fixed_bytes = 8, .fields = plain_fields, .field_count = 1};
static const ev_entry counts_refused_entry = {.name = "counts.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                              .fixed_bytes = 8, .fields = plain_fields, .field_count = 1};
static const ev_entry counts_noted_entry = {.name = "counts.noted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                            .fixed_bytes = 8, .fields = plain_fields, .field_count = 1};

static const ev_entry *const desk_entries[] = {&desk_ask_entry, &desk_answer_entry};
static const ev_entry *const counts_entries[] = {&counts_add_entry, &counts_added_entry, &counts_refused_entry,
                                                 &counts_noted_entry};

static const ev_catalog desk_catalog = {.name = "kiosk.desk", .scope = 1, .entries = desk_entries, .entry_count = 2};
static const ev_catalog kiosk_foreign_catalog = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN,
                                                 .entries = counts_entries, .entry_count = 4};
static const ev_catalog counts_catalog = {.name = "tally.counts", .scope = 1, .entries = counts_entries,
                                          .entry_count = 4};

static const ev_subsystem kiosk_subsystems[] = {{.name = "desk", .catalog = &desk_catalog}};
static const ev_subsystem tally_subsystems[] = {{.name = "counts", .catalog = &counts_catalog}};
static const ev_kind_ref kiosk_outlets[] = {{.kind = APP_SUBSYSTEM + 1, .entry = &desk_answer_entry}};

static const ev_system kiosk_system = {.name = "kiosk", .subsystems = kiosk_subsystems, .subsystem_count = 1,
                                       .foreign = &kiosk_foreign_catalog, .outlets = kiosk_outlets,
                                       .outlet_count = 1, .step_bytes = 1024};
static const ev_system tally_system = {.name = "tally", .subsystems = tally_subsystems, .subsystem_count = 1,
                                       .step_bytes = 1024};
static const ev_system *const shape_systems[] = {&kiosk_system, &tally_system};

static const ev_route shape_routes[] = {
    {0, APP_FOREIGN + 0, 1, APP_SUBSYSTEM + 0, &counts_add_entry, false},
    {1, APP_SUBSYSTEM + 1, 0, APP_FOREIGN + 1, &counts_added_entry, false},
    {1, APP_SUBSYSTEM + 2, 0, APP_FOREIGN + 2, &counts_refused_entry, false},
    {1, APP_SUBSYSTEM + 3, 0, APP_FOREIGN + 3, &counts_noted_entry, false},
};

const ev_application shape_application = {.name = "shape", .systems = shape_systems, .system_count = 2,
                                          .routes = shape_routes, .route_count = 4};

static const ev_entry wide_entries[WIDE_SUBSYSTEMS] = {
    {.name = "one.note", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 8, .fields = plain_fields,
     .field_count = 1},
    {.name = "two.note", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 8, .fields = plain_fields,
     .field_count = 1},
    {.name = "three.note", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 8, .fields = plain_fields,
     .field_count = 1},
    {.name = "four.note", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 8, .fields = plain_fields,
     .field_count = 1},
    {.name = "five.note", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 8, .fields = plain_fields,
     .field_count = 1},
};

static const ev_entry *const wide_one[] = {&wide_entries[0]};
static const ev_entry *const wide_two[] = {&wide_entries[1]};
static const ev_entry *const wide_three[] = {&wide_entries[2]};
static const ev_entry *const wide_four[] = {&wide_entries[3]};
static const ev_entry *const wide_five[] = {&wide_entries[4]};

static const ev_catalog wide_catalogs[WIDE_SUBSYSTEMS] = {
    {.name = "big.one", .scope = 1, .entries = wide_one, .entry_count = 1},
    {.name = "big.two", .scope = 2, .entries = wide_two, .entry_count = 1},
    {.name = "big.three", .scope = 3, .entries = wide_three, .entry_count = 1},
    {.name = "big.four", .scope = 4, .entries = wide_four, .entry_count = 1},
    {.name = "big.five", .scope = 5, .entries = wide_five, .entry_count = 1},
};

static const ev_catalog wide_foreign = {.name = "big.foreign", .scope = EV_SCOPE_FOREIGN, .entries = wide_one,
                                        .entry_count = 1};

static const ev_subsystem wide_subsystems[WIDE_SUBSYSTEMS] = {
    {.name = "one", .catalog = &wide_catalogs[0]},   {.name = "two", .catalog = &wide_catalogs[1]},
    {.name = "three", .catalog = &wide_catalogs[2]}, {.name = "four", .catalog = &wide_catalogs[3]},
    {.name = "five", .catalog = &wide_catalogs[4]},
};

static char wide_names[WIDE_SYSTEMS][WIDE_NAME_BYTES + 1];
static ev_kind_ref wide_outlets[WIDE_OUTLETS];
static ev_route wide_routes[WIDE_ROUTES];
static ev_system wide_systems[WIDE_SYSTEMS];
static const ev_system *wide_system_list[WIDE_SYSTEMS];
static ev_application wide_built;

static void fill_system(uint16_t system) {
    static const char stem[] = "wide_system_with_a_name_of_the_largest_size_";
    char *name = wide_names[system];
    memset(name, 'x', WIDE_NAME_BYTES);
    memcpy(name, stem, sizeof stem - 1);
    name[sizeof stem - 1] = (char)('a' + system);
    name[WIDE_NAME_BYTES] = '\0';
    wide_systems[system] = (ev_system){.name = name, .subsystems = wide_subsystems,
                                       .subsystem_count = WIDE_SUBSYSTEMS, .foreign = &wide_foreign,
                                       .outlets = wide_outlets, .outlet_count = WIDE_OUTLETS, .step_bytes = 1024};
    wide_system_list[system] = &wide_systems[system];
}

static void fill_route(uint16_t index) {
    uint16_t from = (uint16_t)(index % WIDE_SYSTEMS);
    uint16_t into = (uint16_t)((from + 1u + (index / WIDE_SYSTEMS) % (WIDE_SYSTEMS - 1u)) % WIDE_SYSTEMS);
    uint16_t scope = (uint16_t)(1u + index / ((WIDE_SYSTEMS - 1u) * WIDE_SYSTEMS));
    uint16_t kind = (uint16_t)(scope * EV_SCOPE_KINDS);
    wide_routes[index] = (ev_route){from, kind, into, kind, &wide_entries[scope - 1u], false};
}

const ev_application *evlink_wide_application(void) {
    uint16_t index;
    for (index = 0; index < WIDE_OUTLETS; index++) {
        wide_outlets[index] = (ev_kind_ref){.kind = APP_SUBSYSTEM, .entry = &wide_entries[0]};
    }
    for (index = 0; index < WIDE_SYSTEMS; index++) fill_system(index);
    for (index = 0; index < WIDE_ROUTES; index++) fill_route(index);
    wide_built = (ev_application){.name = "wide", .systems = wide_system_list, .system_count = WIDE_SYSTEMS,
                                  .routes = wide_routes, .route_count = WIDE_ROUTES};
    return &wide_built;
}

const ev_application *wide_bare_application(void) {
    static ev_application bare;
    bare = *evlink_wide_application();
    bare.routes = NULL;
    bare.route_count = 0;
    return &bare;
}

const char *wide_system_name(uint16_t system) {
    return system < WIDE_SYSTEMS ? wide_names[system] : NULL;
}

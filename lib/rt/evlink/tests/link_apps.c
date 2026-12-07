#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evlink/tests/link_apps.h"

static const ev_field note_fields[] = {
    {.name = "value", .scalar = EV_U64, .role = EV_PLAIN, .offset = 0, .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 8, .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 10, .count = 6},
};

static const ev_field value_fields[] = {
    {.name = "value", .scalar = EV_U64, .role = EV_PLAIN, .offset = 0, .count = 1},
};

static const ev_field other_fields[] = {
    {.name = "other", .scalar = EV_U64, .role = EV_PLAIN, .offset = 0, .count = 1},
};

const ev_entry src_note_entry = {.name = "src.note", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 16,
                                 .fields = note_fields, .field_count = 3, .tail = EV_TAIL_TEXT,
                                 .tail_max_bytes = 64};
const ev_entry src_mark_entry = {.name = "src.mark", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 8,
                                 .fields = value_fields, .field_count = 1};
static const ev_entry src_extra_entry = {.name = "src.extra", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = 8, .fields = value_fields, .field_count = 1};
static const ev_entry src_forked_entry = {.name = "src.note", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                          .fixed_bytes = 8, .fields = other_fields, .field_count = 1};
static const ev_entry sink_tick_entry = {.name = "sink.tick", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = 8, .fields = value_fields, .field_count = 1};
static const ev_entry rim_ping_entry = {.name = "rim.ping", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                        .fixed_bytes = 8, .fields = value_fields, .field_count = 1};

static const ev_entry *const alpha_src_entries[] = {&src_note_entry, &src_mark_entry};
static const ev_entry *const alpha_grown_entries[] = {&src_note_entry, &src_mark_entry, &src_extra_entry};
static const ev_entry *const alpha_forked_entries[] = {&src_forked_entry, &src_mark_entry};
static const ev_entry *const beta_sink_entries[] = {&sink_tick_entry};
static const ev_entry *const beta_foreign_entries[] = {&src_note_entry, &src_mark_entry};
static const ev_entry *const gamma_rim_entries[] = {&rim_ping_entry};
static const ev_entry *const gamma_foreign_entries[] = {&src_note_entry};

static const ev_catalog alpha_src_catalog = {.name = "alpha.src", .scope = 1, .entries = alpha_src_entries,
                                             .entry_count = 2};
static const ev_catalog alpha_grown_catalog = {.name = "alpha.src", .scope = 1, .entries = alpha_grown_entries,
                                               .entry_count = 3};
static const ev_catalog alpha_forked_catalog = {.name = "alpha.src", .scope = 1, .entries = alpha_forked_entries,
                                                .entry_count = 2};
static const ev_catalog beta_sink_catalog = {.name = "beta.sink", .scope = 1, .entries = beta_sink_entries,
                                             .entry_count = 1};
static const ev_catalog beta_foreign_catalog = {.name = "beta.foreign", .scope = EV_SCOPE_FOREIGN,
                                                .entries = beta_foreign_entries, .entry_count = 2};
static const ev_catalog gamma_rim_catalog = {.name = "gamma.rim", .scope = 1, .entries = gamma_rim_entries,
                                             .entry_count = 1};
static const ev_catalog gamma_foreign_catalog = {.name = "gamma.foreign", .scope = EV_SCOPE_FOREIGN,
                                                 .entries = gamma_foreign_entries, .entry_count = 1};

static const ev_subsystem alpha_subsystems[] = {{.name = "src", .catalog = &alpha_src_catalog}};
static const ev_subsystem alpha_grown_subsystems[] = {{.name = "src", .catalog = &alpha_grown_catalog}};
static const ev_subsystem alpha_forked_subsystems[] = {{.name = "src", .catalog = &alpha_forked_catalog}};
static const ev_subsystem beta_subsystems[] = {{.name = "sink", .catalog = &beta_sink_catalog}};
static const ev_subsystem gamma_subsystems[] = {{.name = "rim", .catalog = &gamma_rim_catalog}};

static const ev_kind_ref alpha_outlets[] = {{.kind = ALPHA_MARK, .entry = &src_mark_entry}};
static const ev_kind_ref alpha_noted_outlets[] = {{.kind = ALPHA_NOTE, .entry = &src_note_entry}};
static const ev_kind_ref beta_outlets[] = {{.kind = BETA_NOTE, .entry = &src_note_entry}};

static const ev_system alpha_system = {.name = "alpha", .subsystems = alpha_subsystems, .subsystem_count = 1,
                                       .outlets = alpha_outlets, .outlet_count = 1, .step_bytes = 1024};
static const ev_system alpha_noted_system = {.name = "alpha", .subsystems = alpha_subsystems, .subsystem_count = 1,
                                             .outlets = alpha_noted_outlets, .outlet_count = 1, .step_bytes = 1024};
static const ev_system alpha_grown_system = {.name = "alpha", .subsystems = alpha_grown_subsystems,
                                             .subsystem_count = 1, .outlets = alpha_outlets, .outlet_count = 1,
                                             .step_bytes = 1024};
static const ev_system alpha_forked_system = {.name = "alpha", .subsystems = alpha_forked_subsystems,
                                              .subsystem_count = 1, .step_bytes = 1024};
static const ev_system beta_system = {.name = "beta", .subsystems = beta_subsystems, .subsystem_count = 1,
                                      .foreign = &beta_foreign_catalog, .outlets = beta_outlets, .outlet_count = 1,
                                      .step_bytes = 1024};
static const ev_system beta_bare_system = {.name = "beta", .subsystems = beta_subsystems, .subsystem_count = 1,
                                           .step_bytes = 1024};
static const ev_system bravo_system = {.name = "bravo", .subsystems = beta_subsystems, .subsystem_count = 1,
                                       .foreign = &beta_foreign_catalog, .step_bytes = 1024};
static const ev_system gamma_system = {.name = "gamma", .subsystems = gamma_subsystems, .subsystem_count = 1,
                                       .foreign = &gamma_foreign_catalog, .step_bytes = 1024};

static const ev_system *const pair_systems[] = {&alpha_system, &beta_system};
static const ev_system *const noted_systems[] = {&alpha_noted_system, &beta_system};
static const ev_system *const grown_systems[] = {&alpha_grown_system, &beta_system};
static const ev_system *const forked_systems[] = {&alpha_forked_system, &beta_system};
static const ev_system *const renamed_systems[] = {&alpha_system, &bravo_system};
static const ev_system *const bare_systems[] = {&alpha_system, &beta_bare_system};
static const ev_system *const solo_systems[] = {&alpha_system};
static const ev_system *const trio_systems[] = {&alpha_system, &beta_system, &gamma_system};

static const ev_route pair_routes[] = {{ALPHA, ALPHA_NOTE, BETA, BETA_NOTE, &src_note_entry, false}};
static const ev_route marked_routes[] = {
    {ALPHA, ALPHA_NOTE, BETA, BETA_NOTE, &src_note_entry, false},
    {ALPHA, ALPHA_MARK, BETA, BETA_MARK, &src_mark_entry, false},
};
static const ev_route mark_backfill_routes[] = {
    {ALPHA, ALPHA_NOTE, BETA, BETA_NOTE, &src_note_entry, false},
    {ALPHA, ALPHA_MARK, BETA, BETA_MARK, &src_mark_entry, true},
};
static const ev_route trio_routes[] = {
    {ALPHA, ALPHA_NOTE, BETA, BETA_NOTE, &src_note_entry, false},
    {ALPHA, ALPHA_NOTE, GAMMA, GAMMA_NOTE, &src_note_entry, false},
    {GAMMA, GAMMA_NOTE, BETA, BETA_NOTE, &src_note_entry, false},
};
static const ev_route trio_less_routes[] = {
    {ALPHA, ALPHA_NOTE, BETA, BETA_NOTE, &src_note_entry, false},
    {GAMMA, GAMMA_NOTE, BETA, BETA_NOTE, &src_note_entry, false},
};
static const ev_route trio_alone_routes[] = {
    {ALPHA, ALPHA_NOTE, BETA, BETA_NOTE, &src_note_entry, false},
};
static const ev_route trio_moved_routes[] = {
    {ALPHA, ALPHA_NOTE, GAMMA, GAMMA_NOTE, &src_note_entry, false},
    {GAMMA, GAMMA_NOTE, BETA, BETA_NOTE, &src_note_entry, false},
};
static const ev_route trio_backfill_routes[] = {
    {ALPHA, ALPHA_NOTE, BETA, BETA_NOTE, &src_note_entry, false},
    {ALPHA, ALPHA_NOTE, GAMMA, GAMMA_NOTE, &src_note_entry, true},
};

const ev_application evlink_pair_application = {.name = "pair", .systems = pair_systems, .system_count = 2,
                                         .routes = pair_routes, .route_count = 1};
const ev_application pair_marked_application = {.name = "pair", .systems = pair_systems, .system_count = 2,
                                                .routes = marked_routes, .route_count = 2};
const ev_application pair_mark_backfill_application = {.name = "pair", .systems = pair_systems, .system_count = 2,
                                                       .routes = mark_backfill_routes, .route_count = 2};
const ev_application pair_noted_application = {.name = "pair", .systems = noted_systems, .system_count = 2,
                                               .routes = pair_routes, .route_count = 1};
const ev_application pair_grown_application = {.name = "pair", .systems = grown_systems, .system_count = 2,
                                               .routes = pair_routes, .route_count = 1};
const ev_application evlink_pair_forked_application = {.name = "pair", .systems = forked_systems, .system_count = 2};
const ev_application evlink_pair_renamed_application = {.name = "pair", .systems = renamed_systems, .system_count = 2,
                                                 .routes = pair_routes, .route_count = 1};
const ev_application pair_bare_application = {.name = "pair", .systems = bare_systems, .system_count = 2};
const ev_application solo_application = {.name = "solo", .systems = solo_systems, .system_count = 1};
const ev_application trio_application = {.name = "trio", .systems = trio_systems, .system_count = 3,
                                         .routes = trio_routes, .route_count = 3};
const ev_application trio_less_application = {.name = "trio", .systems = trio_systems, .system_count = 3,
                                              .routes = trio_less_routes, .route_count = 2};
const ev_application evlink_trio_backfill_application = {.name = "trio", .systems = trio_systems, .system_count = 3,
                                                  .routes = trio_backfill_routes, .route_count = 2};
const ev_application trio_alone_application = {.name = "trio", .systems = trio_systems, .system_count = 3,
                                              .routes = trio_alone_routes, .route_count = 1};
const ev_application trio_moved_application = {.name = "trio", .systems = trio_systems, .system_count = 3,
                                               .routes = trio_moved_routes, .route_count = 2};
const ev_application empty_application = {.name = "empty"};

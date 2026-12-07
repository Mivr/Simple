#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreplay/tests/replay_app.h"

static const ev_field ask_fields[] = {
    {.name = "key", .scalar = EV_U64, .offset = offsetof(desk_ask, key), .count = 1},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(desk_ask, amount), .count = 1},
    {.name = "mode", .scalar = EV_U16, .offset = offsetof(desk_ask, mode), .count = 1, .bounded = true, .low = 0,
     .high = ASK_REFUSE_THERE},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(desk_ask, note_bytes),
     .count = 1},
};

static const ev_field reply_fields[] = {
    {.name = "key", .scalar = EV_U64, .offset = offsetof(desk_reply, key), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(desk_reply, total), .count = 1},
};

static const ev_field add_fields[] = {
    {.name = "key", .scalar = EV_U64, .offset = offsetof(count_add, key), .count = 1},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(count_add, amount), .count = 1},
    {.name = "mode", .scalar = EV_U16, .offset = offsetof(count_add, mode), .count = 1},
    {.name = "serial", .scalar = EV_U16, .offset = offsetof(count_add, serial), .count = 1},
};

static const ev_field added_fields[] = {
    {.name = "key", .scalar = EV_U64, .offset = offsetof(count_added, key), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(count_added, total), .count = 1},
};

static const ev_field note_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(mark_note, starts), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(mark_note, system), .count = 1},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(mark_note, reserved), .count = 1},
    {.name = "spare", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(mark_note, spare), .count = 1},
};

const ev_entry evreplay_desk_ask_entry = {.name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                 .fixed_bytes = sizeof(desk_ask), .fields = ask_fields, .field_count = 4,
                                 .tail = EV_TAIL_TEXT, .tail_max_bytes = NOTE_MAX};

const ev_entry evreplay_desk_reply_entry = {.name = "desk.reply", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(desk_reply), .fields = reply_fields, .field_count = 2};

const ev_entry count_add_entry = {.name = "count.add", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(count_add), .fields = add_fields, .field_count = 4};

const ev_entry count_added_entry = {.name = "count.added", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(count_added), .fields = added_fields, .field_count = 2};

const ev_entry mark_note_entry = {.name = "mark.note", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(mark_note), .fields = note_fields, .field_count = 4};

static const ev_entry *const mark_entries[] = {&mark_note_entry};

static const ev_catalog mark_library = {.name = "mark", .scope = EV_SCOPE_LIBRARY, .entries = mark_entries,
                                        .entry_count = 1};

static const ev_catalog *const listed_mark[] = {&mark_library};

static const ev_entry *const desk_entries[] = {&evreplay_desk_ask_entry, &evreplay_desk_reply_entry, &mark_note_entry};

static const ev_catalog desk_catalog = {.name = "front.desk", .scope = 1, .entries = desk_entries, .entry_count = 3,
                                        .libraries = listed_mark, .library_count = 1};

static const ev_entry *const foreign_entries[] = {&count_add_entry, &count_added_entry};

static const ev_catalog front_foreign = {.name = "front.foreign", .scope = EV_SCOPE_FOREIGN,
                                         .entries = foreign_entries, .entry_count = 2};

static const ev_entry *const count_entries[] = {&count_add_entry, &count_added_entry, &mark_note_entry};

static const ev_catalog count_catalog = {.name = "tally.count", .scope = 1, .entries = count_entries,
                                         .entry_count = 3, .libraries = listed_mark, .library_count = 1};

extern const ev_module evreplay_desk_clerk_module;
extern const ev_module desk_skewed_module;
extern const ev_module count_counter_module;

static desk_book book_state;
static count_totals totals_state;

desk_book *app_book(void) {
    return &book_state;
}

count_totals *app_totals(void) {
    return &totals_state;
}

static const ev_instance desk_instances[] = {
    {.module = &evreplay_desk_clerk_module, .state = &book_state, .state_bytes = sizeof(desk_book)},
};

static const ev_instance skewed_instances[] = {
    {.module = &desk_skewed_module, .state = &book_state, .state_bytes = sizeof(desk_book)},
};

static const ev_instance count_instances[] = {
    {.module = &count_counter_module, .state = &totals_state, .state_bytes = sizeof(count_totals)},
};

static const ev_subsystem desk_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = desk_instances, .instance_count = 1},
};

static const ev_subsystem skewed_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = skewed_instances, .instance_count = 1},
};

static const ev_subsystem count_subsystems[] = {
    {.name = "count", .catalog = &count_catalog, .instances = count_instances, .instance_count = 1},
};

static const ev_kind_ref front_inputs[] = {{.kind = DESK_ASK, .entry = &evreplay_desk_ask_entry}};

static const ev_kind_ref front_outlets[] = {{.kind = DESK_REPLY, .entry = &evreplay_desk_reply_entry}};

static const ev_system front_system = {.name = "front", .subsystems = desk_subsystems, .subsystem_count = 1,
                                       .foreign = &front_foreign, .inputs = front_inputs, .input_count = 1,
                                       .outlets = front_outlets, .outlet_count = 1, .step_bytes = APP_STEP_BYTES,
                                       .inbox_bytes = 4096, .inbox_inputs = 8};

static const ev_system skewed_system = {.name = "front", .subsystems = skewed_subsystems, .subsystem_count = 1,
                                        .foreign = &front_foreign, .inputs = front_inputs, .input_count = 1,
                                        .outlets = front_outlets, .outlet_count = 1, .step_bytes = APP_STEP_BYTES,
                                        .inbox_bytes = 4096, .inbox_inputs = 8};

static const ev_system tally_system = {.name = "tally", .subsystems = count_subsystems, .subsystem_count = 1,
                                       .step_bytes = APP_STEP_BYTES};

static const ev_system *const app_systems[] = {&front_system, &tally_system};

static const ev_system *const skewed_systems[] = {&skewed_system, &tally_system};

static const ev_route app_routes[] = {
    {.from = FRONT, .from_kind = FRONT_ADD, .into = TALLY, .into_kind = COUNT_ADD, .entry = &count_add_entry},
    {.from = TALLY, .from_kind = COUNT_ADDED, .into = FRONT, .into_kind = FRONT_ADDED, .entry = &count_added_entry},
    {.from = TALLY, .from_kind = TALLY_MARK, .into = FRONT, .into_kind = FRONT_MARK, .entry = &mark_note_entry},
};

static const ev_route broken_routes[] = {
    {.from = FRONT, .from_kind = FRONT_ADD, .into = TALLY, .into_kind = COUNT_ADD, .entry = &count_add_entry},
    {.from = FRONT, .from_kind = FRONT_ADD, .into = TALLY, .into_kind = COUNT_ADD, .entry = &count_add_entry},
    {.from = TALLY, .from_kind = COUNT_ADDED, .into = FRONT, .into_kind = FRONT_ADDED, .entry = &count_added_entry},
};

const ev_application replay_app = {.name = "replay", .systems = app_systems, .system_count = 2,
                                   .routes = app_routes, .route_count = 3};

const ev_application replay_app_unmarked = {.name = "replay", .systems = app_systems, .system_count = 2,
                                            .routes = app_routes, .route_count = 2};

const ev_application replay_app_skewed = {.name = "replay", .systems = skewed_systems, .system_count = 2,
                                          .routes = app_routes, .route_count = 3};

const ev_application replay_app_broken = {.name = "replay", .systems = app_systems, .system_count = 2,
                                          .routes = broken_routes, .route_count = 3};

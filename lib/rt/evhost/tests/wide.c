#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/tests/wide.h"

static hall_count hall_state;
static door_count door_state;

static const ev_field bulk_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(wide_bulk, value), .count = 1},
    {.name = "act", .scalar = EV_U16, .offset = offsetof(wide_bulk, act), .count = 1},
    {.name = "tail_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(wide_bulk, tail_bytes),
     .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(wide_bulk, reserved), .count = 1},
};

static const ev_field note_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(wide_note, value), .count = 1},
};

static const ev_entry hall_tick_entry = {.name = "hall.tick", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(wide_note), .fields = note_fields, .field_count = 1};

static const ev_entry hall_bulk_entry = {.name = "hall.bulk", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(wide_bulk), .fields = bulk_fields, .field_count = 4,
                                         .tail = EV_TAIL_TEXT, .tail_max_bytes = BULK_TAIL_MAX};

static const ev_entry hall_note_entry = {.name = "hall.note", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(wide_note), .fields = note_fields, .field_count = 1};

static const ev_entry door_tick_entry = {.name = "door.tick", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(wide_note), .fields = note_fields, .field_count = 1};

static const ev_entry door_call_entry = {.name = "door.call", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(wide_note), .fields = note_fields, .field_count = 1};

static const ev_entry *const hall_entries[] = {&hall_tick_entry, &hall_bulk_entry, &hall_note_entry};
static const ev_entry *const call_entries[] = {&door_call_entry};
static const ev_entry *const door_entries[] = {&door_tick_entry, &door_call_entry};

static const ev_catalog hall_catalog = {.name = "venue.hall", .scope = 1, .entries = hall_entries, .entry_count = 3};
static const ev_catalog venue_foreign_catalog = {.name = "venue.foreign", .scope = EV_SCOPE_FOREIGN,
                                                 .entries = call_entries, .entry_count = 1};
static const ev_catalog door_catalog = {.name = "lobby.door", .scope = 1, .entries = door_entries, .entry_count = 2};

static void emit_note(ev_out *out, uint16_t kind, const unsigned char *payload) {
    wide_note note;
    unsigned char *bytes;
    memcpy(&note, payload, sizeof note);
    bytes = ev_reserve(out, kind, sizeof note);
    if (bytes == NULL) return;
    memcpy(bytes, &note, sizeof note);
    ev_commit(out);
}

static void hall_on_input(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    emit_note(out, HALL_NOTE, payload);
}

static void door_on_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    emit_note(out, DOOR_CALL, payload);
}

static void hall_fold(void *state, const ev_head *head, const unsigned char *payload) {
    hall_count *count = state;
    (void)payload;
    if (head->kind == HALL_TICK) count->ticks++;
    if (head->kind == HALL_BULK) count->bulks++;
    if (head->kind == HALL_CALL) count->calls++;
    if (head->kind == HALL_NOTE) count->notes++;
    if (head->kind == EV_KIND_STARTED) count->starts++;
}

static void door_fold(void *state, const ev_head *head, const unsigned char *payload) {
    door_count *count = state;
    (void)payload;
    if (head->kind == DOOR_TICK) count->ticks++;
    if (head->kind == DOOR_CALL) count->calls++;
    if (head->kind == EV_KIND_STARTED) count->starts++;
}

static const ev_emit hall_emits[] = {{.kind = HALL_NOTE, .most = 1, .entry = &hall_note_entry}};
static const ev_emit door_emits[] = {{.kind = DOOR_CALL, .most = 1, .entry = &door_call_entry}};

static const ev_handler hall_handlers[] = {
    {.kind = HALL_TICK, .least = sizeof(wide_note), .entry = &hall_tick_entry, .handle = hall_on_input,
     .emits = hall_emits, .emit_count = 1},
    {.kind = HALL_BULK, .least = sizeof(wide_bulk), .entry = &hall_bulk_entry, .handle = hall_on_input,
     .emits = hall_emits, .emit_count = 1},
    {.kind = HALL_CALL, .least = sizeof(wide_note), .entry = &door_call_entry, .handle = hall_on_input,
     .emits = hall_emits, .emit_count = 1},
};

static const ev_handler door_handlers[] = {
    {.kind = DOOR_TICK, .least = sizeof(wide_note), .entry = &door_tick_entry, .handle = door_on_tick,
     .emits = door_emits, .emit_count = 1},
};

static const ev_fold hall_folds[] = {
    {.kind = HALL_TICK, .least = sizeof(wide_note), .entry = &hall_tick_entry, .fold = hall_fold},
    {.kind = HALL_BULK, .least = sizeof(wide_bulk), .entry = &hall_bulk_entry, .fold = hall_fold},
    {.kind = HALL_NOTE, .least = sizeof(wide_note), .entry = &hall_note_entry, .fold = hall_fold},
    {.kind = HALL_CALL, .least = sizeof(wide_note), .entry = &door_call_entry, .fold = hall_fold},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = hall_fold},
};

static const ev_fold door_folds[] = {
    {.kind = DOOR_TICK, .least = sizeof(wide_note), .entry = &door_tick_entry, .fold = door_fold},
    {.kind = DOOR_CALL, .least = sizeof(wide_note), .entry = &door_call_entry, .fold = door_fold},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = door_fold},
};

static const ev_selector hall_selectors[] = {
    {.name = "hall.count", .offset = 0, .bytes = sizeof(hall_count), .folds = hall_folds, .fold_count = 5},
};

static const ev_selector door_selectors[] = {
    {.name = "door.count", .offset = 0, .bytes = sizeof(door_count), .folds = door_folds, .fold_count = 3},
};

static const ev_module hall_keeper_module = {.name = "hall.keeper", .handlers = hall_handlers, .handler_count = 3,
                                             .selectors = hall_selectors, .selector_count = 1,
                                             .state_bytes = sizeof(hall_count)};

static const ev_module door_keeper_module = {.name = "door.keeper", .handlers = door_handlers, .handler_count = 1,
                                             .selectors = door_selectors, .selector_count = 1,
                                             .state_bytes = sizeof(door_count)};

static const ev_instance hall_instances[] = {
    {.module = &hall_keeper_module, .state = &hall_state, .state_bytes = sizeof(hall_count)},
};

static const ev_instance door_instances[] = {
    {.module = &door_keeper_module, .state = &door_state, .state_bytes = sizeof(door_count)},
};

static const ev_subsystem venue_subsystems[] = {
    {.name = "hall", .catalog = &hall_catalog, .instances = hall_instances, .instance_count = 1},
};

static const ev_subsystem lobby_subsystems[] = {
    {.name = "door", .catalog = &door_catalog, .instances = door_instances, .instance_count = 1},
};

static const ev_kind_ref venue_inputs[] = {
    {.kind = HALL_TICK, .entry = &hall_tick_entry},
    {.kind = HALL_BULK, .entry = &hall_bulk_entry},
};

static const ev_kind_ref lobby_inputs[] = {{.kind = DOOR_TICK, .entry = &door_tick_entry}};

static const ev_system venue_system = {.name = "venue", .subsystems = venue_subsystems, .subsystem_count = 1,
                                       .foreign = &venue_foreign_catalog, .inputs = venue_inputs, .input_count = 2,
                                       .step_bytes = WIDE_STEP_BYTES, .inbox_bytes = HALL_INBOX_BYTES,
                                       .inbox_inputs = HALL_INBOX_INPUTS};

static const ev_system lobby_system = {.name = "lobby", .subsystems = lobby_subsystems, .subsystem_count = 1,
                                       .inputs = lobby_inputs, .input_count = 1, .step_bytes = WIDE_STEP_BYTES,
                                       .inbox_bytes = DOOR_INBOX_BYTES, .inbox_inputs = DOOR_INBOX_INPUTS};

static const ev_route wide_routes[] = {
    {.from = LOBBY, .from_kind = DOOR_CALL, .into = VENUE, .into_kind = HALL_CALL, .entry = &door_call_entry},
};

static const ev_system *const wide_systems[] = {&venue_system, &lobby_system};

const ev_application wide_application = {.name = "wide", .systems = wide_systems, .system_count = 2,
                                         .routes = wide_routes, .route_count = 1};

hall_count *wide_hall_state(void) {
    return &hall_state;
}

door_count *wide_door_state(void) {
    return &door_state;
}

void wide_reset(void) {
    memset(&hall_state, 0, sizeof hall_state);
    memset(&door_state, 0, sizeof door_state);
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/tests/fill.h"

static pump_count pump_state;
static pump_note post_state;

static const ev_field order_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(pump_order, value), .count = 1},
    {.name = "act", .scalar = EV_U16, .offset = offsetof(pump_order, act), .count = 1},
    {.name = "tail_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(pump_order, tail_bytes),
     .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(pump_order, reserved), .count = 1},
};

static const ev_field note_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(pump_note, value), .count = 1},
};

static const ev_entry go_entry = {.name = "pump.go", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(pump_order), .fields = order_fields, .field_count = 4,
                                  .tail = EV_TAIL_TEXT, .tail_max_bytes = GO_TAIL_MAX};

static const ev_entry out_entry = {.name = "pump.out", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(pump_order), .fields = order_fields, .field_count = 4,
                                   .tail = EV_TAIL_TEXT, .tail_max_bytes = OUT_TAIL_MAX};

static const ev_entry quiet_entry = {.name = "pump.quiet", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(pump_note), .fields = note_fields, .field_count = 1};

static const ev_entry spoil_entry = {.name = "pump.spoil", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(pump_note), .fields = note_fields, .field_count = 1};

static const ev_entry post_note_entry = {.name = "desk.note", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(pump_note), .fields = note_fields, .field_count = 1};

static const ev_entry *const pump_entries[] = {&go_entry, &out_entry, &quiet_entry, &spoil_entry};
static const ev_entry *const note_entries[] = {&post_note_entry};

static const ev_catalog pump_catalog = {.name = "fill.pump", .scope = 1, .entries = pump_entries, .entry_count = 4};
static const ev_catalog fill_foreign_catalog = {.name = "fill.foreign", .scope = EV_SCOPE_FOREIGN,
                                                .entries = note_entries, .entry_count = 1};
static const ev_catalog post_catalog = {.name = "post.desk", .scope = 1, .entries = note_entries, .entry_count = 1};

static void emit_outs(ev_out *out, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        pump_order order = {.value = index, .act = 0, .tail_bytes = OUT_TAIL_MAX, .reserved = 0};
        unsigned char *bytes = ev_reserve(out, PUMP_OUT, (uint32_t)sizeof order + OUT_TAIL_MAX);
        if (bytes == NULL) return;
        memcpy(bytes, &order, sizeof order);
        memset(bytes + sizeof order, 'o', OUT_TAIL_MAX);
        ev_commit(out);
    }
}

static void pump_on_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pump_order order;
    (void)view;
    (void)head;
    memcpy(&order, payload, sizeof order);
    emit_outs(out, order.act);
}

static void pump_on_note(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    emit_outs(out, NOTE_OUT_MOST);
}

static void pump_on_one(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    emit_outs(out, 1);
}

static void count_fold(void *state, const ev_head *head, const unsigned char *payload) {
    pump_tally tally;
    (void)payload;
    memcpy(&tally, state, sizeof tally);
    tally.gos += head->kind == PUMP_GO;
    tally.outs += head->kind == PUMP_OUT;
    tally.notes += head->kind == FILL_NOTE;
    tally.quiet += head->kind == PUMP_QUIET;
    tally.spoiled += head->kind == PUMP_SPOIL;
    tally.starts += head->kind == EV_KIND_STARTED;
    tally.refusals += head->kind == EV_KIND_STEP_REFUSED;
    memcpy(state, &tally, sizeof tally);
}

static void spoil_fold(void *state, const ev_head *head, const unsigned char *payload) {
    unsigned char *bytes = state;
    count_fold(state, head, payload);
    bytes[-1] ^= 1;
}

static void spare_fold(void *state, const ev_head *head, const unsigned char *payload) {
    uint64_t spare;
    (void)head;
    (void)payload;
    memcpy(&spare, state, sizeof spare);
    spare++;
    memcpy(state, &spare, sizeof spare);
}

static void post_fold(void *state, const ev_head *head, const unsigned char *payload) {
    (void)head;
    memcpy(state, payload, sizeof(pump_note));
}

static const ev_emit go_emits[] = {{.kind = PUMP_OUT, .most = GO_OUT_MOST, .entry = &out_entry}};
static const ev_emit note_emits[] = {{.kind = PUMP_OUT, .most = NOTE_OUT_MOST, .entry = &out_entry}};
static const ev_emit one_emits[] = {{.kind = PUMP_OUT, .most = 1, .entry = &out_entry}};

static const ev_handler pump_handlers[] = {
    {.kind = PUMP_GO, .least = sizeof(pump_order), .entry = &go_entry, .handle = pump_on_go, .emits = go_emits,
     .emit_count = 1},
    {.kind = FILL_NOTE, .least = sizeof(pump_note), .entry = &post_note_entry, .handle = pump_on_note,
     .emits = note_emits, .emit_count = 1},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = pump_on_one,
     .emits = one_emits, .emit_count = 1},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = pump_on_one, .emits = one_emits, .emit_count = 1},
};

static const ev_fold spare_folds[] = {
    {.kind = PUMP_QUIET, .least = sizeof(pump_note), .entry = &quiet_entry, .fold = spare_fold},
};

static const ev_fold count_folds[] = {
    {.kind = PUMP_GO, .least = sizeof(pump_order), .entry = &go_entry, .fold = count_fold},
    {.kind = PUMP_OUT, .least = sizeof(pump_order), .entry = &out_entry, .fold = count_fold},
    {.kind = FILL_NOTE, .least = sizeof(pump_note), .entry = &post_note_entry, .fold = count_fold},
    {.kind = PUMP_QUIET, .least = sizeof(pump_note), .entry = &quiet_entry, .fold = count_fold},
    {.kind = PUMP_SPOIL, .least = sizeof(pump_note), .entry = &spoil_entry, .fold = spoil_fold},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = count_fold},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = count_fold},
};

static const ev_selector pump_selectors[] = {
    {.name = "pump.spare", .offset = 0, .bytes = sizeof(uint64_t), .folds = spare_folds, .fold_count = 1},
    {.name = "pump.count", .offset = offsetof(pump_count, tally), .bytes = sizeof(pump_tally),
     .folds = count_folds, .fold_count = 7},
};

static const ev_module pump_module = {.name = "pump.keeper", .handlers = pump_handlers, .handler_count = 4,
                                      .selectors = pump_selectors, .selector_count = 2,
                                      .state_bytes = sizeof(pump_count)};

static const ev_fold post_folds[] = {
    {.kind = FILL_POST_NOTE, .least = sizeof(pump_note), .entry = &post_note_entry, .fold = post_fold},
};

static const ev_selector post_selectors[] = {
    {.name = "desk.last", .offset = 0, .bytes = sizeof(pump_note), .folds = post_folds, .fold_count = 1},
};

static const ev_module post_module = {.name = "desk.last", .selectors = post_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(pump_note)};

static const ev_instance pump_instances[] = {
    {.module = &pump_module, .state = &pump_state, .state_bytes = sizeof(pump_count)},
};

static const ev_instance post_instances[] = {
    {.module = &post_module, .state = &post_state, .state_bytes = sizeof(pump_note)},
};

static const ev_subsystem fill_subsystems[] = {
    {.name = "pump", .catalog = &pump_catalog, .instances = pump_instances, .instance_count = 1},
};

static const ev_subsystem post_subsystems[] = {
    {.name = "desk", .catalog = &post_catalog, .instances = post_instances, .instance_count = 1},
};

static const ev_kind_ref fill_inputs[] = {
    {.kind = PUMP_GO, .entry = &go_entry},
    {.kind = PUMP_QUIET, .entry = &quiet_entry},
    {.kind = PUMP_SPOIL, .entry = &spoil_entry},
};

static const ev_kind_ref post_inputs[] = {{.kind = FILL_POST_NOTE, .entry = &post_note_entry}};

static const ev_system fill_system = {.name = "fill", .subsystems = fill_subsystems, .subsystem_count = 1,
                                      .foreign = &fill_foreign_catalog, .inputs = fill_inputs, .input_count = 3,
                                      .step_bytes = FILL_STEP_BYTES, .inbox_bytes = 1024, .inbox_inputs = 8};

static const ev_system post_system = {.name = "post", .subsystems = post_subsystems, .subsystem_count = 1,
                                      .inputs = post_inputs, .input_count = 1, .step_bytes = FILL_POST_STEP_BYTES,
                                      .inbox_bytes = 1024, .inbox_inputs = 8};

static const ev_system *const fill_systems[] = {&fill_system, &post_system};

static const ev_route fill_routes[] = {
    {.from = 1, .from_kind = FILL_POST_NOTE, .into = 0, .into_kind = FILL_NOTE, .entry = &post_note_entry},
};

const ev_application fill_application = {.name = "fill", .systems = fill_systems, .system_count = 2,
                                         .routes = fill_routes, .route_count = 1};

pump_count *fill_pump_state(void) {
    return &pump_state;
}

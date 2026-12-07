#include "lib/rt/evstep/tests/bulk.h"

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum {
    LARGE_KEEP = 4 * 1024 * 1024 + 5,
    LARGE_LATE = 8 * 1024 * 1024 + 3,
    LARGE_FAR = 8 * 1024 * 1024 + 7,
    SMALL_KEEP = 3 * BULK_PAGE + 5,
    SMALL_LATE = 2 * BULK_PAGE + 3,
    SMALL_FAR = BULK_PAGE + 7,
    DENSE_SHARE = 64,
    DENSE_LEAST = 160,
    SPARSE_EVERY = 5,
    FILL_SEED = 0x3B
};

typedef struct bulk_go {
    uint64_t value;
} bulk_go;

typedef struct bulk_edit {
    unsigned char *target;
    unsigned char mask;
    bool armed;
} bulk_edit;

static bulk_edit edits[BULK_EDITS];
static const bulk_layout *open_layout;
static _Alignas(8) unsigned char large_keep[LARGE_KEEP];
static _Alignas(8) unsigned char large_late[LARGE_LATE];
static _Alignas(8) unsigned char large_far[LARGE_FAR];
static _Alignas(8) unsigned char small_keep[SMALL_KEEP];
static _Alignas(8) unsigned char small_late[SMALL_LATE];
static _Alignas(8) unsigned char small_far[SMALL_FAR];

static const ev_field go_fields[] = {{.name = "value", .scalar = EV_U64, .offset = 0, .count = 1}};

static const ev_entry go_entry = {.name = "heap.go", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(bulk_go), .fields = go_fields, .field_count = 1};

static const ev_entry note_entry = {.name = "pile.note", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(bulk_go), .fields = go_fields, .field_count = 1};

static const ev_entry *const go_entries[] = {&go_entry};

static const ev_entry *const note_entries[] = {&note_entry};

static const ev_catalog heap_catalog = {.name = "bulk.heap", .scope = 1, .entries = go_entries, .entry_count = 1};

static const ev_catalog pile_catalog = {.name = "bulk.pile", .scope = 1, .entries = note_entries, .entry_count = 1};

static void apply_edit(bulk_edit *edit) {
    if (!edit->armed) return;
    edit->armed = false;
    *edit->target ^= edit->mask;
}

static void hand_on_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
    apply_edit(&edits[BULK_BY_HANDLER]);
}

static void keep_fold(void *state, const ev_head *head, const unsigned char *payload) {
    unsigned char *owned = state;
    (void)head;
    (void)payload;
    owned[0]++;
    apply_edit(&edits[BULK_BY_FOLD]);
}

static void idle_fold(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static const ev_handler hand_handlers[] = {
    {.kind = BULK_GO, .least = sizeof(bulk_go), .entry = &go_entry, .handle = hand_on_go}};

static const ev_fold keep_folds[] = {{.kind = BULK_GO, .least = sizeof(bulk_go), .entry = &go_entry, .fold = keep_fold}};

static const ev_fold late_folds[] = {{.kind = BULK_GO, .least = sizeof(bulk_go), .entry = &go_entry, .fold = idle_fold}};

static const ev_fold far_folds[] = {{.kind = BULK_GO, .least = sizeof(bulk_go), .entry = &note_entry, .fold = idle_fold}};

static const ev_selector keep_selectors[] = {{.name = "heap.kept", .offset = BULK_OWNED_AT, .bytes = BULK_OWNED_BYTES,
                                              .folds = keep_folds, .fold_count = 1}};

static const ev_selector large_late_selectors[] = {
    {.name = "heap.later", .offset = 0, .bytes = LARGE_LATE, .folds = late_folds, .fold_count = 1}};

static const ev_selector small_late_selectors[] = {
    {.name = "heap.later", .offset = 0, .bytes = SMALL_LATE, .folds = late_folds, .fold_count = 1}};

static const ev_selector far_selectors[] = {
    {.name = "pile.kept", .offset = 0, .bytes = SMALL_FAR, .folds = far_folds, .fold_count = 1}};

static const ev_module hand_module = {.name = "heap.hand", .handlers = hand_handlers, .handler_count = 1};

static const ev_module large_keep_module = {.name = "heap.keep", .selectors = keep_selectors, .selector_count = 1,
                                            .state_bytes = LARGE_KEEP};

static const ev_module large_late_module = {.name = "heap.late", .selectors = large_late_selectors,
                                            .selector_count = 1, .state_bytes = LARGE_LATE};

static const ev_module large_far_module = {.name = "pile.keep", .selectors = far_selectors, .selector_count = 1,
                                           .state_bytes = LARGE_FAR};

static const ev_module small_keep_module = {.name = "heap.keep", .selectors = keep_selectors, .selector_count = 1,
                                            .state_bytes = SMALL_KEEP};

static const ev_module small_late_module = {.name = "heap.late", .selectors = small_late_selectors,
                                            .selector_count = 1, .state_bytes = SMALL_LATE};

static const ev_module small_far_module = {.name = "pile.keep", .selectors = far_selectors, .selector_count = 1,
                                           .state_bytes = SMALL_FAR};

static const ev_instance large_heap[] = {
    {.module = &hand_module},
    {.module = &large_keep_module, .state = large_keep, .state_bytes = LARGE_KEEP},
    {.module = &large_late_module, .state = large_late, .state_bytes = LARGE_LATE}};

static const ev_instance small_heap[] = {
    {.module = &hand_module},
    {.module = &small_keep_module, .state = small_keep, .state_bytes = SMALL_KEEP},
    {.module = &small_late_module, .state = small_late, .state_bytes = SMALL_LATE}};

static const ev_instance large_pile[] = {{.module = &large_far_module, .state = large_far, .state_bytes = LARGE_FAR}};

static const ev_instance small_pile[] = {{.module = &small_far_module, .state = small_far, .state_bytes = SMALL_FAR}};

static const ev_subsystem large_heap_subsystems[] = {
    {.name = "heap", .catalog = &heap_catalog, .instances = large_heap, .instance_count = 3}};

static const ev_subsystem small_heap_subsystems[] = {
    {.name = "heap", .catalog = &heap_catalog, .instances = small_heap, .instance_count = 3}};

static const ev_subsystem large_pile_subsystems[] = {
    {.name = "pile", .catalog = &pile_catalog, .instances = large_pile, .instance_count = 1}};

static const ev_subsystem small_pile_subsystems[] = {
    {.name = "pile", .catalog = &pile_catalog, .instances = small_pile, .instance_count = 1}};

static const ev_kind_ref heap_inputs[] = {{.kind = BULK_GO, .entry = &go_entry}};

static const ev_kind_ref pile_inputs[] = {{.kind = BULK_GO, .entry = &note_entry}};

static const ev_system large_heap_system = {.name = "heap", .subsystems = large_heap_subsystems,
                                            .subsystem_count = 1, .inputs = heap_inputs, .input_count = 1,
                                            .step_bytes = LAB_STEP_BYTES, .inbox_bytes = 4096, .inbox_inputs = 8};

static const ev_system small_heap_system = {.name = "heap", .subsystems = small_heap_subsystems,
                                            .subsystem_count = 1, .inputs = heap_inputs, .input_count = 1,
                                            .step_bytes = LAB_STEP_BYTES, .inbox_bytes = 4096, .inbox_inputs = 8};

static const ev_system large_pile_system = {.name = "pile", .subsystems = large_pile_subsystems,
                                            .subsystem_count = 1, .inputs = pile_inputs, .input_count = 1,
                                            .step_bytes = POST_STEP_BYTES, .inbox_bytes = 1024, .inbox_inputs = 8};

static const ev_system small_pile_system = {.name = "pile", .subsystems = small_pile_subsystems,
                                            .subsystem_count = 1, .inputs = pile_inputs, .input_count = 1,
                                            .step_bytes = POST_STEP_BYTES, .inbox_bytes = 1024, .inbox_inputs = 8};

static const ev_system *const large_systems[] = {&large_heap_system, &large_pile_system};

static const ev_system *const small_systems[] = {&small_heap_system, &small_pile_system};

static const ev_application large_application = {.name = "bulk", .systems = large_systems, .system_count = 2};

static const ev_application small_application = {.name = "bulklet", .systems = small_systems, .system_count = 2};

const bulk_layout bulk_large = {
    .states = {{large_keep, LARGE_KEEP}, {large_late, LARGE_LATE}, {large_far, LARGE_FAR}},
    .application = &large_application};

const bulk_layout bulk_small = {
    .states = {{small_keep, SMALL_KEEP}, {small_late, SMALL_LATE}, {small_far, SMALL_FAR}},
    .application = &small_application};

unsigned char bulk_initial_byte(uint32_t offset) {
    return (offset * 151u + FILL_SEED) & UCHAR_MAX;
}

static uint32_t dense_bytes(const bulk_state *state) {
    uint32_t share = state->count / DENSE_SHARE;
    return share < DENSE_LEAST ? DENSE_LEAST : share;
}

static void fill_state(const bulk_state *state) {
    uint32_t dense = dense_bytes(state);
    memset(state->bytes, 0, state->count);
    for (uint32_t index = 0; index < dense; index++) state->bytes[index] = bulk_initial_byte(index);
    for (uint32_t page = 1; page * BULK_PAGE < state->count; page += SPARSE_EVERY) {
        uint32_t offset = page * BULK_PAGE + (page * 97u) % (BULK_PAGE - 8u);
        if (offset < state->count) state->bytes[offset] = bulk_initial_byte(offset);
    }
}

lab_kit *bulk_open(const bulk_layout *layout) {
    open_layout = layout;
    memset(edits, 0, sizeof edits);
    return evstep_kit_open(layout->application, EVWIRE_STRICT);
}

void bulk_prepare(lab_kit *kit, uint64_t seq) {
    bulk_go order = {.value = seq};
    evstep_kit_reset(kit);
    for (uint32_t state = 0; state < BULK_STATES; state++) fill_state(&open_layout->states[state]);
    memset(edits, 0, sizeof edits);
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, &order, sizeof order);
    kit->input = (evstep_input){.system = 0, .stored = false, .origin = NULL, .payload = kit->payload};
    kit->input.head = (ev_head){.len = sizeof order, .kind = BULK_GO, .reserved = 0, .seq = seq, .cause = 0,
                                .time_us = kit_time};
}

void bulk_arm(bulk_writer writer, const bulk_write *write) {
    bulk_edit *edit = &edits[writer];
    edit->target = open_layout->states[write->state].bytes + write->offset;
    edit->mask = write->mask;
    edit->armed = true;
}

bool bulk_refused_by(const lab_kit *kit, evstep_rc result, uint16_t instance) {
    if (result != EVSTEP_REFUSED || kit->result.reason != EV_REFUSED_STATE_CHANGED) return false;
    if (kit->result.kind != BULK_GO || kit->result.at_seq != kit->input.head.seq) return false;
    return kit->result.instance == instance && kit_refused_cleanly(kit);
}

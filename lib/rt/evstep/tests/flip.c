#include "lib/rt/evstep/tests/flip.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { ROOM_FILL = 0xC3, NEAR_SHIFT = 1, LATE_SHIFT = 5, FAR_SHIFT = 3 };

typedef struct flip_go {
    uint64_t value;
} flip_go;

static flip_edit handler_edit;
static flip_edit fold_edit;
static _Alignas(8) unsigned char rooms[FLIP_STATES][FLIP_ROOM_BYTES];
static unsigned char initial_near[FLIP_KEEP_BYTES];
static unsigned char initial_late[FLIP_KEEP_BYTES];
static unsigned char initial_far[FLIP_FAR_BYTES];
static const unsigned char *const initials[FLIP_STATES] = {initial_near, initial_late, initial_far};

const flip_state flip_states[FLIP_STATES] = {{rooms[0] + NEAR_SHIFT, FLIP_KEEP_BYTES},
                                             {rooms[1] + LATE_SHIFT, FLIP_KEEP_BYTES},
                                             {rooms[2] + FAR_SHIFT, FLIP_FAR_BYTES}};

static const ev_field go_fields[] = {{.name = "value", .scalar = EV_U64, .offset = 0, .count = 1}};

static const ev_entry go_entry = {.name = "bits.go", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(flip_go), .fields = go_fields, .field_count = 1};

static const ev_entry note_entry = {.name = "notes.note", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(flip_go), .fields = go_fields, .field_count = 1};

static const ev_entry *const go_entries[] = {&go_entry};

static const ev_entry *const note_entries[] = {&note_entry};

static const ev_catalog go_catalog = {.name = "flip.bits", .scope = 1, .entries = go_entries, .entry_count = 1};

static const ev_catalog note_catalog = {.name = "far.notes", .scope = 1, .entries = note_entries, .entry_count = 1};

static void apply_edit(flip_edit *edit) {
    if (!edit->armed) return;
    edit->armed = false;
    memcpy(edit->target, edit->image, edit->bytes);
}

static void hand_on_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
    apply_edit(&handler_edit);
}

static void keep_fold(void *state, const ev_head *head, const unsigned char *payload) {
    (void)head;
    (void)payload;
    if (state == flip_states[FLIP_NEAR_STATE].bytes + FLIP_OWNED_AT) apply_edit(&fold_edit);
}

static void idle_fold(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static const ev_handler hand_handlers[] = {
    {.kind = FLIP_GO, .least = sizeof(flip_go), .entry = &go_entry, .handle = hand_on_go}};

static const ev_fold keep_folds[] = {{.kind = FLIP_GO, .least = sizeof(flip_go), .entry = &go_entry, .fold = keep_fold}};

static const ev_fold late_folds[] = {{.kind = FLIP_GO, .least = sizeof(flip_go), .entry = &go_entry, .fold = idle_fold}};

static const ev_fold far_folds[] = {
    {.kind = FLIP_FAR_NOTE, .least = sizeof(flip_go), .entry = &note_entry, .fold = idle_fold}};

static const ev_selector keep_selectors[] = {{.name = "bits.kept", .offset = FLIP_OWNED_AT, .bytes = FLIP_OWNED_BYTES,
                                              .folds = keep_folds, .fold_count = 1}};

static const ev_selector late_selectors[] = {
    {.name = "bits.later", .offset = 0, .bytes = FLIP_KEEP_BYTES, .folds = late_folds, .fold_count = 1}};

static const ev_selector far_selectors[] = {
    {.name = "notes.kept", .offset = 0, .bytes = FLIP_FAR_BYTES, .folds = far_folds, .fold_count = 1}};

static const ev_module hand_module = {.name = "bits.hand", .handlers = hand_handlers, .handler_count = 1};

static const ev_module keep_module = {.name = "bits.keep", .selectors = keep_selectors, .selector_count = 1,
                                      .state_bytes = FLIP_KEEP_BYTES};

static const ev_module late_module = {.name = "bits.late", .selectors = late_selectors, .selector_count = 1,
                                      .state_bytes = FLIP_KEEP_BYTES};

static const ev_module far_module = {.name = "notes.keep", .selectors = far_selectors, .selector_count = 1,
                                     .state_bytes = FLIP_FAR_BYTES};

static const ev_instance flip_instances[] = {
    {.module = &hand_module},
    {.module = &keep_module, .state = rooms[0] + NEAR_SHIFT, .initial = initial_near, .state_bytes = FLIP_KEEP_BYTES},
    {.module = &late_module, .state = rooms[1] + LATE_SHIFT, .initial = initial_late, .state_bytes = FLIP_KEEP_BYTES}};

static const ev_instance far_instances[] = {
    {.module = &far_module, .state = rooms[2] + FAR_SHIFT, .initial = initial_far, .state_bytes = FLIP_FAR_BYTES}};

static const ev_subsystem flip_subsystems[] = {
    {.name = "bits", .catalog = &go_catalog, .instances = flip_instances, .instance_count = 3}};

static const ev_subsystem far_subsystems[] = {
    {.name = "notes", .catalog = &note_catalog, .instances = far_instances, .instance_count = 1}};

static const ev_kind_ref flip_inputs[] = {{.kind = FLIP_GO, .entry = &go_entry}};

static const ev_kind_ref far_inputs[] = {{.kind = FLIP_FAR_NOTE, .entry = &note_entry}};

static const ev_system flip_system = {.name = "flip", .subsystems = flip_subsystems, .subsystem_count = 1,
                                      .inputs = flip_inputs, .input_count = 1, .step_bytes = LAB_STEP_BYTES,
                                      .inbox_bytes = 4096, .inbox_inputs = 8};

static const ev_system far_system = {.name = "far", .subsystems = far_subsystems, .subsystem_count = 1,
                                     .inputs = far_inputs, .input_count = 1, .step_bytes = POST_STEP_BYTES,
                                     .inbox_bytes = 1024, .inbox_inputs = 8};

static const ev_system *const flip_systems[] = {&flip_system, &far_system};

static const ev_application flip_application = {.name = "flip", .systems = flip_systems, .system_count = 2};

static void fill_initial(unsigned char *bytes, uint32_t count, unsigned char seed) {
    for (uint32_t index = 0; index < count; index++) bytes[index] = (unsigned char)(seed + index * 37u);
}

lab_kit *flip_open(void) {
    fill_initial(initial_near, FLIP_KEEP_BYTES, 11);
    fill_initial(initial_late, FLIP_KEEP_BYTES, 101);
    fill_initial(initial_far, FLIP_FAR_BYTES, 201);
    for (uint32_t state = 0; state < FLIP_STATES; state++) memset(rooms[state], ROOM_FILL, sizeof rooms[state]);
    memset(&handler_edit, 0, sizeof handler_edit);
    memset(&fold_edit, 0, sizeof fold_edit);
    return evstep_kit_open(&flip_application, EVWIRE_STRICT);
}

flip_change flip_by_handler(void) {
    return (flip_change){.edit = &handler_edit, .instance = FLIP_HAND_INSTANCE, .state = 0, .offset = 0};
}

flip_change flip_by_fold(void) {
    return (flip_change){.edit = &fold_edit, .instance = FLIP_NEAR_INSTANCE, .state = 0, .offset = 0};
}

static void put_go(lab_kit *kit) {
    flip_go order = {.value = 7};
    evstep_kit_reset(kit);
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, &order, sizeof order);
    kit->input = (evstep_input){.system = 0, .stored = false, .origin = NULL, .payload = kit->payload};
    kit->input.head = (ev_head){.len = sizeof order, .kind = FLIP_GO, .reserved = 0, .seq = KIT_SEQ, .cause = 0,
                                .time_us = kit_time};
}

void flip_arm(lab_kit *kit, const flip_change *change) {
    flip_edit *edit = change->edit;
    put_go(kit);
    edit->target = flip_states[change->state].bytes;
    edit->bytes = flip_states[change->state].count;
    memcpy(edit->image, edit->target, edit->bytes);
    edit->armed = true;
}

bool flip_rooms_hold(void) {
    for (uint32_t state = 0; state < FLIP_STATES; state++) {
        const unsigned char *room = rooms[state];
        uint32_t first = (uint32_t)(flip_states[state].bytes - room);
        uint32_t last = first + flip_states[state].count;
        for (uint32_t index = 0; index < FLIP_ROOM_BYTES; index++) {
            if ((index < first || index >= last) && room[index] != ROOM_FILL) return false;
        }
    }
    return true;
}

bool flip_refused_by(const lab_kit *kit, evstep_rc result, uint16_t instance) {
    if (result != EVSTEP_REFUSED || kit->result.reason != EV_REFUSED_STATE_CHANGED) return false;
    return kit->result.instance == instance && kit_refused_cleanly(kit) && flip_rooms_hold();
}

bool flip_refused(lab_kit *kit, const flip_change *change, unsigned char mask) {
    flip_arm(kit, change);
    change->edit->image[change->offset] ^= mask;
    return flip_refused_by(kit, kit_run(kit), change->instance);
}

bool flip_owned_by_the_fold(const flip_change *change) {
    if (change->edit != &fold_edit || change->state != FLIP_NEAR_STATE) return false;
    return change->offset >= FLIP_OWNED_AT && change->offset < FLIP_OWNED_AT + FLIP_OWNED_BYTES;
}

unsigned char flip_initial_byte(uint16_t state, uint32_t offset) {
    return initials[state][offset];
}

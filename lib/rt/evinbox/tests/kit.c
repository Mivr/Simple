#include "lib/rt/evinbox/tests/kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { TABLE_KINDS = 32, TABLE_REFS = 32, TABLE_INSTANCES = 4 };

typedef struct note_head {
    uint32_t text_bytes;
    uint32_t reserved;
} note_head;

typedef struct tick_body {
    uint32_t value;
    uint32_t reserved;
} tick_body;

static void handle(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static const ev_field note_fields[] = {
    {.name = "text_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(note_head, text_bytes),
     .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(note_head, reserved), .count = 1},
};

static const ev_field tick_fields[] = {
    {.name = "value", .scalar = EV_U32, .offset = offsetof(tick_body, value), .count = 1, .bounded = true, .low = 0,
     .high = KIT_TICK_MOST},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(tick_body, reserved), .count = 1},
};

static ev_entry entries[4] = {
    {.name = "queue.ping", .border = EV_EXTERNAL, .use = EV_CONSUMED},
    {.name = "queue.tick", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(tick_body),
     .fields = tick_fields, .field_count = 2},
    {.name = "queue.note", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(note_head),
     .fields = note_fields, .field_count = 2, .tail = EV_TAIL_TEXT},
    {.name = "queue.done", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(tick_body),
     .fields = tick_fields, .field_count = 2},
};

static const ev_entry *const entry_list[] = {&entries[0], &entries[1], &entries[2], &entries[3]};

static const ev_catalog catalog = {.name = "bench.queue", .scope = 1, .entries = entry_list, .entry_count = 4};

static const ev_emit note_emits[] = {{.kind = KIT_DONE, .most = 1, .entry = &entries[3]}};

static const ev_handler handlers[] = {
    {.kind = KIT_PING, .least = 0, .entry = &entries[0], .handle = handle},
    {.kind = KIT_TICK, .least = sizeof(tick_body), .entry = &entries[1], .handle = handle},
    {.kind = KIT_NOTE, .least = sizeof(note_head), .entry = &entries[2], .handle = handle, .emits = note_emits,
     .emit_count = 1},
};

static const ev_module worker = {.name = "queue.worker", .handlers = handlers, .handler_count = 3};

static const ev_instance instances[] = {{.module = &worker}};

static const ev_subsystem subsystems[] = {{.name = "queue", .catalog = &catalog, .instances = instances,
                                           .instance_count = 1}};

static const ev_kind_ref inputs[] = {
    {.kind = KIT_PING, .entry = &entries[0]},
    {.kind = KIT_TICK, .entry = &entries[1]},
    {.kind = KIT_NOTE, .entry = &entries[2]},
};

static ev_system system_copy;
static const ev_system *system_list[1];
static ev_application application;
static evplan plan;
static evplan_kind kind_table[TABLE_KINDS];
static evplan_ref ref_table[TABLE_REFS];
static evplan_instance instance_table[TABLE_INSTANCES];
static kit_storage storage_area;

const evplan *evinbox_kit_plan(const kit_shape *shape) {
    evplan_args args = {.mode = EVWIRE_STRICT};
    memset(&plan, 0, sizeof plan);
    entries[2].tail_max_bytes = shape->text_max;
    system_copy = (ev_system){.name = "bench", .subsystems = subsystems, .subsystem_count = 1, .inputs = inputs,
                              .input_count = 3, .step_bytes = EV_MAX_STEP_BYTES, .inbox_bytes = shape->inbox_bytes,
                              .inbox_inputs = shape->inbox_inputs};
    system_list[0] = &system_copy;
    application = (ev_application){.name = "bench", .systems = system_list, .system_count = 1};
    args.application = &application;
    args.tables = (evplan_tables){.kinds = kind_table, .kind_cap = TABLE_KINDS, .refs = ref_table,
                                  .ref_cap = TABLE_REFS, .instances = instance_table,
                                  .instance_cap = TABLE_INSTANCES};
    return evplan_build(&plan, &args, NULL) == EVPLAN_OK ? &plan : NULL;
}

kit_storage *kit_storage_open(uint32_t used_bytes) {
    memset(&storage_area, 0, sizeof storage_area);
    memset(storage_area.before, KIT_GUARD_BYTE, sizeof storage_area.before);
    memset(storage_area.bytes + used_bytes, KIT_GUARD_BYTE, sizeof storage_area.bytes - used_bytes);
    memset(storage_area.after, KIT_GUARD_BYTE, sizeof storage_area.after);
    return &storage_area;
}

bool evinbox_kit_guards_hold(const kit_storage *storage, uint32_t used_bytes) {
    for (uint32_t index = 0; index < KIT_STORAGE_GUARD; index++) {
        if (storage->before[index] != KIT_GUARD_BYTE || storage->after[index] != KIT_GUARD_BYTE) return false;
    }
    size_t stop = used_bytes + KIT_STORAGE_GUARD < sizeof storage->bytes ? used_bytes + KIT_STORAGE_GUARD : sizeof storage->bytes;
    for (size_t index = used_bytes; index < stop; index++) {
        if (storage->bytes[index] != KIT_GUARD_BYTE) return false;
    }
    return true;
}

uint32_t kit_note(unsigned char *payload, uint32_t text_bytes, unsigned char letter) {
    note_head head = {.text_bytes = text_bytes, .reserved = 0};
    memcpy(payload, &head, sizeof head);
    memset(payload + sizeof head, letter, text_bytes);
    return (uint32_t)sizeof head + text_bytes;
}

uint32_t kit_tick(unsigned char *payload, uint32_t value) {
    tick_body body = {.value = value, .reserved = 0};
    memcpy(payload, &body, sizeof body);
    return (uint32_t)sizeof body;
}

evinbox_rc kit_push_note(evinbox *inbox, uint32_t text_bytes, unsigned char letter) {
    static unsigned char payload[KIT_PAYLOAD_CAP];
    evinbox_entry entry = {.kind = KIT_NOTE, .payload = payload};
    entry.len = kit_note(payload, text_bytes, letter);
    return evinbox_push(inbox, &entry);
}

evinbox_rc kit_push_tick(evinbox *inbox, uint32_t value) {
    unsigned char payload[KIT_TICK_BYTES];
    evinbox_entry entry = {.kind = KIT_TICK, .payload = payload};
    entry.len = kit_tick(payload, value);
    return evinbox_push(inbox, &entry);
}

bool evinbox_kit_open(evinbox *inbox, kit_storage *storage, const kit_shape *shape) {
    const evplan *built = evinbox_kit_plan(shape);
    return built != NULL && evinbox_init(inbox, built, 0, storage->bytes);
}

bool kit_front_is_note(const evinbox *inbox, uint32_t text_bytes, unsigned char letter) {
    evinbox_entry entry;
    if (!evinbox_peek(inbox, &entry) || entry.kind != KIT_NOTE || entry.len != KIT_NOTE_FIXED + text_bytes) return false;
    for (uint32_t index = KIT_NOTE_FIXED; index < entry.len; index++) {
        if (entry.payload[index] != letter) return false;
    }
    return true;
}

static unsigned char saved_bytes[sizeof storage_area.bytes];
static evinbox saved_inbox;

void kit_snapshot(const evinbox *inbox) {
    saved_inbox = *inbox;
    memcpy(saved_bytes, inbox->bytes, inbox->cap);
}

bool kit_unchanged(const evinbox *inbox) {
    return memcmp(&saved_inbox, inbox, sizeof saved_inbox) == 0 && memcmp(saved_bytes, inbox->bytes, inbox->cap) == 0;
}

bool evinbox_kit_all_zero(const unsigned char *bytes, uint32_t length) {
    for (uint32_t index = 0; index < length; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

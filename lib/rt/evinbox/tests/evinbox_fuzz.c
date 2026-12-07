#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evinbox/tests/kit.h"

enum { CAP = 512, LIMIT = 16, TEXT = 64, MODEL_PAYLOAD = 80, FIELD_BYTES = 22, ENTRY_BYTES_DAMAGED = 10 };

typedef struct waiting {
    uint16_t kind;
    uint32_t len;
    unsigned char payload[MODEL_PAYLOAD];
} waiting;

typedef struct model {
    waiting items[LIMIT];
    uint32_t head;
    uint32_t count;
} model;

typedef struct fuzz_state {
    evinbox inbox;
    model queue;
    kit_storage *storage;
    bool damaged;
} fuzz_state;

static const size_t FIELD_OFFSETS[FIELD_BYTES] = {
    offsetof(evinbox, system),          offsetof(evinbox, system) + 1,      offsetof(evinbox, cap),
    offsetof(evinbox, cap) + 1,         offsetof(evinbox, cap) + 2,         offsetof(evinbox, cap) + 3,
    offsetof(evinbox, first),           offsetof(evinbox, first) + 1,       offsetof(evinbox, first) + 2,
    offsetof(evinbox, first) + 3,       offsetof(evinbox, end),             offsetof(evinbox, end) + 1,
    offsetof(evinbox, end) + 2,         offsetof(evinbox, end) + 3,         offsetof(evinbox, entries),
    offsetof(evinbox, entries) + 1,     offsetof(evinbox, entries) + 2,     offsetof(evinbox, entries) + 3,
    offsetof(evinbox, max_entries),     offsetof(evinbox, max_entries) + 1, offsetof(evinbox, max_entries) + 2,
    offsetof(evinbox, max_entries) + 3,
};

static _Alignas(8) unsigned char damaged_storage[CAP];
static fuzz_state state;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void model_push(model *queue, const evinbox_entry *entry) {
    waiting *slot = &queue->items[(queue->head + queue->count) % LIMIT];
    slot->kind = entry->kind;
    slot->len = entry->len;
    memcpy(slot->payload, entry->payload, entry->len);
    queue->count++;
}

static void agree(const evinbox *inbox, const model *queue) {
    evinbox_entry entry;
    const waiting *front = &queue->items[queue->head];
    require(evinbox_count(inbox) == queue->count);
    require(evinbox_peek(inbox, &entry) == (queue->count > 0));
    if (queue->count == 0) return;
    require(entry.kind == front->kind && entry.len == front->len);
    require(memcmp(entry.payload, front->payload, entry.len) == 0);
}

static void do_push(evinbox *inbox, model *queue, const uint8_t *chunk) {
    unsigned char payload[MODEL_PAYLOAD] = {0};
    evinbox_entry entry = {.kind = KIT_PING, .payload = payload};
    uint32_t text = chunk[1] % (TEXT + 1);
    if (chunk[0] % 3 == 1) entry.kind = KIT_TICK;
    if (chunk[0] % 3 == 2) entry.kind = KIT_NOTE;
    if (entry.kind == KIT_TICK) entry.len = kit_tick(payload, chunk[1]);
    if (entry.kind == KIT_NOTE) entry.len = kit_note(payload, text, (unsigned char)('a' + chunk[1] % 26));
    evinbox_rc result = evinbox_push(inbox, &entry);
    require(result == EVINBOX_OK || result == EVINBOX_FULL);
    require(result == EVINBOX_FULL ? queue->count > 0 : queue->count < LIMIT);
    if (result == EVINBOX_OK) model_push(queue, &entry);
}

static void do_step(evinbox *inbox, model *queue, const uint8_t *chunk) {
    switch (chunk[0] % 8) {
    case 0:
    case 1:
    case 2:
    case 3:
        do_push(inbox, queue, chunk);
        break;
    case 4:
    case 5:
    case 6:
        evinbox_take(inbox);
        if (queue->count > 0) {
            queue->head = (queue->head + 1) % LIMIT;
            queue->count--;
        }
        break;
    default:
        if (chunk[1] % 8 == 0) {
            evinbox_clear(inbox);
            memset(queue, 0, sizeof *queue);
        }
        break;
    }
}

static bool payload_inside(const evinbox_entry *entry) {
    uintptr_t start = (uintptr_t)damaged_storage;
    uintptr_t payload = (uintptr_t)entry->payload;
    return payload >= start && payload <= start + CAP && entry->len <= start + CAP - payload;
}

static void check_damaged(const evinbox *inbox) {
    evinbox_entry entry;
    bool sound = evinbox_sound(inbox);
    bool peeked = evinbox_peek(inbox, &entry);
    require(peeked == (sound && evinbox_count(inbox) > 0));
    if (peeked) require(payload_inside(&entry));
}

static void damage(evinbox *inbox, uint8_t where, uint8_t value) {
    uint32_t position = where / 8u;
    uint32_t inside;
    if (inbox->bytes != damaged_storage) {
        memcpy(damaged_storage, inbox->bytes, CAP);
        inbox->bytes = damaged_storage;
    }
    if (position < FIELD_BYTES) {
        ((unsigned char *)inbox)[FIELD_OFFSETS[position]] = value;
        return;
    }
    inside = (position - FIELD_BYTES) % ENTRY_BYTES_DAMAGED;
    if ((uint64_t)inbox->first + inside < CAP) damaged_storage[inbox->first + inside] = value;
}

static void damaged_step(evinbox *inbox, const uint8_t *chunk) {
    unsigned char payload[MODEL_PAYLOAD] = {0};
    evinbox_entry entry = {.kind = KIT_TICK, .payload = payload};
    bool sound = evinbox_sound(inbox);
    if (chunk[0] % 8 < 4) {
        entry.len = kit_tick(payload, chunk[1]);
        (void)evinbox_push(inbox, &entry);
        return;
    }
    if (chunk[0] % 8 < 7) {
        evinbox_take(inbox);
        return;
    }
    evinbox_clear(inbox);
    if (sound) require(evinbox_kit_all_zero(damaged_storage, CAP));
}

static bool is_damage(const uint8_t *chunk) {
    return chunk[0] % 8 == 7 && chunk[1] % 8 != 0;
}

static size_t one_operation(const uint8_t *data, size_t size, size_t offset) {
    const uint8_t *chunk = data + offset;
    offset += 2;
    if (is_damage(chunk) && offset < size) {
        damage(&state.inbox, chunk[1], data[offset]);
        state.damaged = true;
        check_damaged(&state.inbox);
        return offset + 1;
    }
    if (state.damaged) {
        damaged_step(&state.inbox, chunk);
        check_damaged(&state.inbox);
        return offset;
    }
    do_step(&state.inbox, &state.queue, chunk);
    agree(&state.inbox, &state.queue);
    require(evinbox_kit_guards_hold(state.storage, CAP));
    if (state.queue.count == 0) require(evinbox_kit_all_zero(state.storage->bytes, CAP));
    return offset;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const kit_shape shape = {.inbox_bytes = CAP, .inbox_inputs = LIMIT, .text_max = TEXT};
    size_t offset = 0;
    memset(&state, 0, sizeof state);
    state.storage = kit_storage_open(CAP);
    require(evinbox_kit_open(&state.inbox, state.storage, &shape));
    while (offset + 2 <= size) offset = one_operation(data, size, offset);
    return 0;
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evinbox/tests/kit.h"

enum { CAP = 512, LIMIT = 16, TEXT = 64, MODEL_PAYLOAD = 80 };

typedef struct {
    uint16_t kind;
    uint32_t len;
    unsigned char payload[MODEL_PAYLOAD];
} waiting;

typedef struct {
    waiting items[LIMIT];
    uint32_t head;
    uint32_t count;
} model;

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

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const kit_shape shape = {.inbox_bytes = CAP, .inbox_inputs = LIMIT, .text_max = TEXT};
    kit_storage *storage = kit_storage_open(CAP);
    evinbox inbox;
    static model queue;
    memset(&queue, 0, sizeof queue);
    require(kit_open(&inbox, storage, &shape));
    for (size_t offset = 0; offset + 2 <= size; offset += 2) {
        do_step(&inbox, &queue, data + offset);
        agree(&inbox, &queue);
        require(kit_guards_hold(storage, CAP));
        if (queue.count == 0) require(kit_all_zero(storage->bytes, CAP));
    }
    return 0;
}

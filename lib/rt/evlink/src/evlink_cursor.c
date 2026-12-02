#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evlink/src/evlink_internal.h"

evlink_rc evlink_file_rc(rawfile_rc result) {
    if (result == RAWFILE_END) return EVLINK_END;
    if (result == RAWFILE_CORRUPT) return EVLINK_CORRUPT;
    if (result == RAWFILE_ARG) return EVLINK_ARG;
    return EVLINK_IO;
}

static bool cursor_at_next(evlink *links, uint16_t target) {
    evlink_target *slot = &links->targets[target];
    unsigned char *window = links->args.windows + (uint64_t)target * links->args.window_bytes;
    if (slot->cursor.window != NULL && slot->cursor.offset == slot->next) return true;
    return rawfile_cursor_init(&slot->cursor, window, links->args.window_bytes, slot->next);
}

evlink_rc evlink_find(evlink *links, uint16_t target) {
    evlink_target *slot = &links->targets[target];
    if (slot->ready) return EVLINK_OK;
    if (!slot->known || !cursor_at_next(links, target)) return EVLINK_ARG;
    for (;;) {
        rawfile_rc result = rawfile_next(links->args.file, &slot->cursor, &slot->record);
        if (result == RAWFILE_END) slot->next = slot->cursor.offset;
        if (result != RAWFILE_OK) return evlink_file_rc(result);
        if (evlink_routed(links, &slot->record, target, &slot->kind)) {
            slot->next = slot->record.offset;
            slot->ready = true;
            return EVLINK_OK;
        }
        slot->next = slot->cursor.offset;
    }
}

static bool target_usable(const evlink *links, uint16_t target) {
    return links != NULL && target < evlink_system_total(links);
}

evlink_rc evlink_peek(evlink *links, uint16_t target, evlink_delivery *delivery) {
    evlink_rc result;
    if (!target_usable(links, target) || delivery == NULL) return EVLINK_ARG;
    result = evlink_find(links, target);
    if (result != EVLINK_OK) return result;
    delivery->target = target;
    delivery->kind = links->targets[target].kind;
    delivery->record = links->targets[target].record;
    return EVLINK_OK;
}

void evlink_take(evlink *links, uint16_t target) {
    evlink_target *slot;
    if (!target_usable(links, target)) return;
    slot = &links->targets[target];
    if (!slot->ready) return;
    slot->next = slot->record.offset + slot->record.size;
    slot->ready = false;
}

uint64_t evlink_pending(evlink *links, uint16_t target) {
    evlink_target *slot;
    uint64_t saved;
    uint64_t count = 0;
    if (!target_usable(links, target)) return 0;
    slot = &links->targets[target];
    saved = slot->next;
    while (evlink_find(links, target) == EVLINK_OK) {
        count++;
        evlink_take(links, target);
    }
    slot->next = saved;
    slot->ready = false;
    return count;
}

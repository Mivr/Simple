#include <stdbool.h>
#include <stdint.h>
#include <string.h>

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

static bool slot_found(evlink *links, uint16_t target) {
    evlink_target *slot = &links->targets[target];
    if (!evlink_routed(links, &slot->record, target, &slot->kind)) return false;
    slot->next = slot->record.offset;
    slot->ready = true;
    return true;
}

static bool in_area(const evlink *links, uint64_t offset) {
    return links->area != NULL && offset >= links->area_base && offset - links->area_base < links->area_used;
}

static evlink_rc area_find(evlink *links, uint16_t target) {
    evlink_target *slot = &links->targets[target];
    unsigned char *window = links->args.windows + (uint64_t)target * links->args.window_bytes;
    while (in_area(links, slot->next)) {
        const unsigned char *bytes = links->area + (slot->next - links->area_base);
        uint64_t left = links->area_used - (slot->next - links->area_base);
        uint32_t size = evlink_load32(bytes + sizeof(uint32_t));
        if (size > left || size > links->args.window_bytes) return EVLINK_END;
        slot->cursor.window = NULL;
        memcpy(window, bytes, size);
        if (!rawfile_parse(window, size, slot->next, &slot->record)) return EVLINK_CORRUPT;
        if (slot_found(links, target)) return EVLINK_OK;
        slot->next += slot->record.size;
    }
    return EVLINK_END;
}

static bool past_file(const evlink *links, uint64_t offset) {
    return links->area != NULL && offset > links->area_base;
}

static evlink_rc file_end(evlink *links, uint16_t target) {
    links->targets[target].next = links->targets[target].cursor.offset;
    return links->area != NULL ? area_find(links, target) : EVLINK_END;
}

evlink_rc evlink_find(evlink *links, uint16_t target) {
    evlink_target *slot = &links->targets[target];
    if (slot->ready) return EVLINK_OK;
    if (!slot->known) return EVLINK_ARG;
    if (past_file(links, slot->next)) return area_find(links, target);
    if (!cursor_at_next(links, target)) return EVLINK_ARG;
    for (;;) {
        rawfile_rc result = rawfile_next(links->args.file, &slot->cursor, &slot->record);
        if (result == RAWFILE_END) return file_end(links, target);
        if (result != RAWFILE_OK) return evlink_file_rc(result);
        if (slot_found(links, target)) return EVLINK_OK;
        slot->next = slot->cursor.offset;
    }
}

void evlink_area(evlink *links, const unsigned char *area, uint64_t base, uint32_t used) {
    if (links == NULL) return;
    links->area = area;
    links->area_base = base;
    links->area_used = used;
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

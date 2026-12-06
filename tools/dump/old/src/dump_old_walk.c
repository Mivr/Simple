#include "tools/dump/old/src/dump_old_walk.h"

const void *dump_old_walk_next(const dump_old_walk *walk, const void *previous) {
    const unsigned char *bytes = walk->base;
    const void *best = NULL;
    for (size_t index = 0; index < walk->count; index++) {
        const void *item = bytes + index * walk->stride;
        if (!walk->used(item)) continue;
        if (previous != NULL && walk->order(item, previous) <= 0) continue;
        if (best == NULL || walk->order(item, best) < 0) best = item;
    }
    return best;
}

int dump_old_order_unsigned(uint64_t left, uint64_t right) {
    return (left > right) - (left < right);
}

int dump_old_order_signed(int64_t left, int64_t right) {
    return (left > right) - (left < right);
}

size_t dump_old_clamp(uint32_t count, size_t capacity) {
    return count < capacity ? count : capacity;
}

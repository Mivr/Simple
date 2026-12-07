#include "tools/dump/new/money/src/dump_money_parts.h"

const void *dump_money_walk_next(const dump_money_walk *walk, const void *previous) {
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

int dump_money_order_unsigned(uint64_t left, uint64_t right) {
    return (left > right) - (left < right);
}

int dump_money_order_signed(int64_t left, int64_t right) {
    return (left > right) - (left < right);
}

size_t dump_money_clamp(uint32_t count, size_t capacity) {
    return count < capacity ? count : capacity;
}

core_str_t dump_money_bounded(const char *text, uint32_t length, size_t capacity) {
    return (core_str_t){text, dump_money_clamp(length, capacity)};
}

#ifndef DUMP_OLD_SRC_WALK_H
#define DUMP_OLD_SRC_WALK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/dump/old/dump_old.h"

typedef struct dump_old_walk {
    const void *base;
    size_t stride;
    size_t count;
    bool (*used)(const void *item);
    int (*order)(const void *left, const void *right);
} dump_old_walk;

const void *dump_old_walk_next(const dump_old_walk *walk, const void *previous);
int dump_old_order_unsigned(uint64_t left, uint64_t right);
int dump_old_order_signed(int64_t left, int64_t right);
size_t dump_old_clamp(uint32_t count, size_t capacity);
#endif

#ifndef SYSTEMS_MONEY_BOOKS_VIEW_DEVICES_TESTS_VIEW_DEVICES_FUZZ_SEED_H
#define SYSTEMS_MONEY_BOOKS_VIEW_DEVICES_TESTS_VIEW_DEVICES_FUZZ_SEED_H

#include <stddef.h>
#include <stdint.h>

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t index;
    uint64_t state;
} fuzz_cursor;

fuzz_cursor fuzz_start(const uint8_t *data, size_t size);
uint8_t fuzz_byte(fuzz_cursor *source);
uint32_t fuzz_pick(fuzz_cursor *source, size_t count);
uint32_t fuzz_word(fuzz_cursor *source);
int64_t fuzz_wide(fuzz_cursor *source);
void fuzz_seed_world(fuzz_cursor *source);

#endif

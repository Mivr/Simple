#ifndef SYSTEMS_MONEY_BOOKS_VIEW_MATCH_TESTS_VIEW_MATCH_FUZZ_SEED_H
#define SYSTEMS_MONEY_BOOKS_VIEW_MATCH_TESTS_VIEW_MATCH_FUZZ_SEED_H

#include <stddef.h>
#include <stdint.h>

enum { FUZZ_LINES = 6, FUZZ_ENTRIES = 3, FUZZ_INVOICES = 3, FUZZ_REQUESTS = 2, FUZZ_MATCHES = 5, FUZZ_FLOOD = 260 };

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t index;
    uint64_t state;
} fuzz_cursor;

fuzz_cursor match_fuzz_start(const uint8_t *data, size_t size);
uint8_t match_fuzz_byte(fuzz_cursor *source);
uint32_t match_fuzz_pick(fuzz_cursor *source, size_t count);
uint32_t match_fuzz_word(fuzz_cursor *source);
int64_t fuzz_wide(fuzz_cursor *source);
void match_fuzz_seed_world(fuzz_cursor *source);

#endif

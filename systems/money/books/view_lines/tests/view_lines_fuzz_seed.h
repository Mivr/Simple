#ifndef SYSTEMS_MONEY_BOOKS_VIEW_LINES_TESTS_VIEW_LINES_FUZZ_SEED_H
#define SYSTEMS_MONEY_BOOKS_VIEW_LINES_TESTS_VIEW_LINES_FUZZ_SEED_H

#include <stddef.h>
#include <stdint.h>

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t index;
    uint64_t state;
} fuzz_cursor;

fuzz_cursor view_lines_fuzz_start(const uint8_t *data, size_t size);
uint8_t view_lines_fuzz_byte(fuzz_cursor *source);
uint32_t view_lines_fuzz_pick(fuzz_cursor *source, size_t count);
uint32_t view_lines_fuzz_word(fuzz_cursor *source);
int64_t view_lines_fuzz_wide(fuzz_cursor *source);
void fuzz_seed_book(fuzz_cursor *source, uint32_t run);
void fuzz_seed_cash(fuzz_cursor *source);
void fuzz_seed_matches(fuzz_cursor *source);
void view_lines_fuzz_poke(fuzz_cursor *source);

#endif

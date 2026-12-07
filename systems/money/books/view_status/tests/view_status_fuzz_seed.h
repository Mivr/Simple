#ifndef SYSTEMS_MONEY_BOOKS_VIEW_STATUS_TESTS_VIEW_STATUS_FUZZ_SEED_H
#define SYSTEMS_MONEY_BOOKS_VIEW_STATUS_TESTS_VIEW_STATUS_FUZZ_SEED_H

#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/monthcheck/monthcheck.h"

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t index;
    uint64_t state;
} fuzz_cursor;

fuzz_cursor view_status_fuzz_start(const uint8_t *data, size_t size);
uint8_t view_status_fuzz_byte(fuzz_cursor *source);
uint32_t view_status_fuzz_pick(fuzz_cursor *source, size_t count);
uint32_t view_status_fuzz_word(fuzz_cursor *source);
int64_t view_status_fuzz_wide(fuzz_cursor *source);
const char *fuzz_day_text(fuzz_cursor *source);
void fuzz_seed_world(fuzz_cursor *source);
void fuzz_seed_marks(fuzz_cursor *source);
void fuzz_seed_closed(fuzz_cursor *source);
void fuzz_poke(fuzz_cursor *source);
void fuzz_list(fuzz_cursor *source, monthcheck_list *list);

#endif

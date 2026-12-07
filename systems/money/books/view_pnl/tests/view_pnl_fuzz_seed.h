#ifndef SYSTEMS_MONEY_BOOKS_VIEW_PNL_TESTS_VIEW_PNL_FUZZ_SEED_H
#define SYSTEMS_MONEY_BOOKS_VIEW_PNL_TESTS_VIEW_PNL_FUZZ_SEED_H

#include <stddef.h>
#include <stdint.h>

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t index;
    uint64_t state;
} fuzz_cursor;

fuzz_cursor view_pnl_fuzz_start(const uint8_t *data, size_t size);
uint8_t view_pnl_fuzz_byte(fuzz_cursor *source);
uint32_t view_pnl_fuzz_pick(fuzz_cursor *source, size_t count);
uint32_t view_pnl_fuzz_word(fuzz_cursor *source);
int64_t view_pnl_fuzz_wide(fuzz_cursor *source);
int64_t view_pnl_fuzz_modest(fuzz_cursor *source);
void view_pnl_fuzz_seed_world(fuzz_cursor *source);
const char *view_pnl_fuzz_month(fuzz_cursor *source);
const char *fuzz_eik(fuzz_cursor *source);

#endif

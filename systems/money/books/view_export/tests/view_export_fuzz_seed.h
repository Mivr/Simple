#ifndef SYSTEMS_MONEY_BOOKS_VIEW_EXPORT_TESTS_VIEW_EXPORT_FUZZ_SEED_H
#define SYSTEMS_MONEY_BOOKS_VIEW_EXPORT_TESTS_VIEW_EXPORT_FUZZ_SEED_H

#include <stddef.h>
#include <stdint.h>

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t index;
    uint64_t state;
} fuzz_cursor;

fuzz_cursor view_export_fuzz_start(const uint8_t *data, size_t size);
uint8_t view_export_fuzz_byte(fuzz_cursor *source);
uint32_t fuzz_pick(fuzz_cursor *source, size_t count);
int64_t fuzz_modest(fuzz_cursor *source);
const char *fuzz_month(fuzz_cursor *source);
const char *fuzz_night(fuzz_cursor *source);
const char *view_export_fuzz_name(fuzz_cursor *source);
void view_export_fuzz_seed_world(fuzz_cursor *source);
void fuzz_seed_money(fuzz_cursor *source);
void view_export_fuzz_seed_matches(fuzz_cursor *source);
void fuzz_seed_fiscal(fuzz_cursor *source);
void fuzz_seed_months(fuzz_cursor *source);

#endif

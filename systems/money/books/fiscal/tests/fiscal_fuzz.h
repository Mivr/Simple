#ifndef SYSTEMS_MONEY_BOOKS_FISCAL_TESTS_FISCAL_FUZZ_H
#define SYSTEMS_MONEY_BOOKS_FISCAL_TESTS_FISCAL_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/fiscal/tests/fiscal_model.h"

enum { FUZZ_SEED_BYTES = 16, FUZZ_RECORD_BYTES = 128, FUZZ_PRELUDES = 4 };

typedef struct fuzz_record {
    uint16_t kind;
    uint32_t length;
    _Alignas(8) unsigned char bytes[FUZZ_RECORD_BYTES];
} fuzz_record;

typedef struct fuzz_draw {
    uint64_t state;
} fuzz_draw;

fuzz_draw fuzz_start(const uint8_t *seed);
uint32_t fiscal_fuzz_pick(fuzz_draw *draw, uint32_t count);
int32_t fiscal_fuzz_month(fuzz_draw *draw);
int32_t fiscal_fuzz_day(fuzz_draw *draw);
int64_t fuzz_amount(fuzz_draw *draw);
void fiscal_fuzz_prelude(fiscal_book *book, uint8_t selector);
void fiscal_fuzz_stored(const uint8_t *seed, fuzz_record *record);
void fuzz_input(const uint8_t *seed, fuzz_record *record);
void fuzz_device_fields(fuzz_draw *draw, books_fiscal_device_set *device);
void fuzz_report_fields(fuzz_draw *draw, books_fiscal_report_set *report);

#endif

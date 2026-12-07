#ifndef SYSTEMS_MONEY_BOOKS_MONTHEND_TESTS_MONTHEND_FUZZ_H
#define SYSTEMS_MONEY_BOOKS_MONTHEND_TESTS_MONTHEND_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/monthend/tests/monthend_model.h"

enum { FUZZ_SEED_BYTES = 16, FUZZ_STORED_MAX = 12, FUZZ_REQUESTS_MAX = 6, FUZZ_POOL_MONTHS = 14 };

typedef union fuzz_payload {
    books_monthend_marked marked;
    books_monthend_closed closed;
    books_monthend_reopened reopened;
    books_monthend_class_set class_set;
    books_monthend_rejected rejected;
    books_monthend_confirm confirm;
    books_monthend_set_supplier_class supplier;
    books_monthend_reopen reopen;
} fuzz_payload;

typedef struct fuzz_record {
    uint16_t kind;
    uint32_t length;
    int64_t time_us;
    bool close_check;
    fuzz_payload body;
} fuzz_record;

void monthend_fuzz_require(bool holds);
void fuzz_pools(void);
int32_t fuzz_pool_month(uint32_t index);
void monthend_fuzz_read_stored(const uint8_t *seed, fuzz_record *record);
void fuzz_read_request(const uint8_t *seed, fuzz_record *record);
void monthend_fuzz_preset(uint8_t flags, monthend_months *state);

#endif

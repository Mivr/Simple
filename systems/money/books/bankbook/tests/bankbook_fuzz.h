#ifndef SYSTEMS_MONEY_BOOKS_BANKBOOK_TESTS_BANKBOOK_FUZZ_H
#define SYSTEMS_MONEY_BOOKS_BANKBOOK_TESTS_BANKBOOK_FUZZ_H

#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/bankbook/tests/bankbook_model.h"

enum { FUZZ_OPS_MAX = 32, FUZZ_DAYS = 12 };

typedef struct fuzz_op {
    const uint8_t *bytes;
    size_t count;
} fuzz_op;

void fuzz_require(bool holds);
int32_t fuzz_day(uint8_t choice);
void fuzz_stored(model_book *model, uint8_t choice);
void fuzz_account(model_book *model, const fuzz_op *step);
void fuzz_statement(model_book *model, const fuzz_op *step);
void fuzz_lines(model_book *model, const fuzz_op *step);
void fuzz_month(model_book *model, const fuzz_op *step);
void fuzz_void(model_book *model, const fuzz_op *step);
void fuzz_same_counts(const model_book *model);

#endif

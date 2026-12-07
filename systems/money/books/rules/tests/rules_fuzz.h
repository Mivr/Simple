#ifndef SYSTEMS_MONEY_BOOKS_RULES_TESTS_RULES_FUZZ_H
#define SYSTEMS_MONEY_BOOKS_RULES_TESTS_RULES_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/rules/tests/rules_model.h"

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_reader;

void rules_fuzz_require(bool holds);
uint8_t fuzz_take(fuzz_reader *reader);
void fuzz_decode(fuzz_reader *reader, model_world *world, model_range *range);
void rules_fuzz_build(const model_world *world);

#endif

#ifndef SYSTEMS_MONEY_POS_CHANGES_TESTS_CHANGES_FUZZ_H
#define SYSTEMS_MONEY_POS_CHANGES_TESTS_CHANGES_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/changes/tests/changes_bench.h"
#include "systems/money/pos/changes/tests/changes_model.h"

enum { FUZZ_HEADER_BYTES = 8, FUZZ_RECORD_BYTES = 24, FUZZ_RECORDS_MAX = 12, FUZZ_INPUTS_MAX = 3, FUZZ_PAYLOAD_BYTES = 256, FUZZ_VARIANTS = 5 };

typedef struct fuzz_input {
    uint16_t kind;
    uint32_t bytes;
} fuzz_input;

void changes_fuzz_require(bool holds);
uint32_t changes_fuzz_id(uint8_t selector);
uint32_t changes_fuzz_word(const uint8_t *bytes);
void fuzz_name(char *field, size_t bytes, uint8_t selector, bool valid_only);
bool changes_fuzz_stored(const uint8_t *record, unsigned char *payload, fuzz_input *input);
bool fuzz_delivered(const uint8_t *record, unsigned char *payload, fuzz_input *input);
void fuzz_seed(items_menu *menu, unsigned variant);

#endif

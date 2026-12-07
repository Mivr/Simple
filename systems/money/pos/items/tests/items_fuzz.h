#ifndef SYSTEMS_MONEY_POS_ITEMS_TESTS_ITEMS_FUZZ_H
#define SYSTEMS_MONEY_POS_ITEMS_TESTS_ITEMS_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/items/tests/items_bench.h"

enum { FUZZ_HEADER_BYTES = 2, FUZZ_RECORD_BYTES = 16, FUZZ_RECORDS_MAX = 12, FUZZ_INPUTS_MAX = 3, FUZZ_KINDS = 17 };

typedef struct fuzz_item {
    uint32_t key;
    uint32_t pos_id;
    bool gone;
    bool deleted;
    bool retired;
} fuzz_item;

typedef struct fuzz_model {
    fuzz_item items[POS_ITEMS_CAP];
    uint32_t groups[POS_GROUPS_CAP];
    uint32_t n_items;
    uint32_t n_groups;
    uint32_t n_unapplied;
    uint32_t n_rejected;
    uint32_t next_key;
    bool exact;
} fuzz_model;

void items_fuzz_require(bool holds);
uint32_t items_fuzz_word(const uint8_t *bytes);
uint32_t items_fuzz_extreme(uint8_t selector, uint32_t raw);
uint32_t fuzz_group(uint8_t selector, uint32_t raw);
void items_fuzz_text(char *field, size_t bytes, uint8_t selector);

void items_fuzz_fold_record(fuzz_model *model, const uint8_t *record);

void items_fuzz_model_reset(fuzz_model *model);
void fuzz_model_apply(fuzz_model *model, uint16_t kind, const unsigned char *payload);
void fuzz_model_check(const fuzz_model *model, const items_menu *menu);
void fuzz_counts_check(const items_menu *menu);
uint32_t fuzz_model_gone_run(const fuzz_model *model, const uint32_t bounds[2], uint32_t most, uint32_t *keys);

#endif

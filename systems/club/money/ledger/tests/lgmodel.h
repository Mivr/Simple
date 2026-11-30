#ifndef LEDGER_TESTS_LGMODEL_H
#define LEDGER_TESTS_LGMODEL_H

#include "systems/club/money/ledger/ledger.h"

enum { LGM_COUNT_LINE = 0x8000, LGM_NO_LINE = 0xFFFF };

typedef struct {
    int32_t night;
    int32_t amount_cents;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
    bool voided;
    bool replaced;
} lgm_entry_t;

typedef struct {
    int32_t night;
    int32_t counted_cents;
    uint32_t correction;
} lgm_count_t;

typedef struct {
    lgm_entry_t entries[LEDGER_ENTRIES_CAP + 1];
    lgm_count_t counts[LEDGER_COUNTS_CAP + 1];
    uint16_t order[LEDGER_LINES_CAP];
    uint32_t n_entries;
    uint32_t n_counts;
    uint32_t n_lines;
    uint32_t n_voids;
} lgm_t;

void lgm_reset(lgm_t *model);
uint8_t lgm_entry_refusal(const lgm_t *model, const ledger_entry_t *entry);
uint32_t lgm_add_entry(lgm_t *model, const ledger_entry_t *entry);
uint8_t lgm_void_refusal(const lgm_t *model, uint32_t entry, uint8_t flags);
void lgm_void(lgm_t *model, uint32_t entry);
uint8_t lgm_count_refusal(const lgm_t *model, int32_t night);
uint32_t lgm_add_count(lgm_t *model, int32_t night, int32_t counted_cents, bool settle);
int64_t lgm_balance_before(const lgm_t *model, uint32_t line);
int64_t lgm_balance_after_night(const lgm_t *model, int32_t night);
int64_t lgm_cell(const lgm_t *model, int32_t from_night, int32_t to_night, uint8_t direction, uint8_t kind,
                 uint8_t category, uint32_t *entries);
uint32_t lgm_voided_between(const lgm_t *model, int32_t from_night, int32_t to_night);
#endif

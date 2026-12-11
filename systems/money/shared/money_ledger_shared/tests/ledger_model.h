#ifndef SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_TESTS_LEDGER_MODEL_H
#define SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_TESTS_LEDGER_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/catalog/money_catalog.h"

enum {
    MODEL_ENTRIES = 6144,
    MODEL_COUNTS = 512,
    MODEL_VOIDS = 512,
    MODEL_LINES = 6656,
    MODEL_POOL = 1048576,
    MODEL_COUNT_LINE = 0x8000,
    MODEL_NIGHT_FIRST = 10957,
    MODEL_NIGHT_LAST = 47481,
    MODEL_VOIDED = 16,
    MODEL_FROM_COUNT = 4,
    MODEL_BEFORE_COUNT = 2,
    MODEL_IMPORTED = 8,
    MODEL_TEXT_NONE = 0,
    MODEL_TEXT_STORED = 1,
    MODEL_TEXT_PARTIAL = 2,
    MODEL_TEXT_NOT_HELD = 3,
    MODEL_PAGE = 64
};

typedef struct model_text {
    uint32_t offset;
    uint16_t note_len;
    uint8_t counterparty_len;
    uint8_t state;
} model_text;

typedef struct model_entry {
    int32_t night;
    int32_t amount_cents;
    uint32_t recorded_by;
    uint32_t import_key;
    int64_t recorded_utc;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
    uint8_t flags;
    model_text text;
} model_entry;

typedef struct model_count {
    int32_t night;
    int32_t counted_cents;
    uint32_t recorded_by;
    uint32_t import_key;
    uint32_t correction_entry;
    int32_t coins_cents;
    int64_t counted_utc;
    int64_t book_cents;
    uint16_t pieces[9];
    uint8_t flags;
    uint8_t text_missing;
    model_text text;
} model_count;

typedef struct model_void {
    uint32_t entry;
    uint32_t voided_by;
    int64_t voided_utc;
    uint32_t replaced_by;
    uint8_t flags;
    model_text text;
} model_void;

typedef struct model {
    model_entry entries[MODEL_ENTRIES];
    model_count counts[MODEL_COUNTS];
    model_void voids[MODEL_VOIDS];
    uint16_t order[MODEL_LINES];
    uint32_t n_entries;
    uint32_t n_counts;
    uint32_t n_voids;
    uint32_t n_lines;
    uint32_t n_rejected;
    uint32_t n_refused;
    uint32_t pool_used;
    uint8_t pool[MODEL_POOL];
} model;

typedef struct model_input {
    int64_t time_us;
    const uint8_t *tail;
    uint32_t tail_length;
} model_input;

void model_reset(model *held);
void model_entry_fact(model *held, const model_input *input, const money_ledger_entry_added *fixed);
void model_void_fact(model *held, const model_input *input, const money_ledger_entry_voided *fixed);
void model_count_fact(model *held, const model_input *input, const money_ledger_count_recorded *fixed);
void model_rejected_fact(model *held);
bool model_fact(model *held, uint16_t kind, const model_input *whole);

int32_t ledger_shared_model_line_night(const model *held, uint16_t line);
int64_t ledger_shared_model_signed(const model_entry *entry);

#endif

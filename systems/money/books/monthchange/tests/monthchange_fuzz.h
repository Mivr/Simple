#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHANGE_TESTS_MONTHCHANGE_FUZZ_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHANGE_TESTS_MONTHCHANGE_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/monthchange/tests/monthchange_bench.h"
#include "systems/money/books/monthcheck/tests/monthcheck_fuzz.h"

enum { CHANGE_RAISED_MAX = 256 };

typedef struct change_pair {
    int32_t month;
    uint8_t closes;
    uint8_t reserved[3];
} change_pair;

typedef struct change_slot {
    uint64_t seq;
    change_pair pair;
    uint8_t used;
    uint8_t reserved[7];
} change_slot;

typedef struct change_model {
    change_slot slots[MONTHCHANGE_PENDING_CAP];
    change_pair raised[CHANGE_RAISED_MAX];
    uint32_t raised_count;
    uint32_t ignored;
    uint32_t full;
} change_model;

void change_model_reset(change_model *model);
bool change_subject_valid(const uint8_t subject[BOOKS_SUBJECT_BYTES], change_pair *pair);
void change_model_raise(change_model *model, uint64_t seq, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
void change_model_opened(change_model *model, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
void change_model_release(change_model *model, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
const change_slot *change_model_by_seq(const change_model *model, uint64_t seq);
bool change_model_free(const change_model *model, change_pair pair);
bool change_model_room(const change_model *model);
void change_model_compare(const change_model *model, const monthchange_raises *live);

#endif

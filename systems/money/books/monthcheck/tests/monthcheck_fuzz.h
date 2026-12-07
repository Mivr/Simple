#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHECK_TESTS_MONTHCHECK_FUZZ_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHECK_TESTS_MONTHCHECK_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/monthcheck/src/monthcheck_glue.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

enum {
    MODEL_SLOTS = 32,
    MODEL_RAISED_MAX = 256,
    MODEL_SYSTEM = 2,
    MODEL_FIRST_DAY = 10957,
    MODEL_LAST_DAY = 47481,
    MODEL_CLOSE_FROM = 8,
    MODEL_MONTH_ROWS = 240
};

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_cursor;

typedef struct model_slot {
    uint64_t seq;
    uint16_t kind;
    uint8_t used;
    uint8_t subject[BOOKS_SUBJECT_BYTES];
} model_slot;

typedef struct model_pair {
    uint16_t kind;
    uint8_t subject[BOOKS_SUBJECT_BYTES];
} model_pair;

typedef struct model_book {
    model_slot slots[MODEL_SLOTS];
    model_pair raised[MODEL_RAISED_MAX];
    uint32_t raised_count;
    uint32_t ignored;
    uint32_t full;
} model_book;

typedef struct model_close {
    uint8_t first;
    uint8_t late;
} model_close;

void monthcheck_fuzz_require(bool holds);
uint8_t monthcheck_fuzz_byte(fuzz_cursor *cursor);
void fuzz_bytes(fuzz_cursor *cursor, void *bytes, size_t length);
uint32_t monthcheck_fuzz_word(fuzz_cursor *cursor);
int64_t monthcheck_fuzz_amount(fuzz_cursor *cursor);
int32_t fuzz_day(fuzz_cursor *cursor);
int32_t monthcheck_fuzz_month(fuzz_cursor *cursor);

void monthcheck_model_reset(model_book *book);
bool model_books_kind(uint16_t kind);
bool model_pair_valid(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
void model_raise(model_book *book, uint64_t seq, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
void monthcheck_model_opened(model_book *book, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
void model_release(model_book *book, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
const model_slot *model_slot_by_seq(const model_book *book, uint64_t seq);
bool model_free_pair(const model_book *book, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
bool model_has_room(const model_book *book);
int64_t monthcheck_model_seconds(int64_t time_us);
bool monthcheck_model_call_holds(const call_request *call);
model_close model_close_rule(const monthend_months *months, const books_monthend_close *request, int64_t time_us);

void monthcheck_stored_fold(fuzz_cursor *cursor, uint8_t choice);
void monthcheck_fuzz_time(fuzz_cursor *cursor);
void close_request(fuzz_cursor *cursor);

#endif

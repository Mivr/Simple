#ifndef SYSTEMS_MONEY_BOOKS_PLANNER_TESTS_PLANNER_FUZZ_H
#define SYSTEMS_MONEY_BOOKS_PLANNER_TESTS_PLANNER_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/planner/tests/planner_world.h"

enum { MODEL_LINES = 48, MODEL_MONTHS = 12, MODEL_MATCHES = 256, MODEL_FIRST_DAY = 20454, MODEL_DAYS = 334 };

typedef struct {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_cursor;

typedef struct {
    int64_t cents;
    int32_t day;
    uint8_t voided;
    uint8_t reserved[3];
    uint32_t match;
} model_line;

typedef struct {
    model_line lines[MODEL_LINES];
    int32_t closed[MODEL_MONTHS];
    uint32_t match_line[MODEL_MATCHES + 1];
    uint8_t dissolved[MODEL_MATCHES + 1];
    uint32_t n_lines;
    uint32_t n_closed;
    uint32_t n_matches;
} model_world;

typedef struct {
    uint8_t outcome;
    uint8_t refusal;
    uint8_t reopens;
    uint8_t reserved;
    uint32_t match;
    uint32_t total;
} model_answer;

void fuzz_require(bool held);
uint8_t fuzz_byte(fuzz_cursor *cursor);
uint32_t fuzz_word(fuzz_cursor *cursor);
int64_t fuzz_wide(fuzz_cursor *cursor);
int64_t fuzz_cents(fuzz_cursor *cursor);
int32_t fuzz_extreme_day(fuzz_cursor *cursor);

int32_t model_month_first(int32_t day);
void model_reset(model_world *model);
bool model_closed(const model_world *model, int32_t day);
bool model_close(model_world *model, int32_t month_day);
bool model_add_line(model_world *model, int64_t cents, int32_t day);
model_answer model_fee_match(const model_world *model, uint32_t line);
model_answer model_given_match(const model_world *model, uint32_t line, int64_t given);
model_answer model_void_line(const model_world *model, uint32_t line);
model_answer model_unmatch(const model_world *model, uint32_t match);
void model_apply(model_world *model, uint16_t kind, uint32_t ref, const model_answer *answer);

void fuzz_check_answer(uint16_t kind, const call_request *call, const model_answer *expected);
void fuzz_check_sound(uint16_t kind, const call_request *call);
void stored_fold(fuzz_cursor *cursor);
void wild_request(fuzz_cursor *cursor);

#endif

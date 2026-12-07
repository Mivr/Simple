#ifndef SYSTEMS_MONEY_BOOKS_MONTHEND_TESTS_MONTHEND_MODEL_H
#define SYSTEMS_MONEY_BOOKS_MONTHEND_TESTS_MONTHEND_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/monthend/tests/monthend_bench.h"

enum { MODEL_RECORDS = 3, MODEL_VALID = 0, MODEL_SAME = 254 };

typedef struct model_record {
    uint16_t kind;
    uint32_t length;
    unsigned char bytes[SINK_RECORD_BYTES];
} model_record;

typedef struct model_output {
    model_record record[MODEL_RECORDS];
    uint32_t count;
} model_output;

typedef struct model_input {
    uint16_t kind;
    const void *payload;
    int64_t time_us;
} model_input;

int64_t model_seconds(int64_t time_us);
bool model_call_holds(const call_request *call);
uint8_t model_mark_rules(const books_monthend_marked *mark, int64_t seconds);
uint8_t model_close_rules(const books_monthend_closed *closing, int64_t seconds);
uint8_t model_reopen_rules(const books_monthend_reopened *reopen, int64_t seconds);
bool model_class_rules(const books_monthend_class_set *entry);
bool model_in_time(int32_t month_day, int64_t seconds);
size_t monthend_model_length(const char *text, size_t capacity);
bool monthend_model_zero(const void *bytes, size_t count);

uint32_t model_months_used(const monthend_months *state);
uint32_t model_marks_used(const monthend_months *state);
uint32_t model_classes_used(const monthend_months *state);
uint32_t model_month_index(const monthend_months *state, int32_t month_day);
uint32_t model_mark_index(const monthend_months *state, const books_monthend_marked *key);
uint32_t model_class_index(const monthend_months *state, const char *eik);
bool model_closed(const monthend_months *state, int32_t month_day);

void monthend_model_fold(monthend_months *state, const model_input *input);
uint8_t model_mark_decision(const monthend_months *state, const books_monthend_marked *mark, int64_t seconds);
uint8_t model_close_decision(const monthend_months *state, const books_monthend_closed *closing, int64_t seconds);
uint8_t model_reopen_decision(const monthend_months *state, const books_monthend_reopened *reopen, int64_t seconds);
uint8_t model_class_decision(const monthend_months *state, const books_monthend_class_set *entry);
void model_request(const monthend_months *state, const model_input *input, model_output *output);

#endif

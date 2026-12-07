#ifndef SYSTEMS_OUTSIDE_SYNC_SYNC_ASK_TESTS_SYNC_ASK_MODEL_H
#define SYSTEMS_OUTSIDE_SYNC_SYNC_ASK_TESTS_SYNC_ASK_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { MODEL_MEMBERS = 4, MODEL_TEXT_CAP = 512, MODEL_JSON_CAP = 2048 };

typedef struct model_piece {
    const char *json;
    const char *bytes;
    bool string;
} model_piece;

typedef struct model_member {
    const model_piece *key;
    const model_piece *value;
} model_member;

typedef struct model_call {
    uint16_t tool;
    uint8_t count;
    model_member members[MODEL_MEMBERS];
} model_call;

typedef struct model_answer {
    bool broken;
    uint8_t outcome;
    uint8_t systems;
    char text[MODEL_TEXT_CAP];
} model_answer;

extern const model_piece model_keys[];
extern const size_t model_key_count;
extern const model_piece model_values[];
extern const size_t model_value_count;
extern const char model_internal_failure[];

void sync_ask_model_json(const model_call *call, char *json, size_t capacity);
void model_answer_of(const model_call *call, model_answer *answer);

#endif

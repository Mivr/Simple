#ifndef SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_ASK_TESTS_RESERVATIONS_ASK_MODEL_H
#define SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_ASK_TESTS_RESERVATIONS_ASK_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum { MODEL_MEMBERS_MAX = 10, MODEL_JSON_CAP = 8192, MODEL_TAIL_CAP = 2048 };

typedef struct model_pick {
    const char *json;
    const char *text;
    const char *lookup;
    int64_t number;
    uint16_t repeat;
    uint8_t late;
    uint8_t reserved[5];
} model_pick;

typedef struct model_member {
    const char *name;
    const model_pick *picks;
    size_t count;
} model_member;

typedef struct model_call {
    uint16_t tool;
    uint8_t unknown_at;
    bool reversed;
    const model_member *members;
    size_t member_count;
    const model_pick *chosen[MODEL_MEMBERS_MAX];
} model_call;

typedef struct model_expect {
    uint16_t kind;
    uint32_t bytes;
    unsigned char payload[RESERVATIONS_ANSWERED_BYTES + MODEL_TAIL_CAP];
} model_expect;

typedef uint64_t (*model_count_fn)(unsigned event, bool with_cancelled);

bool reserve_ask_model_given(const model_pick *pick);
void model_id(uint8_t identity[RESERVATIONS_ID_BYTES], bool event, uint8_t last);
uint8_t model_book_event(const model_call *call);
void model_book_request(const model_call *call, model_expect *want);
void model_change_request(const model_call *call, model_expect *want);
void reserve_ask_model_choose(model_call *call, uint16_t tool, const uint8_t *selectors, uint8_t shape);
uint32_t reserve_ask_model_json(const model_call *call, char *json, size_t capacity);
void reserve_ask_model_expect_of(const model_call *call, const call_request *prefix, model_count_fn count, model_expect *want);

#endif

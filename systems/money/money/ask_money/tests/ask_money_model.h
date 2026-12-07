#ifndef SYSTEMS_MONEY_MONEY_ASK_MONEY_TESTS_ASK_MONEY_MODEL_H
#define SYSTEMS_MONEY_MONEY_ASK_MONEY_TESTS_ASK_MONEY_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { MODEL_JSON_CAP = 2048, MODEL_TEXT_CAP = 256, MODEL_SELECTORS = 12, MODEL_TIMES = 12, MODEL_EVENTS = 6 };

enum { MODEL_ABSENT = 0, MODEL_GOOD, MODEL_WRONG };

enum { MODEL_GET = 0, MODEL_LIST = 1, MODEL_SET = 2 };

static const int32_t MODEL_NO_NIGHT = INT32_MIN;

typedef struct model_pick {
    const char *json;
    int64_t number;
    uint8_t shape;
    uint8_t reserved[7];
} model_pick;

typedef struct model_key {
    const char *json;
    const char *shown;
} model_key;

typedef struct model_call {
    uint16_t tool;
    bool unknown_first;
    const model_key *unknown;
    const model_pick *date;
    const model_pick *event;
    const model_pick *from;
    const model_pick *until;
    const model_pick *offset;
    const model_pick *expected;
    const model_pick *low;
    const model_pick *high;
    const model_pick *bar;
    const model_pick *door;
} model_call;

typedef struct model_expect {
    uint16_t kind;
    uint16_t reserved;
    uint32_t bytes;
    unsigned char payload[MONEY_ANSWERED_MONEY_BYTES + MODEL_TEXT_CAP];
} model_expect;

extern const int64_t model_times[MODEL_TIMES];

void ask_money_model_choose(model_call *call, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]);
uint32_t ask_money_model_json(const model_call *call, char *json, size_t capacity);
void ask_money_model_expect_of(const model_call *call, const call_request *prefix, const money_venue_venue *venue,
                     model_expect *want);
void model_event_id(uint8_t identity[16], unsigned number);
int32_t model_night_of(int64_t start_utc);

#endif

#ifndef SYSTEMS_FRONT_NOTIFY_NOTIFY_ASK_TESTS_NOTIFY_ASK_MODEL_H
#define SYSTEMS_FRONT_NOTIFY_NOTIFY_ASK_TESTS_NOTIFY_ASK_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"

enum { MODEL_JSON_CAP = 2048, MODEL_TEXT_CAP = 512, MODEL_SELECTORS = 8 };

enum { MODEL_ABSENT = 0, MODEL_GOOD, MODEL_WRONG };

enum { MODEL_LIST = 0, MODEL_MARK = 1 };

typedef struct model_pick {
    const char *json;
    const char *text;
    int64_t number;
    uint8_t shape;
    uint8_t reserved[7];
} model_pick;

typedef struct model_call {
    uint16_t tool;
    uint8_t unknown;
    bool unknown_first;
    bool reversed_order;
    const model_pick *status;
    const model_pick *from;
    const model_pick *until;
    const model_pick *offset;
    const model_pick *notification;
    const model_pick *note;
} model_call;

typedef struct model_expect {
    uint16_t kind;
    uint32_t bytes;
    unsigned char payload[NOTIFY_ANSWERED_BYTES + MODEL_TEXT_CAP];
} model_expect;

void notify_ask_model_choose(model_call *call, uint8_t tool, const uint8_t selectors[MODEL_SELECTORS]);
uint32_t notify_ask_model_json(const model_call *call, char *json, size_t capacity);
void notify_ask_model_expect_of(const model_call *call, const call_request *prefix, uint32_t listed, model_expect *want);

#endif

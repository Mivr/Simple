#ifndef SYSTEMS_MONEY_BOOKS_ASK_MATCH_TESTS_ASK_MATCH_MODEL_H
#define SYSTEMS_MONEY_BOOKS_ASK_MATCH_TESTS_ASK_MATCH_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/catalog/books_catalog.h"

enum {
    MODEL_JSON_CAP = 2048,
    MODEL_RECORD_CAP = 4096,
    MODEL_TEXT_CAP = 256,
    MODEL_SLOTS = 11,
    MODEL_TOOLS = 5,
    MODEL_FIRST_TOOL = 5,
    MODEL_PAIRS = 3,
    MODEL_MEMBERS = 40,
    MODEL_SELECTORS = MODEL_SLOTS + 1
};

enum {
    MODEL_LINES = 16,
    MODEL_STATEMENTS = 2,
    MODEL_ENTRIES = 16,
    MODEL_INVOICES = 20,
    MODEL_REQUESTS = 2,
    MODEL_MATCHES = 2,
    MODEL_FIRST_OF_TWO = 5
};

typedef struct model_pair {
    uint8_t kind;
    uint8_t reserved[3];
    uint32_t ref;
    int64_t cents;
    const char *key;
} model_pair;

typedef struct model_pick {
    const char *json;
    const char *wrong;
    const char *missing;
    int64_t number;
    uint32_t first;
    uint32_t count;
    model_pair pairs[MODEL_PAIRS];
} model_pick;

typedef struct model_slot {
    const char *name;
    const model_pick *picks;
    uint8_t count;
    uint8_t reserved[7];
} model_slot;

typedef struct model_tool {
    const model_slot *slots;
    uint8_t count;
    uint8_t reserved[7];
} model_tool;

typedef struct model_call {
    uint16_t tool;
    bool unknown;
    uint8_t reserved[5];
    const model_pick *picks[MODEL_SLOTS];
} model_call;

typedef struct model_expect {
    uint16_t kind;
    uint16_t reserved;
    uint32_t bytes;
    _Alignas(8) unsigned char payload[MODEL_RECORD_CAP];
} model_expect;

typedef struct model_run {
    const model_call *call;
    const call_request *prefix;
    model_expect *want;
    bool failed;
    uint8_t reserved[7];
    char text[MODEL_TEXT_CAP];
} model_run;

extern const model_tool ask_match_model_tools[MODEL_TOOLS];

void ask_match_model_choose(model_call *call, uint8_t tool, const uint8_t selectors[MODEL_SELECTORS]);
uint32_t ask_match_model_json(const model_call *call, char *json, size_t capacity);
void ask_match_model_expect_of(const model_call *call, const call_request *prefix, model_expect *want);

bool ask_match_model_given(const model_pick *pick);
void ask_match_model_fail(model_run *run, const char *text);
bool ask_match_model_formats(model_run *run, uint8_t from, uint8_t upto);
void ask_match_model_put(model_expect *want, uint16_t kind, const void *fixed, uint32_t fixed_bytes);
void ask_match_model_append(model_expect *want, const void *bytes, size_t length);
void ask_match_model_refused(const model_run *run);

void model_match(model_run *run);

#endif

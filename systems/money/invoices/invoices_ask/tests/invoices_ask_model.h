#ifndef SYSTEMS_MONEY_INVOICES_INVOICES_ASK_TESTS_INVOICES_ASK_MODEL_H
#define SYSTEMS_MONEY_INVOICES_INVOICES_ASK_TESTS_INVOICES_ASK_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum { MODEL_JSON_CAP = 4096, MODEL_RECORD_CAP = 1024, MODEL_SLOTS = 22, MODEL_TOOLS = 9, MODEL_VALUES = 16, MODEL_SELECTORS = 24 };

enum {
    MODEL_TOOL_FILE = 0,
    MODEL_TOOL_WAITING = 1,
    MODEL_TOOL_READING = 2,
    MODEL_TOOL_LIST = 3,
    MODEL_TOOL_GET = 4,
    MODEL_TOOL_CORRECT = 5,
    MODEL_TOOL_LINK = 6,
    MODEL_TOOL_UNLINK = 7,
    MODEL_TOOL_MARK = 8
};

enum { MODEL_ABSENT = 0, MODEL_GOOD, MODEL_WRONG, MODEL_CLEAR };

enum {
    MODEL_ROLE_PLAIN = 0,
    MODEL_ROLE_INVOICE,
    MODEL_ROLE_ENTRY,
    MODEL_ROLE_VALUE,
    MODEL_ROLE_READ_ONLY,
    MODEL_ROLE_OUTCOME,
    MODEL_ROLE_REASON
};

typedef struct model_pick {
    const char *json;
    const char *text;
    int64_t number;
    uint8_t shape;
    uint8_t reserved[7];
} model_pick;

typedef struct model_slot {
    const char *name;
    const char *missing;
    const model_pick *picks;
    uint8_t count;
    uint8_t role;
    uint8_t reserved[6];
} model_slot;

typedef struct model_tool {
    const model_slot *head;
    uint8_t head_count;
    uint8_t values;
    const model_slot *tail;
    uint8_t tail_count;
    uint8_t reserved[7];
} model_tool;

typedef struct model_call {
    uint16_t tool;
    bool unknown;
    bool unknown_first;
    bool bound;
    uint8_t reserved[3];
    const model_pick *picks[MODEL_SLOTS];
} model_call;

typedef struct model_state {
    const money_invoices_slice *invoices;
    const money_ledger_shared_ledger *ledger;
} model_state;

enum { MODEL_TEXT_CAP = 256, MODEL_WORDS = 6 };

typedef struct model_run {
    const model_call *call;
    const model_state *state;
    const call_request *prefix;
    bool failed;
    bool clearing;
    uint8_t outcome;
    uint8_t flags;
    uint16_t given;
    uint16_t review;
    uint32_t confidence;
    const char *words[MODEL_WORDS];
    const model_pick *seen[MODEL_SLOTS];
    int64_t numbers[MODEL_VALUES];
    char text[MODEL_TEXT_CAP];
} model_run;

typedef struct model_expect {
    uint16_t kind;
    uint16_t reserved;
    uint32_t bytes;
    unsigned char payload[MODEL_RECORD_CAP];
} model_expect;

extern const model_tool model_tools[MODEL_TOOLS];

uint8_t model_slot_count(uint16_t tool);
const model_slot *model_slot_at(uint16_t tool, uint8_t index);
void invoices_ask_model_choose(model_call *call, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]);
uint32_t invoices_ask_model_json(const model_call *call, char *json, size_t capacity);
void invoices_ask_model_expect_of(const model_call *call, const call_request *prefix, const model_state *state, model_expect *want);
void invoices_ask_model_put(model_expect *want, uint16_t kind, const void *fixed, uint32_t fixed_bytes);
void invoices_ask_model_append(model_expect *want, const char *text, size_t length);
uint32_t invoices_ask_model_used(uint32_t count, uint32_t cap);
void invoices_ask_model_answer(const model_run *run, model_expect *want);

#endif

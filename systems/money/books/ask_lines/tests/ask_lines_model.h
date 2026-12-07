#ifndef SYSTEMS_MONEY_BOOKS_ASK_LINES_TESTS_ASK_LINES_MODEL_H
#define SYSTEMS_MONEY_BOOKS_ASK_LINES_TESTS_ASK_LINES_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/catalog/books_catalog.h"

enum {
    MODEL_JSON_CAP = 8192,
    MODEL_RECORD_CAP = 4096,
    MODEL_TEXT_CAP = 256,
    MODEL_SLOTS = 12,
    MODEL_LINES = 3,
    MODEL_TOOLS = 5,
    MODEL_SELECTORS = 1 + MODEL_SLOTS * (MODEL_LINES + 1)
};

typedef struct model_pick {
    const char *json;
    const char *wrong;
    const char *text;
    int64_t number;
} model_pick;

typedef struct model_slot {
    const char *name;
    const model_pick *picks;
    uint8_t count;
    uint8_t usual;
    uint8_t reserved[6];
} model_slot;

typedef struct model_tool {
    const model_slot *slots;
    uint8_t count;
    uint8_t reserved[7];
} model_tool;

typedef struct model_call {
    uint16_t tool;
    bool unknown;
    uint8_t line_count;
    uint8_t reserved[4];
    const model_pick *top[MODEL_SLOTS];
    const model_pick *line[MODEL_LINES][MODEL_SLOTS];
} model_call;

typedef struct model_run {
    const model_call *call;
    const call_request *prefix;
    const char *naming;
    bool failed;
    uint8_t reserved[7];
    char text[MODEL_TEXT_CAP];
} model_run;

typedef struct model_expect {
    uint16_t kind;
    uint16_t reserved;
    uint32_t bytes;
    _Alignas(8) unsigned char payload[MODEL_RECORD_CAP];
} model_expect;

enum { MODEL_LINES_SLOT = 2, MODEL_ARRAY = 2, MODEL_TOOL_BATCH = 3 };

extern const model_tool ask_lines_model_tools[MODEL_TOOLS];
extern const model_slot model_line_slots[MODEL_SLOTS];

int32_t model_day(const char *text);
void model_hex(const char *hex, uint8_t *bytes, size_t count);
void ask_lines_model_choose(model_call *call, uint8_t tool, const uint8_t selectors[MODEL_SELECTORS]);
uint32_t ask_lines_model_json(const model_call *call, char *json, size_t capacity);
void ask_lines_model_expect_of(const model_call *call, const call_request *prefix, model_expect *want);

void ask_lines_model_fail(model_run *run, const char *text);
bool model_walk(model_run *run, const model_pick *const *picks, uint8_t from, uint8_t upto);
bool ask_lines_model_given(const model_pick *pick);
void ask_lines_model_put(model_expect *want, uint16_t kind, const void *fixed, uint32_t fixed_bytes);
void ask_lines_model_append(model_expect *want, const void *bytes, size_t length);
void ask_lines_model_answer(const model_run *run, model_expect *want, const books_answered *answered);
void model_refused(const model_run *run, model_expect *want);

void ask_lines_model_set_account(model_run *run, model_expect *want);
void ask_lines_model_statement(model_run *run, model_expect *want);
void model_lines_batch(model_run *run, model_expect *want);
void ask_lines_model_range(model_run *run, model_expect *want);
void ask_lines_model_accounts(model_run *run, model_expect *want);

#endif

#ifndef SYSTEMS_MONEY_BOOKS_ASK_CLOSE_TESTS_ASK_CLOSE_MODEL_H
#define SYSTEMS_MONEY_BOOKS_ASK_CLOSE_TESTS_ASK_CLOSE_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/catalog/books_catalog.h"

enum {
    MODEL_JSON_CAP = 2048,
    MODEL_RECORD_CAP = 4096,
    MODEL_TEXT_CAP = 256,
    MODEL_SLOTS = 13,
    MODEL_TOOLS = 11,
    MODEL_FIRST_TOOL = 10,
    MODEL_SELECTORS = MODEL_SLOTS + 1,
    MODEL_KINDS = 3
};

enum {
    MODEL_TODAY_MONTH = 20788,
    MODEL_LAST_MONTH = 20758,
    MODEL_CLOSED_MONTH = 20697,
    MODEL_FILES = 40,
    MODEL_DEVICES = 3,
    MODEL_EURO = 978,
    MODEL_LEV = 975
};

typedef struct model_pick {
    const char *json;
    const char *wrong;
    int64_t number;
    const char *text;
} model_pick;

typedef struct model_figures {
    const char *json;
    const char *wrong[MODEL_KINDS];
    int64_t amount[MODEL_KINDS];
    uint16_t rate[MODEL_KINDS];
    uint16_t given[MODEL_KINDS];
    uint8_t amount_at[MODEL_KINDS];
    uint8_t rate_at[MODEL_KINDS];
    uint8_t review[MODEL_KINDS];
    uint8_t reserved;
} model_figures;

typedef struct model_slot {
    const char *name;
    const model_pick *picks;
    const model_figures *figures;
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
    uint8_t chosen[MODEL_SLOTS];
    uint8_t spare[3];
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

typedef struct model_till {
    const char *label;
    const char *serial;
    const char *memory;
    uint8_t vendor;
    uint8_t register_kind;
    uint8_t mirror;
    uint8_t reserved;
    int32_t from_day;
    int32_t to_day;
    uint32_t spare;
} model_till;

extern const model_tool ask_close_model_tools[MODEL_TOOLS];
extern const model_slot model_device_slots[];
extern const model_slot model_report_slots[];
extern const model_slot model_confirm_slots[];
extern const model_till model_tills[MODEL_DEVICES];

void ask_close_model_choose(model_call *call, uint8_t tool, const uint8_t selectors[MODEL_SELECTORS]);
uint32_t ask_close_model_json(const model_call *call, char *json, size_t capacity);
void ask_close_model_expect_of(const model_call *call, const call_request *prefix, model_expect *want);

const model_pick *model_picked(const model_run *run, uint8_t slot);
bool ask_close_model_given(const model_run *run, uint8_t slot);
void ask_close_model_fail(model_run *run, const char *text);
bool model_formats(model_run *run, uint8_t from, uint8_t upto);
void ask_close_model_put(model_expect *want, uint16_t kind, const void *fixed, uint32_t fixed_bytes);
void ask_close_model_append(model_expect *want, const void *bytes, size_t length);
uint16_t model_answer_kind(uint16_t tool);
void model_answer(const model_run *run, const books_answered *answered, const char *tail, size_t length);

void ask_close_model_confirm(model_run *run);
void ask_close_model_device(model_run *run);
void ask_close_model_report(model_run *run);

#endif

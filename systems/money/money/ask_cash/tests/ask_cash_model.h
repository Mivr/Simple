#ifndef SYSTEMS_MONEY_MONEY_ASK_CASH_TESTS_ASK_CASH_MODEL_H
#define SYSTEMS_MONEY_MONEY_ASK_CASH_TESTS_ASK_CASH_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum { MODEL_JSON_CAP = 4096, MODEL_PAYLOAD_CAP = 2048, MODEL_LINE_CAP = 1024, MODEL_SELECTORS = 24 };

enum { MODEL_ABSENT = 0, MODEL_GOOD, MODEL_WRONG };

enum {
    KEY_FROM,
    KEY_TO,
    KEY_DATE,
    KEY_KIND,
    KEY_CATEGORY,
    KEY_DIRECTION,
    KEY_OFFSET,
    KEY_AMOUNT,
    KEY_COUNTERPARTY,
    KEY_NOTE,
    KEY_TILL,
    KEY_REPLACES,
    KEY_BEFORE,
    KEY_ENTRY,
    KEY_REASON,
    KEY_PIECES,
    KEY_COINS,
    KEY_TOTAL,
    KEY_SETTLE,
    MODEL_KEYS
};

typedef struct model_pick {
    const char *json;
    const char *text;
    const uint16_t *pieces;
    int64_t number;
    uint8_t shape;
    uint8_t reserved[7];
} model_pick;

typedef struct model_call {
    uint16_t tool;
    bool unknown;
    bool unknown_first;
    const model_pick *values[MODEL_KEYS];
} model_call;

typedef struct model_world {
    const money_ledger_shared_ledger *ledger;
    const money_sales_shared_sales *sales;
    int64_t time_us;
} model_world;

typedef struct model_expect {
    uint16_t kind;
    uint32_t bytes;
    unsigned char payload[MODEL_PAYLOAD_CAP];
} model_expect;

typedef struct model_line {
    char bytes[MODEL_LINE_CAP];
    size_t used;
} model_line;

typedef struct model_run {
    const model_call *call;
    const model_world *world;
    const call_request *prefix;
    model_expect *want;
    int32_t tonight;
    bool failed;
    model_line failure;
    model_line late;
} model_run;

typedef struct model_booking {
    int32_t night;
    int64_t cash;
    bool before;
    const char *note;
    size_t note_len;
} model_booking;

void ask_cash_model_choose(model_call *call, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]);
uint32_t ask_cash_model_json(const model_call *call, char *json, size_t capacity);
void ask_cash_model_expect_of(const model_call *call, const call_request *prefix, const model_world *world, model_expect *want);

void model_start(model_line *line);
void ask_cash_model_put(model_line *line, const char *text);
void ask_cash_model_put_bytes(model_line *line, const char *bytes, size_t length);
void ask_cash_model_put_u64(model_line *line, uint64_t value);
void ask_cash_model_put_date(model_line *line, int64_t day);
void ask_cash_model_put_cents(model_line *line, int64_t cents);
void model_put_local_time(model_line *line, int64_t utc);

const model_pick *model_value(const model_run *run, uint8_t key);
void ask_cash_model_fail(model_run *run, const char *text);
void model_fail_line(model_run *run, const model_line *line);
void ask_cash_model_refuse(model_run *run);
void model_emit(model_run *run, uint16_t kind, const void *fixed, size_t fixed_bytes);
void model_emit_tail(model_run *run, const char *bytes, size_t length);
bool model_text_fits(const char *text, size_t low, size_t high);
bool model_flag(model_run *run, uint8_t key, bool fallback);
int32_t model_write_night(model_run *run, const char *missing, bool *given);
bool model_write_night_ok(model_run *run, int32_t night);
bool model_word(model_run *run, uint8_t key, uint8_t *value);
const char *model_kind_name(uint8_t kind);

void ask_cash_model_add(model_run *run);
void model_void(model_run *run);
void ask_cash_model_count(model_run *run);
void model_till(model_run *run);
void model_book(model_run *run, const model_booking *booking);

#endif

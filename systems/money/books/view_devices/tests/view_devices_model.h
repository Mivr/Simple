#ifndef SYSTEMS_MONEY_BOOKS_VIEW_DEVICES_TESTS_VIEW_DEVICES_MODEL_H
#define SYSTEMS_MONEY_BOOKS_VIEW_DEVICES_TESTS_VIEW_DEVICES_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum { MODEL_TEXT_BYTES = 65536, MODEL_TOOL_LIST = 12, MODEL_TOOL_SET = 13, MODEL_TOOL_REPORT = 14 };

typedef struct model_state {
    const fiscal_book *fiscal;
    const monthend_months *months;
    const money_sales_shared_sales *sales;
} model_state;

typedef struct model_reply {
    bool is_error;
    uint8_t reserved[6];
    core_str_t text;
} model_reply;

typedef struct model_call {
    const books_answered *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t reserved;
} model_call;

model_reply model_answered(const model_state *state, const model_call *call);

void model_reset(void);
void model_put(const char *literal);
void model_put_bytes(const void *bytes, size_t length);
void model_u64(uint64_t value);
void model_cents(int64_t cents);
void model_rate(uint16_t rate);
void model_date(int64_t day);
void model_month(int64_t day);
size_t model_length(void);
const char *model_chars(void);
int64_t model_magnitude(int64_t value);
size_t model_held(size_t length, size_t most);

void model_device_label(const model_state *state, uint8_t device);
void model_device_line(const model_state *state, uint8_t device);
void model_both_held(const model_state *state, uint8_t device, int32_t month);
bool model_in_use(const model_state *state, uint8_t register_kind, int32_t month);
void model_register_block(const model_state *state, uint8_t register_kind, int32_t month);
void model_list(const model_state *state, const books_answered *answered);
void model_set(const model_state *state, const model_call *call);
void model_report(const model_state *state, const books_answered *answered);
void model_month_tool(const model_state *state, const books_answered *answered);
const char *model_kind(uint8_t kind);
const char *model_source(uint8_t source);
const char *model_figure(uint8_t kind, uint8_t index);
const char *model_vendor(uint8_t vendor);
const char *model_register(uint8_t register_kind);
const char *model_title(uint8_t register_kind);

#endif

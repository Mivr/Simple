#ifndef SYSTEMS_MONEY_BOOKS_VIEW_STATUS_TESTS_VIEW_STATUS_MODEL_H
#define SYSTEMS_MONEY_BOOKS_VIEW_STATUS_TESTS_VIEW_STATUS_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/monthcheck/monthcheck.h"

typedef struct model_state {
    monthcheck_inputs reads;
    bool complete;
    int32_t today;
    const monthcheck_list *injected;
} model_state;

typedef struct model_call {
    const books_answered *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
} model_call;

typedef struct model_reply {
    bool silent;
    bool is_error;
    core_str_t text;
} model_reply;

typedef struct model_buffer {
    char *bytes;
    size_t length;
} model_buffer;

typedef struct model_frame {
    const model_state *state;
    const books_answered *answered;
    const monthcheck_list *list;
    const unsigned char *tail;
    uint32_t tail_bytes;
    bool figured;
} model_frame;

model_reply model_answered(const model_state *state, const model_call *call);

void model_text(model_buffer *buffer, const char *text);
void model_bytes(model_buffer *buffer, const void *bytes, size_t length);
void model_unsigned(model_buffer *buffer, uint64_t value);
void view_status_model_cents(model_buffer *buffer, int64_t cents);
void model_euro(model_buffer *buffer, int64_t cents);
void view_status_model_date(model_buffer *buffer, int64_t day);
void model_month(model_buffer *buffer, int64_t day);
void model_person(model_buffer *buffer, const model_state *state, uint32_t person);
void model_item_name(model_buffer *buffer, uint8_t item);
void model_account(model_buffer *buffer, const model_state *state, uint8_t account);
void model_device(model_buffer *buffer, const model_state *state, uint8_t device);

void model_item_line(model_buffer *buffer, const model_frame *frame, uint8_t item);
void model_gap(model_buffer *buffer, const model_frame *frame, const monthcheck_item *item);
void model_status(model_buffer *buffer, const model_frame *frame);
void model_confirm(model_buffer *buffer, const model_frame *frame);
void view_status_model_close(model_buffer *buffer, const model_frame *frame);
void model_reopen(model_buffer *buffer, const model_frame *frame);
void view_status_model_refusal(model_buffer *buffer, const books_answered *answered, uint8_t object);
void model_not_ready(model_buffer *buffer, const books_answered *answered);

#endif

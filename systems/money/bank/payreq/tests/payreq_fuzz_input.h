#ifndef SYSTEMS_MONEY_BANK_PAYREQ_TESTS_PAYREQ_FUZZ_INPUT_H
#define SYSTEMS_MONEY_BANK_PAYREQ_TESTS_PAYREQ_FUZZ_INPUT_H

#include <stddef.h>
#include <stdint.h>

#include "systems/money/bank/payreq/tests/payreq_direct.h"
#include "systems/money/bank/payreq/tests/payreq_model.h"

enum { FUZZ_STORED_MAX = 12, FUZZ_TEXT_MAX = 160 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

typedef struct fuzz_ask {
    bank_payreq_request request;
    char text[FUZZ_TEXT_MAX];
    uint32_t tail_bytes;
} fuzz_ask;

uint8_t payreq_fuzz_byte(fuzz_reader *input);
uint32_t fuzz_u32(fuzz_reader *input);
int64_t fuzz_i64(fuzz_reader *input);
int64_t payreq_fuzz_time_us(fuzz_reader *input);
int32_t payreq_fuzz_day(fuzz_reader *input, int64_t time_us);
int64_t payreq_fuzz_cents(fuzz_reader *input);
uint32_t fuzz_request_id(fuzz_reader *input);
uint32_t fuzz_invoice_id(fuzz_reader *input);
void payreq_fuzz_subject(fuzz_reader *input, uint16_t kind, uint8_t subject[BANK_SUBJECT_BYTES]);
uint16_t fuzz_notify_kind(fuzz_reader *input);
uint32_t fuzz_text(fuzz_reader *input, char *text);

void payreq_fuzz_place(fuzz_reader *input, int64_t time_us);
void fuzz_make_ask(fuzz_reader *input, int64_t time_us, fuzz_ask *ask);
bank_payreq_mark_paid fuzz_mark(fuzz_reader *input, int64_t time_us);
bank_payreq_cancel fuzz_cancel(fuzz_reader *input);

#endif

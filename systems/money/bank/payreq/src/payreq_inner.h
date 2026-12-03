#ifndef SYSTEMS_MONEY_BANK_PAYREQ_SRC_PAYREQ_INNER_H
#define SYSTEMS_MONEY_BANK_PAYREQ_SRC_PAYREQ_INNER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/bank/payreq/src/payreq_glue.h"

enum { PAYREQ_VALID = 0, PAYREQ_LINKED = 0, PAYREQ_MICROSECONDS = 1000000, PAYREQ_TITLE_MAX = 32, PAYREQ_WORD_BITS = 64 };

typedef struct {
    const money_bank_bank *bank;
    const money_invoices_slice *invoices;
    const money_ledger_shared_ledger *ledger;
} payreq_books;

typedef struct {
    uint32_t request;
    uint8_t command;
    uint8_t reason;
} payreq_refusal;

bool payreq_zero(const void *bytes, size_t count);
bool payreq_call_holds(const call_request *call);
bool payreq_now_s(const ev_head *head, int64_t *now_s);
bool payreq_day_in_range(int32_t day);
int32_t payreq_local_day(int64_t utc);
uint32_t payreq_echo_request(uint32_t request);
int32_t payreq_echo_day(int32_t day);
bool payreq_difference(int64_t left, int64_t right, int64_t *difference);
void payreq_subject_put(uint8_t subject[BANK_SUBJECT_BYTES], uint32_t number);
bool payreq_subject_get(const uint8_t subject[BANK_SUBJECT_BYTES], uint32_t *number);

bank_answered_requests payreq_answer_of(const call_request *call, uint8_t outcome);
void payreq_answer(ev_out *out, bank_answered_requests *answered, const unsigned char *text, uint32_t text_bytes);
void payreq_refuse(ev_out *out, bank_answered_requests *answered, payreq_refusal refusal);
void payreq_refuse_call(ev_out *out, const call_request *call, payreq_refusal refusal);
void payreq_broken(ev_out *out, const call_request *call);

uint8_t payreq_request_problem(const bank_payreq_request *event, uint32_t tail_bytes, const ev_head *head);
uint8_t payreq_link_reason(const payreq_books *books, uint32_t invoice, uint32_t request);
bool payreq_link(ev_out *out, const payreq_books *books, const bank_payreq_request *event,
                 bank_answered_requests *answered);

bool payreq_pair_bit(uint16_t kind, uint32_t subject, uint32_t *bit);
bool payreq_free_pair(const payreq_raises *raises, uint16_t kind, uint32_t subject);
bool payreq_pending_room(const payreq_raises *raises);
const payreq_pending *payreq_pending_by_seq(const payreq_raises *raises, uint64_t seq);

bool payreq_raise_payment(ev_out *out, uint32_t request, int64_t amount_cents);
bool payreq_raise_gap(ev_out *out, int32_t night, int64_t gap_cents);

#endif

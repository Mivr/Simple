#ifndef SYSTEMS_MONEY_BANK_VIEW_REQUESTS_TESTS_VIEW_REQUESTS_MODEL_H
#define SYSTEMS_MONEY_BANK_VIEW_REQUESTS_TESTS_VIEW_REQUESTS_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/money/bank/view_requests/view_requests.h"

typedef struct rqm_state {
    const money_bank_bank *bank;
    const money_invoices_slice *invoices;
    const money_venue_venue *venue;
    const wallet_book *wallet;
    const payreq_reasons *reasons;
    int32_t today;
    uint32_t reserved;
} rqm_state;

typedef struct rqm_reply {
    core_str_t text;
    bool is_error;
    uint8_t reserved[7];
} rqm_reply;

rqm_reply rqm_reply_of(const rqm_state *state, const bank_answered_requests *answered, core_str_t tail);

bool rqm_read_valid(const rqm_state *state, const bank_answered_requests *answered);
bool rqm_requested_valid(const bank_answered_requests *answered, core_str_t tail);
bool rqm_closed_valid(const rqm_state *state, const bank_answered_requests *answered);
bool rqm_request_refusal_valid(const bank_answered_requests *answered, core_str_t tail);
bool rqm_close_refusal_valid(const bank_answered_requests *answered);

void rqm_state_words(const rqm_state *state, const money_bank_request *record);
void rqm_person(const rqm_state *state, uint32_t person);
void rqm_request_line(const rqm_state *state, const money_bank_request *record);
void rqm_block(const rqm_state *state, core_str_t iban, int64_t cents, core_str_t reason);
core_str_t rqm_iban(const money_bank_request *record);
core_str_t rqm_reason(const rqm_state *state, uint32_t request);

void rqm_list(const rqm_state *state, const bank_answered_requests *answered);
void rqm_one(const rqm_state *state, const bank_answered_requests *answered);
void rqm_requested(const rqm_state *state, const bank_answered_requests *answered, core_str_t tail);
void rqm_closed(const rqm_state *state, const bank_answered_requests *answered);
void rqm_request_refused(const bank_answered_requests *answered, core_str_t tail);
void rqm_close_refused(const rqm_state *state, const bank_answered_requests *answered);

#endif

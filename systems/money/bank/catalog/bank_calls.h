#ifndef SYSTEMS_MONEY_BANK_CATALOG_BANK_CALLS_H
#define SYSTEMS_MONEY_BANK_CATALOG_BANK_CALLS_H

#include <stddef.h>
#include <stdint.h>
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/money/bank/catalog/bank_limits.h"

typedef struct bank_payreq_request {
    call_request call;
    int32_t amount_cents;
    int32_t due_day;
    uint16_t reason_len;
    uint8_t iban_len;
    uint8_t invoice_count;
    char iban[BANK_IBAN_MAX];
    uint8_t reserved[2];
    uint32_t invoices[BANK_INVOICES_MAX];
} bank_payreq_request;

typedef struct bank_payreq_mark_paid {
    call_request call;
    uint32_t request;
    int32_t paid_day;
} bank_payreq_mark_paid;

typedef struct bank_payreq_cancel {
    call_request call;
    uint32_t request;
    uint32_t reserved;
} bank_payreq_cancel;

typedef struct bank_answered_card {
    call_request call;
    int32_t night;
    int32_t from_day;
    int32_t to_day;
    uint32_t offset;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t include_archived;
    uint8_t dates_given;
    uint8_t reserved[3];
} bank_answered_card;

typedef struct bank_answered_requests {
    call_request call;
    int32_t amount_cents;
    int32_t due_day;
    int32_t paid_day;
    uint32_t request;
    uint32_t invoice;
    uint32_t other_request;
    uint32_t offset;
    uint32_t invoices[BANK_INVOICES_MAX];
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t refusal;
    uint8_t module_reason;
    uint8_t status;
    uint8_t invoice_count;
    uint8_t iban_len;
    char iban[BANK_IBAN_MAX];
    uint8_t account[BANK_ID_BYTES];
    uint8_t link_reasons[BANK_INVOICES_MAX];
    uint8_t reserved[2];
} bank_answered_requests;

typedef struct bank_raise_refused {
    uint8_t subject[BANK_SUBJECT_BYTES];
    uint16_t kind;
    uint8_t reserved[6];
} bank_raise_refused;

_Static_assert(sizeof(bank_payreq_request) == 144, "bank_payreq_request is 144 bytes");
_Static_assert(sizeof(bank_payreq_mark_paid) == 40, "bank_payreq_mark_paid is 40 bytes");
_Static_assert(sizeof(bank_payreq_cancel) == 40, "bank_payreq_cancel is 40 bytes");
_Static_assert(sizeof(bank_answered_card) == 56, "bank_answered_card is 56 bytes");
_Static_assert(sizeof(bank_answered_requests) == 200, "bank_answered_requests is 200 bytes");
_Static_assert(sizeof(bank_raise_refused) == 24, "bank_raise_refused is 24 bytes");

#endif

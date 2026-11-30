#ifndef PAYREQ_H
#define PAYREQ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/textparts/textparts.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/bank/wallet/wallet.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/money/sales/sales.h"

enum {
    PAYREQ_CAP = 2048,
    PAYREQ_REASON_MAX = 140,
    PAYREQ_MAX_CENTS = 10000000,
    PAYREQ_DAY_MIN = 10957,
    PAYREQ_DAY_MAX = 47481,
    PAYREQ_GAP_LOOKBACK_NIGHTS = 14,
    PAYREQ_MAX_EMIT = 1,
    PAYREQ_WATCH_MAX_EMIT = 1,
    PAYREQ_FIELD_REASON = 1,
    PAYREQ_TYPE_VERSION = 1,
    PAYREQ_IDS_AT = 0x10,
    PAYREQ_SLICE = CLUB_SLICE_BANK + 2,
    PAYREQ_TEXTS_SLICE = CLUB_SLICE_BANK + 3
};

enum {
    PAYREQ_REQUEST = CLUB_BASE_BANK + CLUB_COMMANDS_AT + PAYREQ_IDS_AT,
    PAYREQ_PUT_REASON,
    PAYREQ_MARK_PAID,
    PAYREQ_CANCEL,
    PAYREQ_ADDED = CLUB_BASE_BANK + CLUB_FACTS_AT + PAYREQ_IDS_AT,
    PAYREQ_REASON_SET,
    PAYREQ_PAYMENT_MARKED,
    PAYREQ_CANCEL_RECORDED,
    PAYREQ_REJECTED
};

typedef enum { PAYREQ_UNKNOWN = 0, PAYREQ_REQUESTED = 1, PAYREQ_PAID = 2, PAYREQ_CANCELLED = 3 } payreq_status_t;

typedef enum { PAYREQ_PAID_BY_PERSON = 1, PAYREQ_PAID_BY_WALLET = 2 } payreq_paid_by_t;

typedef enum {
    PAYREQ_REJECT_BAD_FIELD = 1,
    PAYREQ_REJECT_BAD_IBAN = 2,
    PAYREQ_REJECT_BAD_AMOUNT = 3,
    PAYREQ_REJECT_BAD_DATE = 4,
    PAYREQ_REJECT_UNKNOWN = 5,
    PAYREQ_REJECT_NOT_REQUESTED = 6,
    PAYREQ_REJECT_FULL = 7,
    PAYREQ_REJECT_TEXT_ORDER = 8,
    PAYREQ_REJECT_TEXT_DONE = 9
} payreq_reject_t;

typedef struct {
    uint32_t request;
    uint32_t requested_by;
    int64_t requested_utc;
    int32_t amount_cents;
    int32_t due_day;
    uint16_t reason_len;
    uint8_t iban_len;
    uint8_t reserved;
    char iban[WALLET_IBAN_MAX];
    uint8_t reserved2[10];
} payreq_request_t;

typedef struct {
    uint32_t request;
    uint32_t marked_by;
    int64_t marked_utc;
    int32_t paid_day;
    uint8_t paid_by;
    uint8_t reserved[3];
    uint8_t txn[CLUB_ID_BYTES];
} payreq_paid_t;

typedef struct {
    uint32_t request;
    uint32_t cancelled_by;
    int64_t cancelled_utc;
} payreq_cancel_t;

typedef struct {
    uint32_t request;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved[9];
} payreq_rejected_t;

_Static_assert(sizeof(payreq_request_t) == 72, "PAYREQ_REQUEST / PAYREQ_ADDED payload is 72 bytes");
_Static_assert(offsetof(payreq_request_t, requested_utc) == 8, "payreq_request_t has no implicit padding");
_Static_assert(offsetof(payreq_request_t, amount_cents) == 16, "payreq_request_t has no implicit padding");
_Static_assert(offsetof(payreq_request_t, due_day) == 20, "payreq_request_t has no implicit padding");
_Static_assert(offsetof(payreq_request_t, reason_len) == 24, "payreq_request_t has no implicit padding");
_Static_assert(offsetof(payreq_request_t, iban_len) == 26, "payreq_request_t has no implicit padding");
_Static_assert(offsetof(payreq_request_t, iban) == 28, "payreq_request_t has no implicit padding");
_Static_assert(offsetof(payreq_request_t, reserved2) == 62, "payreq_request_t has no implicit padding");
_Static_assert(sizeof(payreq_paid_t) == 40, "PAYREQ_MARK_PAID / PAYREQ_PAYMENT_MARKED payload is 40 bytes");
_Static_assert(offsetof(payreq_paid_t, marked_utc) == 8, "payreq_paid_t has no implicit padding");
_Static_assert(offsetof(payreq_paid_t, paid_day) == 16, "payreq_paid_t has no implicit padding");
_Static_assert(offsetof(payreq_paid_t, paid_by) == 20, "payreq_paid_t has no implicit padding");
_Static_assert(offsetof(payreq_paid_t, txn) == 24, "payreq_paid_t has no implicit padding");
_Static_assert(sizeof(payreq_cancel_t) == 16, "PAYREQ_CANCEL / PAYREQ_CANCEL_RECORDED payload is 16 bytes");
_Static_assert(offsetof(payreq_cancel_t, cancelled_utc) == 8, "payreq_cancel_t has no implicit padding");
_Static_assert(sizeof(payreq_rejected_t) == 16, "PAYREQ_REJECTED payload is 16 bytes");
_Static_assert(offsetof(payreq_rejected_t, command) == 4, "payreq_rejected_t has no implicit padding");
_Static_assert(offsetof(payreq_rejected_t, reason) == 6, "payreq_rejected_t has no implicit padding");
_Static_assert(sizeof(textparts_part_t) <= EV_PAYLOAD_BYTES, "a reason part fits an event");

typedef struct {
    uint32_t request;
    uint32_t requested_by;
    int64_t requested_utc;
    int32_t amount_cents;
    int32_t due_day;
    int32_t paid_day;
    uint32_t closed_by;
    int64_t closed_utc;
    uint8_t status;
    uint8_t paid_by;
    uint8_t iban_len;
    uint8_t reserved;
    char iban[WALLET_IBAN_MAX];
    uint8_t reserved2[2];
    uint8_t txn[CLUB_ID_BYTES];
} payreq_record_t;

typedef struct {
    payreq_record_t records[PAYREQ_CAP];
    uint32_t n_requests;
    uint32_t n_rejected;
    uint32_t reserved[2];
} payreq_slice_t;

typedef struct {
    textparts_state_t state;
    uint16_t reason_len;
    uint8_t reserved[2];
    char reason[PAYREQ_REASON_MAX];
} payreq_text_t;

typedef struct {
    uint32_t n_refused;
    uint32_t reserved;
    payreq_text_t texts[PAYREQ_CAP];
} payreq_texts_t;

_Static_assert(sizeof(payreq_record_t) == 96, "payreq_record_t is 96 bytes");
_Static_assert(offsetof(payreq_record_t, closed_utc) == 32, "payreq_record_t has no implicit padding");
_Static_assert(offsetof(payreq_record_t, status) == 40, "payreq_record_t has no implicit padding");
_Static_assert(offsetof(payreq_record_t, iban) == 44, "payreq_record_t has no implicit padding");
_Static_assert(offsetof(payreq_record_t, txn) == 80, "payreq_record_t has no implicit padding");
_Static_assert(offsetof(payreq_slice_t, n_requests) == 196608, "payreq_slice_t has no implicit padding");
_Static_assert(sizeof(payreq_slice_t) == 196624, "the payment request slice is 196,624 bytes");
_Static_assert(sizeof(payreq_text_t) == 148, "payreq_text_t is 148 bytes");
_Static_assert(offsetof(payreq_text_t, reason) == 8, "payreq_text_t has no implicit padding");
_Static_assert(offsetof(payreq_texts_t, texts) == 8, "payreq_texts_t has no implicit padding");
_Static_assert(sizeof(payreq_texts_t) == 303112, "the payment request text slice is 303,112 bytes");
_Static_assert(PAYREQ_REASON_MAX <= TEXTPARTS_PART_BYTES * TEXTPARTS_MAX_PARTS, "a reason fits textparts");

extern const ev_type_t payreq_types[];
extern const size_t payreq_n_types;
extern const club_module_t payreq_module;

void payreq_fold(void *slice, const ev_t *event);
void payreq_texts_fold(void *slice, const ev_t *event);
void payreq_react(const void *const *slices, const ev_t *event, rx_emit_t *out);
void payreq_watch(const void *const *slices, const ev_t *event, rx_emit_t *out);

payreq_status_t payreq_status(const payreq_slice_t *slice, uint32_t request, int32_t *paid_day);

const payreq_record_t *payreq_get(const payreq_slice_t *payreq, uint32_t request);
uint32_t payreq_count(const payreq_slice_t *payreq);
bool payreq_full(const payreq_slice_t *payreq);
size_t payreq_list(const payreq_slice_t *payreq, uint8_t status, size_t skip, const payreq_record_t **out, size_t cap,
                   size_t *matched);
uint32_t payreq_next_overdue(const payreq_slice_t *payreq, int32_t today, uint32_t after);
core_str_t payreq_reason(const payreq_texts_t *texts, uint32_t request);
bool payreq_reason_complete(const payreq_texts_t *texts, uint32_t request);
#endif

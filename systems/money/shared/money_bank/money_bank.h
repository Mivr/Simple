#ifndef SYSTEMS_MONEY_SHARED_MONEY_BANK_MONEY_BANK_H
#define SYSTEMS_MONEY_SHARED_MONEY_BANK_MONEY_BANK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/bank/catalog/bank_catalog.h"

enum {
    MONEY_BANK_NIGHTS_CAP = 2048,
    MONEY_BANK_KEPT_CAP = 8192,
    MONEY_BANK_REQUESTS_CAP = 2048,
    MONEY_BANK_REASON_MAX = 140,
    MONEY_BANK_REASON_POOL_BYTES = 131072,
    MONEY_BANK_NIGHT_MIN = 10957,
    MONEY_BANK_NIGHT_MAX = 47481,
    MONEY_BANK_UTC_OFFSET_S = 7200,
    MONEY_BANK_SALE_MAX_CENTS = 10000000,
    MONEY_BANK_REQUEST_MAX_CENTS = 10000000,
    MONEY_BANK_TYPE_CHARGE = 5,
    MONEY_BANK_MICROSECONDS = 1000000,
    MONEY_BANK_NIGHT_BYTES = 64,
    MONEY_BANK_REQUEST_BYTES = 104,
    MONEY_BANK_STATE_BYTES = 868408
};

typedef enum money_bank_request_status {
    MONEY_BANK_REQUEST_UNKNOWN = 0,
    MONEY_BANK_REQUESTED = 1,
    MONEY_BANK_PAID = 2,
    MONEY_BANK_CANCELLED = 3
} money_bank_request_status;

typedef enum money_bank_sale_which { MONEY_BANK_LIST_ALL = 0, MONEY_BANK_LIST_COUNTED_TILL = 1 } money_bank_sale_which;

typedef struct money_bank_night {
    int32_t night;
    uint32_t sales;
    uint32_t other_sales;
    uint32_t not_counted;
    uint32_t refused;
    uint32_t reserved;
    int64_t amount_cents;
    int64_t tip_cents;
    int64_t other_cents;
    int64_t commission_cents;
    int64_t not_counted_cents;
} money_bank_night;

typedef struct money_bank_request {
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
    uint8_t text_missing;
    char iban[BANK_IBAN_MAX];
    uint16_t reason_len;
    uint8_t txn[BANK_ID_BYTES];
    uint32_t reason_at;
    uint32_t reserved;
} money_bank_request;

typedef struct money_bank_bank {
    money_bank_night night[MONEY_BANK_NIGHTS_CAP];
    bank_cardpay_sale kept[MONEY_BANK_KEPT_CAP];
    money_bank_request request[MONEY_BANK_REQUESTS_CAP];
    char reasons[MONEY_BANK_REASON_POOL_BYTES];
    int64_t taken_up_to_utc;
    int64_t newest_utc;
    uint32_t n_nights;
    uint32_t n_kept;
    uint32_t kept_next;
    int32_t frozen_up_to_night;
    uint32_t n_requests;
    uint32_t n_rejected;
    uint32_t n_request_rejected;
    uint32_t n_reason_refused;
    uint32_t reasons_used;
    uint32_t reserved;
} money_bank_bank;

typedef struct money_bank_state {
    money_bank_bank bank;
} money_bank_state;

typedef struct money_bank_span {
    int32_t from_night;
    int32_t to_night;
} money_bank_span;

typedef struct money_bank_sale_list {
    const bank_cardpay_sale **out;
    size_t cap;
    size_t found;
} money_bank_sale_list;

typedef struct money_bank_request_page {
    uint8_t status;
    size_t skip;
    const money_bank_request **out;
    size_t cap;
    size_t matched;
} money_bank_request_page;

_Static_assert(sizeof(money_bank_night) == MONEY_BANK_NIGHT_BYTES, "a night record is 64 bytes");
_Static_assert(offsetof(money_bank_night, amount_cents) == 24, "money_bank_night has no implicit padding");
_Static_assert(offsetof(money_bank_night, not_counted_cents) == 56, "money_bank_night has no implicit padding");
_Static_assert(sizeof(money_bank_request) == MONEY_BANK_REQUEST_BYTES, "a request record is 104 bytes");
_Static_assert(offsetof(money_bank_request, closed_utc) == 32, "money_bank_request has no implicit padding");
_Static_assert(offsetof(money_bank_request, status) == 40, "money_bank_request has no implicit padding");
_Static_assert(offsetof(money_bank_request, iban) == 44, "money_bank_request has no implicit padding");
_Static_assert(offsetof(money_bank_request, reason_len) == 78, "money_bank_request has no implicit padding");
_Static_assert(offsetof(money_bank_request, txn) == 80, "money_bank_request has no implicit padding");
_Static_assert(offsetof(money_bank_request, reason_at) == 96, "money_bank_request has no implicit padding");
_Static_assert(offsetof(money_bank_bank, kept) == 131072, "money_bank_bank has no implicit padding");
_Static_assert(offsetof(money_bank_bank, request) == 524288, "money_bank_bank has no implicit padding");
_Static_assert(offsetof(money_bank_bank, reasons) == 737280, "money_bank_bank has no implicit padding");
_Static_assert(offsetof(money_bank_bank, taken_up_to_utc) == 868352, "money_bank_bank has no implicit padding");
_Static_assert(offsetof(money_bank_bank, n_nights) == 868368, "money_bank_bank has no implicit padding");
_Static_assert(offsetof(money_bank_bank, n_requests) == 868384, "money_bank_bank has no implicit padding");
_Static_assert(offsetof(money_bank_bank, reasons_used) == 868400, "money_bank_bank has no implicit padding");
_Static_assert(sizeof(money_bank_bank) == MONEY_BANK_STATE_BYTES, "the bank state is 868408 bytes");
_Static_assert(sizeof(money_bank_state) == MONEY_BANK_STATE_BYTES, "the module state is the bank state");
_Static_assert(sizeof(bank_cardpay_sale) == 48, "a kept sale is 48 bytes");
_Static_assert(MONEY_BANK_NIGHT_MIN == BANK_DAY_MIN && MONEY_BANK_NIGHT_MAX == BANK_DAY_MAX, "the night range");
_Static_assert(MONEY_BANK_REASON_MAX == BANK_REASON_MAX, "the reason limit of the catalog");
_Static_assert(MONEY_BANK_REQUESTS_CAP == BANK_REQUESTS_MAX, "the request count of the catalog");
_Static_assert(MONEY_BANK_SALE_MAX_CENTS == BANK_SALE_MAX_CENTS, "the sale limit of the catalog");
_Static_assert(MONEY_BANK_REQUEST_MAX_CENTS == BANK_REQUEST_MAX_CENTS, "the request limit of the catalog");

extern const ev_module money_bank_module;

bool money_bank_sale_counted(const bank_cardpay_sale *sale);
core_str_t money_bank_status_name(uint8_t status);
const money_bank_night *money_bank_night_of(const money_bank_bank *state, int32_t night);
size_t money_bank_nights_between(const money_bank_bank *state, const money_bank_span *span,
                                 const money_bank_night **out, size_t cap);
bool money_bank_night_final(const money_bank_bank *state, int32_t night);
bool money_bank_nights_full(const money_bank_bank *state);
bool money_bank_night_needs_room(const money_bank_bank *state, int32_t night);
int64_t money_bank_taken_up_to(const money_bank_bank *state);
int64_t money_bank_newest_utc(const money_bank_bank *state);
int32_t money_bank_frozen_up_to(const money_bank_bank *state);
const bank_cardpay_sale *money_bank_sale_of(const money_bank_bank *state, const uint8_t sale_id[BANK_ID_BYTES]);
size_t money_bank_night_sales(const money_bank_bank *state, int32_t night, const bank_cardpay_sale **out, size_t cap);
size_t money_bank_till_sales(const money_bank_bank *state, int32_t night, money_bank_sale_list *list);

money_bank_request_status money_bank_request_state(const money_bank_bank *state, uint32_t request, int32_t *paid_day);
const money_bank_request *money_bank_request_of(const money_bank_bank *state, uint32_t request);
uint32_t money_bank_request_count(const money_bank_bank *state);
bool money_bank_requests_full(const money_bank_bank *state);
size_t money_bank_requests_list(const money_bank_bank *state, money_bank_request_page *page);
uint32_t money_bank_next_overdue(const money_bank_bank *state, int32_t today, uint32_t after);
core_str_t money_bank_reason(const money_bank_bank *state, uint32_t request);
bool money_bank_reason_complete(const money_bank_bank *state, uint32_t request);
uint32_t money_bank_reason_room(const money_bank_bank *state);

#endif

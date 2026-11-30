#ifndef CARDPAY_H
#define CARDPAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/money/sales/sales.h"

enum {
    CARDPAY_NIGHTS_CAP = 2048,
    CARDPAY_KEPT_CAP = 8192,
    CARDPAY_NIGHT_SALES_MAX = 1024,
    CARDPAY_NIGHT_RECEIPTS_MAX = 1024,
    CARDPAY_NIGHT_MIN = 10957,
    CARDPAY_NIGHT_MAX = 47481,
    CARDPAY_SALE_MAX_CENTS = 10000000,
    CARDPAY_TAKEN_STEP_S = 600,
    CARDPAY_TYPE_CHARGE = 5,
    CARDPAY_MATCH_NEAR_S = 600,
    CARDPAY_MATCH_FAR_S = 3600,
    CARDPAY_GAP_MIN_CENTS = 100,
    CARDPAY_MAX_EMIT = 1,
    CARDPAY_TYPE_VERSION = 1,
    CARDPAY_IDS_AT = 0x00,
    CARDPAY_SLICE = CLUB_SLICE_BANK + 0
};

enum {
    CARDPAY_PUT_SALE = CLUB_BASE_BANK + CLUB_COMMANDS_AT + CARDPAY_IDS_AT,
    CARDPAY_PUT_TAKEN_UP_TO,
    CARDPAY_SALE_SET = CLUB_BASE_BANK + CLUB_FACTS_AT + CARDPAY_IDS_AT,
    CARDPAY_TAKEN_UP_TO,
    CARDPAY_REJECTED
};

typedef enum {
    CARDPAY_STATUS_FINISHED = 1,
    CARDPAY_STATUS_ERROR = 2,
    CARDPAY_STATUS_PENDING = 3,
    CARDPAY_STATUS_REFUNDED = 4,
    CARDPAY_STATUS_CANCELLED = 5,
    CARDPAY_STATUS_DISPUTED = 6,
    CARDPAY_STATUS_OTHER = 7
} cardpay_status_t;

enum { CARDPAY_FLAG_TILL = 1, CARDPAY_FLAG_HAS_PARENT = 2 };

typedef enum {
    CARDPAY_REJECT_BAD_FIELD = 1,
    CARDPAY_REJECT_BAD_NIGHT = 2,
    CARDPAY_REJECT_BAD_AMOUNT = 3,
    CARDPAY_REJECT_BAD_TIME = 4,
    CARDPAY_REJECT_TOO_OLD = 5,
    CARDPAY_REJECT_FULL = 6
} cardpay_reject_t;

typedef struct {
    uint8_t sale_id[CLUB_ID_BYTES];
    int64_t ins_utc;
    int32_t night;
    int32_t amount_cents;
    int32_t tip_cents;
    int32_t commission_cents;
    uint32_t terminal;
    uint8_t status;
    uint8_t type;
    uint8_t flags;
    uint8_t reserved;
} cardpay_sale_t;

typedef struct {
    int64_t up_to_utc;
} cardpay_taken_up_to_t;

typedef struct {
    uint8_t sale[CLUB_ID_BYTES];
    int32_t night;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
} cardpay_rejected_t;

_Static_assert(sizeof(cardpay_sale_t) == 48, "CARDPAY_PUT_SALE / CARDPAY_SALE_SET payload is 48 bytes");
_Static_assert(offsetof(cardpay_sale_t, ins_utc) == 16, "cardpay_sale_t has no implicit padding");
_Static_assert(offsetof(cardpay_sale_t, night) == 24, "cardpay_sale_t has no implicit padding");
_Static_assert(offsetof(cardpay_sale_t, amount_cents) == 28, "cardpay_sale_t has no implicit padding");
_Static_assert(offsetof(cardpay_sale_t, tip_cents) == 32, "cardpay_sale_t has no implicit padding");
_Static_assert(offsetof(cardpay_sale_t, commission_cents) == 36, "cardpay_sale_t has no implicit padding");
_Static_assert(offsetof(cardpay_sale_t, terminal) == 40, "cardpay_sale_t has no implicit padding");
_Static_assert(offsetof(cardpay_sale_t, status) == 44, "cardpay_sale_t has no implicit padding");
_Static_assert(offsetof(cardpay_sale_t, type) == 45, "cardpay_sale_t has no implicit padding");
_Static_assert(offsetof(cardpay_sale_t, flags) == 46, "cardpay_sale_t has no implicit padding");
_Static_assert(offsetof(cardpay_sale_t, reserved) == 47, "cardpay_sale_t has no implicit padding");
_Static_assert(sizeof(cardpay_taken_up_to_t) == 8, "taken up to payloads are 8 bytes");
_Static_assert(sizeof(cardpay_rejected_t) == 24, "CARDPAY_REJECTED payload is 24 bytes");
_Static_assert(offsetof(cardpay_rejected_t, night) == 16, "cardpay_rejected_t has no implicit padding");
_Static_assert(offsetof(cardpay_rejected_t, command) == 20, "cardpay_rejected_t has no implicit padding");
_Static_assert(offsetof(cardpay_rejected_t, reason) == 22, "cardpay_rejected_t has no implicit padding");
_Static_assert(sizeof(cardpay_sale_t) <= EV_PAYLOAD_BYTES, "every payload fits an event");

typedef struct {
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
} cardpay_night_t;

typedef struct {
    cardpay_night_t nights[CARDPAY_NIGHTS_CAP];
    cardpay_sale_t kept[CARDPAY_KEPT_CAP];
    int64_t taken_up_to_utc;
    int64_t newest_utc;
    uint32_t n_nights;
    uint32_t n_kept;
    uint32_t kept_next;
    int32_t frozen_up_to_night;
    uint32_t n_rejected;
    uint32_t reserved;
} cardpay_slice_t;

_Static_assert(sizeof(cardpay_night_t) == 64, "cardpay_night_t is 64 bytes");
_Static_assert(offsetof(cardpay_night_t, amount_cents) == 24, "cardpay_night_t has no implicit padding");
_Static_assert(offsetof(cardpay_night_t, not_counted_cents) == 56, "cardpay_night_t has no implicit padding");
_Static_assert(offsetof(cardpay_slice_t, kept) == 131072, "cardpay_slice_t has no implicit padding");
_Static_assert(offsetof(cardpay_slice_t, taken_up_to_utc) == 524288, "cardpay_slice_t has no implicit padding");
_Static_assert(offsetof(cardpay_slice_t, n_nights) == 524304, "cardpay_slice_t has no implicit padding");
_Static_assert(sizeof(cardpay_slice_t) == 524328, "the cardpay slice is 524,328 bytes");

typedef struct {
    int32_t night;
    uint8_t viva_final;
    uint8_t fiscal_final;
    uint8_t viva_whole;
    uint8_t fiscal_whole;
    uint32_t viva_sales;
    uint32_t fiscal_receipts;
    uint32_t matched_near;
    uint32_t matched_far;
    uint32_t viva_left;
    uint32_t fiscal_left;
    uint32_t not_counted;
    uint8_t truncated;
    uint8_t reserved[3];
    int64_t viva_cents;
    int64_t viva_tip_cents;
    int64_t viva_other_cents;
    int64_t not_counted_cents;
    int64_t fiscal_card_cents;
    int64_t fiscal_tip_cents;
    int64_t difference_cents;
    int64_t viva_left_cents;
    int64_t fiscal_left_cents;
    uint16_t viva_pair[CARDPAY_NIGHT_SALES_MAX];
    uint16_t fiscal_pair[CARDPAY_NIGHT_RECEIPTS_MAX];
    const cardpay_sale_t *viva[CARDPAY_NIGHT_SALES_MAX];
    const sales_kept_t *fiscal[CARDPAY_NIGHT_RECEIPTS_MAX];
} cardpay_match_t;

_Static_assert(offsetof(cardpay_match_t, viva_sales) == 8, "cardpay_match_t has no implicit padding");
_Static_assert(offsetof(cardpay_match_t, truncated) == 36, "cardpay_match_t has no implicit padding");
_Static_assert(offsetof(cardpay_match_t, viva_cents) == 40, "cardpay_match_t has no implicit padding");
_Static_assert(offsetof(cardpay_match_t, viva_pair) == 112, "cardpay_match_t has no implicit padding");
_Static_assert(CARDPAY_NIGHT_RECEIPTS_MAX <= UINT16_MAX, "a pair index fits 16 bits");

extern const ev_type_t cardpay_types[];
extern const size_t cardpay_n_types;
extern const club_module_t cardpay_module;

void cardpay_fold(void *slice, const ev_t *event);
void cardpay_react(const void *const *slices, const ev_t *event, rx_emit_t *out);

bool cardpay_counted(const cardpay_sale_t *sale);
core_str_t cardpay_status_name(uint8_t status);

const cardpay_night_t *cardpay_night(const cardpay_slice_t *cardpay, int32_t night);
size_t cardpay_nights_between(const cardpay_slice_t *cardpay, int32_t from_night, int32_t to_night,
                              const cardpay_night_t **out, size_t cap);
bool cardpay_night_final(const cardpay_slice_t *cardpay, int32_t night);
bool cardpay_nights_full(const cardpay_slice_t *cardpay);
int64_t cardpay_taken_up_to(const cardpay_slice_t *cardpay);
int64_t cardpay_newest_utc(const cardpay_slice_t *cardpay);
int32_t cardpay_frozen_up_to(const cardpay_slice_t *cardpay);
const cardpay_sale_t *cardpay_sale(const cardpay_slice_t *cardpay, const uint8_t sale_id[CLUB_ID_BYTES]);
size_t cardpay_night_sales(const cardpay_slice_t *cardpay, int32_t night, const cardpay_sale_t **out, size_t cap);

bool cardpay_match_night(const cardpay_slice_t *cardpay, const sales_slice_t *sales, int32_t night,
                         cardpay_match_t *out);
bool cardpay_gap(const cardpay_slice_t *cardpay, const sales_slice_t *sales, int32_t night, int64_t *gap_cents);
#endif

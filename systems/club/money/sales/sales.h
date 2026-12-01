#ifndef SALES_H
#define SALES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"

enum {
    SALES_NIGHTS_CAP = 1024,
    SALES_KEPT_CAP = 4096,
    SALES_NIGHT_MIN = 10957,
    SALES_NIGHT_MAX = 47481,
    SALES_RECEIPT_MAX_CENTS = 10000000,
    SALES_NIGHT_MAX_CENTS = 100000000,
    SALES_TAKEN_STEP_S = 600,
    SALES_TYPE_VERSION = 1,
    SALES_IDS_AT = 0x00,
    SALES_SLICE = CLUB_SLICE_MONEY + 0
};

enum {
    SALES_PUT_RECEIPT = CLUB_BASE_MONEY + CLUB_COMMANDS_AT + SALES_IDS_AT,
    SALES_PUT_NIGHT_TOTALS,
    SALES_PUT_TAKEN_UP_TO,
    SALES_RECEIPT_SET = CLUB_BASE_MONEY + CLUB_FACTS_AT + SALES_IDS_AT,
    SALES_NIGHT_TOTALS_SET,
    SALES_NIGHT_TOTALS_DROPPED,
    SALES_TAKEN_UP_TO,
    SALES_REJECTED
};

typedef enum { SALES_REG_DOOR = 1, SALES_REG_BAR = 2, SALES_REG_OTHER = 3 } sales_register_t;

typedef enum { SALES_STATUS_OPEN = 1, SALES_STATUS_COMPLETE = 2, SALES_STATUS_VOID = 3 } sales_status_t;

typedef enum { SALES_KIND_SALE = 1, SALES_KIND_REFUND = 2 } sales_kind_t;

typedef enum { SALES_SOURCE_NONE = 0, SALES_SOURCE_RECEIPTS = 1, SALES_SOURCE_TOTALS = 2 } sales_source_t;

typedef enum {
    SALES_REJECT_BAD_FIELD = 1,
    SALES_REJECT_BAD_NIGHT = 2,
    SALES_REJECT_BAD_AMOUNT = 3,
    SALES_REJECT_BAD_TIME = 4,
    SALES_REJECT_TOO_OLD = 5,
    SALES_REJECT_HAS_RECEIPTS = 6,
    SALES_REJECT_FULL = 7
} sales_reject_t;

typedef struct {
    uint32_t receipt;
    int32_t night;
    int64_t complete_utc;
    int32_t cash_cents;
    int32_t card_cents;
    int32_t other_cents;
    int32_t tip_cents;
    uint8_t reg;
    uint8_t status;
    uint8_t kind;
    uint8_t reserved[5];
} sales_receipt_t;

typedef struct {
    int32_t night;
    uint32_t reserved;
    int64_t bar_cents;
    int64_t door_cents;
} sales_night_totals_t;

typedef struct {
    int64_t up_to_utc;
} sales_taken_up_to_t;

typedef struct {
    uint32_t receipt;
    int32_t night;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved[5];
} sales_rejected_t;

_Static_assert(sizeof(sales_receipt_t) == 40, "SALES_PUT_RECEIPT / SALES_RECEIPT_SET payload is 40 bytes");
_Static_assert(offsetof(sales_receipt_t, night) == 4, "sales_receipt_t has no implicit padding");
_Static_assert(offsetof(sales_receipt_t, complete_utc) == 8, "sales_receipt_t has no implicit padding");
_Static_assert(offsetof(sales_receipt_t, cash_cents) == 16, "sales_receipt_t has no implicit padding");
_Static_assert(offsetof(sales_receipt_t, card_cents) == 20, "sales_receipt_t has no implicit padding");
_Static_assert(offsetof(sales_receipt_t, other_cents) == 24, "sales_receipt_t has no implicit padding");
_Static_assert(offsetof(sales_receipt_t, tip_cents) == 28, "sales_receipt_t has no implicit padding");
_Static_assert(offsetof(sales_receipt_t, reg) == 32, "sales_receipt_t has no implicit padding");
_Static_assert(offsetof(sales_receipt_t, status) == 33, "sales_receipt_t has no implicit padding");
_Static_assert(offsetof(sales_receipt_t, kind) == 34, "sales_receipt_t has no implicit padding");
_Static_assert(offsetof(sales_receipt_t, reserved) == 35, "sales_receipt_t has no implicit padding");
_Static_assert(sizeof(sales_night_totals_t) == 24, "night totals payloads are 24 bytes");
_Static_assert(offsetof(sales_night_totals_t, bar_cents) == 8, "sales_night_totals_t has no implicit padding");
_Static_assert(offsetof(sales_night_totals_t, door_cents) == 16, "sales_night_totals_t has no implicit padding");
_Static_assert(sizeof(sales_taken_up_to_t) == 8, "taken up to payloads are 8 bytes");
_Static_assert(sizeof(sales_rejected_t) == 16, "SALES_REJECTED payload is 16 bytes");
_Static_assert(offsetof(sales_rejected_t, command) == 8, "sales_rejected_t has no implicit padding");
_Static_assert(offsetof(sales_rejected_t, reason) == 10, "sales_rejected_t has no implicit padding");
_Static_assert(offsetof(sales_rejected_t, reserved) == 11, "sales_rejected_t has no implicit padding");
_Static_assert(sizeof(sales_receipt_t) <= EV_PAYLOAD_BYTES, "every payload fits an event");

enum {
    SALES_SPLIT_REGISTERS = 2,
    SALES_SPLIT_PARTS = 2,
    SALES_NIGHT_HOURS = 24,
    SALES_SPLIT_DOOR = 0,
    SALES_SPLIT_BAR = 1,
    SALES_PART_START_DAY = 0,
    SALES_PART_AFTER_MIDNIGHT = 1
};

typedef struct {
    int64_t cash_cents;
    int64_t card_cents;
    int64_t other_cents;
    int64_t tip_cents;
    int64_t refund_cents;
} sales_split_t;

typedef struct {
    uint16_t receipts;
    uint16_t reserved;
    int32_t cents;
} sales_hour_t;

typedef struct {
    int64_t cash_cents, card_cents, other_cents, tip_cents, refund_cents;
    uint32_t nights;
    uint32_t reserved;
} sales_month_t;

typedef struct {
    int32_t night;
    uint8_t source;
    uint8_t totals_dropped;
    uint8_t reserved[2];
    uint32_t receipts;
    uint32_t refunds;
    uint32_t voided;
    uint32_t open;
    uint32_t refused;
    uint32_t reserved2;
    int64_t bar_cents;
    int64_t door_cents;
    int64_t other_reg_cents;
    int64_t cash_cents;
    int64_t card_cents;
    int64_t other_pay_cents;
    int64_t tip_cents;
    int64_t open_cents;
    sales_split_t split[SALES_SPLIT_REGISTERS][SALES_SPLIT_PARTS];
    sales_hour_t hours[SALES_SPLIT_REGISTERS][SALES_NIGHT_HOURS];
} sales_night_t;

typedef struct {
    uint32_t receipt;
    int32_t night;
    int64_t complete_utc;
    int32_t cash_cents;
    int32_t card_cents;
    int32_t other_cents;
    int32_t tip_cents;
    uint8_t reg;
    uint8_t status;
    uint8_t kind;
    uint8_t reserved[5];
} sales_kept_t;

typedef struct {
    sales_night_t nights[SALES_NIGHTS_CAP];
    sales_kept_t kept[SALES_KEPT_CAP];
    int64_t taken_up_to_utc;
    uint32_t n_nights;
    uint32_t n_kept;
    uint32_t kept_next;
    int32_t frozen_up_to_night;
    uint32_t n_rejected;
    uint32_t reserved;
} sales_slice_t;

_Static_assert(sizeof(sales_split_t) == 40, "sales_split_t is 40 bytes");
_Static_assert(sizeof(sales_hour_t) == 8, "sales_hour_t is 8 bytes");
_Static_assert(offsetof(sales_hour_t, cents) == 4, "sales_hour_t has no implicit padding");
_Static_assert(sizeof(sales_month_t) == 48, "sales_month_t is 48 bytes");
_Static_assert(sizeof(sales_night_t) == 640, "sales_night_t is 640 bytes");
_Static_assert(offsetof(sales_night_t, split) == 96, "the split follows the night totals");
_Static_assert(offsetof(sales_night_t, hours) == 256, "the hours follow the split");
_Static_assert(offsetof(sales_night_t, receipts) == 8, "sales_night_t has no implicit padding");
_Static_assert(offsetof(sales_night_t, bar_cents) == 32, "sales_night_t has no implicit padding");
_Static_assert(offsetof(sales_night_t, open_cents) == 88, "sales_night_t has no implicit padding");
_Static_assert(sizeof(sales_kept_t) == 40, "sales_kept_t is 40 bytes");
_Static_assert(offsetof(sales_kept_t, complete_utc) == 8, "sales_kept_t has no implicit padding");
_Static_assert(offsetof(sales_kept_t, reg) == 32, "sales_kept_t has no implicit padding");
_Static_assert(offsetof(sales_kept_t, reserved) == 35, "sales_kept_t has no implicit padding");
_Static_assert(sizeof(sales_slice_t) == 819232, "the sales slice is 819,232 bytes");
_Static_assert(offsetof(sales_slice_t, kept) == 655360, "sales_slice_t has no implicit padding");
_Static_assert(offsetof(sales_slice_t, taken_up_to_utc) == 819200, "sales_slice_t has no implicit padding");

extern const ev_type_t sales_types[];
extern const size_t sales_n_types;
extern const club_module_t sales_module;

void sales_fold(void *slice, const ev_t *e);
void sales_react(const void *const *slices, const ev_t *e, rx_emit_t *out);

const sales_night_t *sales_night(const sales_slice_t *s, int32_t night);
size_t sales_nights_between(const sales_slice_t *s, int32_t from_night, int32_t to_night, const sales_night_t **out,
                            size_t cap);
bool sales_night_final(const sales_slice_t *s, int32_t night);
bool sales_nights_full(const sales_slice_t *s);

int64_t sales_taken_up_to(const sales_slice_t *s);
const sales_kept_t *sales_receipt(const sales_slice_t *s, uint32_t receipt);
size_t sales_open_receipts(const sales_slice_t *s, uint32_t *out, size_t cap);
int32_t sales_frozen_up_to(const sales_slice_t *s);
size_t sales_night_receipts(const sales_slice_t *s, int32_t night, const sales_kept_t **out, size_t cap);

bool sales_month_register(const sales_slice_t *s, uint8_t reg, int32_t month_first, sales_month_t *out);
bool sales_night_hours(const sales_slice_t *s, int32_t night, uint8_t reg, sales_hour_t out[24]);
#endif

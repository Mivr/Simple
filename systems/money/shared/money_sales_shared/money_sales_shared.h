#ifndef SYSTEMS_MONEY_SHARED_MONEY_SALES_SHARED_MONEY_SALES_SHARED_H
#define SYSTEMS_MONEY_SHARED_MONEY_SALES_SHARED_MONEY_SALES_SHARED_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/money/catalog/money_catalog.h"

enum {
    MONEY_SALES_SHARED_NIGHTS_CAP = 1024,
    MONEY_SALES_SHARED_KEPT_CAP = 4096,
    MONEY_SALES_SHARED_LANES = 2,
    MONEY_SALES_SHARED_LANE_DOOR = 0,
    MONEY_SALES_SHARED_LANE_BAR = 1,
    MONEY_SALES_SHARED_PARTS = 2,
    MONEY_SALES_SHARED_PART_START_DAY = 0,
    MONEY_SALES_SHARED_PART_AFTER_MIDNIGHT = 1,
    MONEY_SALES_SHARED_HOURS = 24,
    MONEY_SALES_SHARED_UTC_OFFSET_S = 7200,
    MONEY_SALES_SHARED_REJECT_TOO_OLD = 5,
    MONEY_SALES_SHARED_SPLIT_BYTES = 40,
    MONEY_SALES_SHARED_MONTH_BYTES = 48,
    MONEY_SALES_SHARED_NIGHT_BYTES = 640,
    MONEY_SALES_SHARED_KEPT_BYTES = 40,
    MONEY_SALES_SHARED_STATE_BYTES = 819232
};

typedef struct money_sales_shared_split {
    int64_t cash_cents;
    int64_t card_cents;
    int64_t other_cents;
    int64_t tip_cents;
    int64_t refund_cents;
} money_sales_shared_split;

typedef struct money_sales_shared_month {
    int64_t cash_cents;
    int64_t card_cents;
    int64_t other_cents;
    int64_t tip_cents;
    int64_t refund_cents;
    uint32_t nights;
    uint32_t reserved;
} money_sales_shared_month;

typedef struct money_sales_shared_night {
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
    money_sales_shared_split split[MONEY_SALES_SHARED_LANES][MONEY_SALES_SHARED_PARTS];
    money_sales_hour hours[MONEY_SALES_SHARED_LANES][MONEY_SALES_SHARED_HOURS];
} money_sales_shared_night;

typedef struct money_sales_shared_kept {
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
} money_sales_shared_kept;

typedef struct money_sales_shared_sales {
    money_sales_shared_night nights[MONEY_SALES_SHARED_NIGHTS_CAP];
    money_sales_shared_kept kept[MONEY_SALES_SHARED_KEPT_CAP];
    int64_t taken_up_to_utc;
    uint32_t n_nights;
    uint32_t n_kept;
    uint32_t kept_next;
    int32_t frozen_up_to_night;
    uint32_t n_rejected;
    uint32_t reserved;
} money_sales_shared_sales;

typedef struct money_sales_shared_state {
    money_sales_shared_sales sales;
} money_sales_shared_state;

typedef struct money_sales_shared_range {
    int32_t first_night;
    int32_t last_night;
} money_sales_shared_range;

_Static_assert(sizeof(money_sales_shared_split) == MONEY_SALES_SHARED_SPLIT_BYTES, "a split record is 40 bytes");
_Static_assert(sizeof(money_sales_shared_month) == MONEY_SALES_SHARED_MONTH_BYTES, "a month record is 48 bytes");
_Static_assert(sizeof(money_sales_shared_night) == MONEY_SALES_SHARED_NIGHT_BYTES, "a night record is 640 bytes");
_Static_assert(offsetof(money_sales_shared_night, bar_cents) == 32, "money_sales_shared_night has no implicit padding");
_Static_assert(offsetof(money_sales_shared_night, open_cents) == 88, "money_sales_shared_night has no implicit padding");
_Static_assert(offsetof(money_sales_shared_night, split) == 96, "the split follows the night totals");
_Static_assert(offsetof(money_sales_shared_night, hours) == 256, "the hours follow the split");
_Static_assert(sizeof(money_sales_shared_kept) == MONEY_SALES_SHARED_KEPT_BYTES, "a kept record is 40 bytes");
_Static_assert(sizeof(money_sales_shared_kept) == sizeof(money_sales_receipt), "a kept record is laid out as the receipt fact");
_Static_assert(offsetof(money_sales_shared_kept, complete_utc) == offsetof(money_sales_receipt, complete_utc), "kept layout");
_Static_assert(offsetof(money_sales_shared_kept, reg) == offsetof(money_sales_receipt, reg), "kept layout");
_Static_assert(offsetof(money_sales_shared_sales, kept) == 655360, "money_sales_shared_sales has no implicit padding");
_Static_assert(offsetof(money_sales_shared_sales, taken_up_to_utc) == 819200, "money_sales_shared_sales has no implicit padding");
_Static_assert(sizeof(money_sales_shared_sales) == MONEY_SALES_SHARED_STATE_BYTES, "the sales state is 819232 bytes");
_Static_assert(sizeof(money_sales_shared_state) == MONEY_SALES_SHARED_STATE_BYTES, "the module state is the sales state");
_Static_assert(MONEY_SALES_SHARED_HOURS == MONEY_NIGHT_HOURS, "the hours of a night");
_Static_assert(sizeof(money_sales_hour) == 8, "an hour record is 8 bytes");

extern const ev_module money_sales_shared_module;

const money_sales_shared_night *money_sales_shared_night_of(const money_sales_shared_sales *state, int32_t night);
size_t money_sales_shared_nights_between(const money_sales_shared_sales *state, const money_sales_shared_range *range,
                                         const money_sales_shared_night **out, size_t capacity);
bool money_sales_shared_night_final(const money_sales_shared_sales *state, int32_t night);
bool money_sales_shared_nights_full(const money_sales_shared_sales *state);
int64_t money_sales_shared_taken_up_to(const money_sales_shared_sales *state);
int32_t money_sales_shared_frozen_up_to(const money_sales_shared_sales *state);
const money_sales_shared_kept *money_sales_shared_receipt(const money_sales_shared_sales *state, uint32_t receipt);
size_t money_sales_shared_open_receipts(const money_sales_shared_sales *state, uint32_t *out, size_t capacity);
size_t money_sales_shared_night_receipts(const money_sales_shared_sales *state, int32_t night,
                                         const money_sales_shared_kept **out, size_t capacity);
bool money_sales_shared_month_register(const money_sales_shared_sales *state, uint8_t lane_register, int32_t month_first,
                                       money_sales_shared_month *out);
bool money_sales_shared_night_hours(const money_sales_shared_sales *state, int32_t night, uint8_t lane_register,
                                    money_sales_hour out[MONEY_SALES_SHARED_HOURS]);

#endif

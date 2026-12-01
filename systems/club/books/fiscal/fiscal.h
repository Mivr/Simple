#ifndef FISCAL_H
#define FISCAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/money/sales/sales.h"

enum {
    FISCAL_DEVICES_CAP = 8,
    FISCAL_REPORTS_CAP = 1024,
    FISCAL_SERIAL_MAX = 16,
    FISCAL_MEMORY_MAX = 16,
    FISCAL_LABEL_MAX = 16,
    FISCAL_AMOUNTS = 5,
    FISCAL_RATES = 4,
    FISCAL_RATE_MAX = 2500,
    FISCAL_RATE_STANDARD = 2000,
    FISCAL_RATE_SCALE = 10000,
    FISCAL_REVIEW_MASK = 0x1F,
    FISCAL_TOLERANCE_CENTS = 100,
    FISCAL_CURRENCY_MAX = 999,
    FISCAL_DAY_MIN = 10957,
    FISCAL_DAY_MAX = 47481,
    FISCAL_MAX_EMIT = 1,
    FISCAL_TYPE_VERSION = 1,
    FISCAL_SLICE = CLUB_SLICE_BOOKS + 2
};

static const int64_t FISCAL_AMOUNT_MAX_CENTS = 10000000000;

enum {
    FISCAL_PUT_DEVICE = CLUB_BASE_BOOKS + CLUB_COMMANDS_AT + 0x20,
    FISCAL_PUT_REPORT,
    FISCAL_DEVICE_SET = CLUB_BASE_BOOKS + CLUB_FACTS_AT + 0x20,
    FISCAL_REPORT_SET,
    FISCAL_REJECTED
};

typedef enum { FISCAL_VENDOR_DATECS = 1, FISCAL_VENDOR_DAISY = 2, FISCAL_VENDOR_OTHER = 3 } fiscal_vendor_t;

typedef enum { FISCAL_MIRROR_POS = 1, FISCAL_MIRROR_NONE = 2 } fiscal_mirror_t;

typedef enum { FISCAL_REPORT_PAYMENTS = 1, FISCAL_REPORT_VAT = 2 } fiscal_report_kind_t;

typedef enum { FISCAL_SOURCE_PRINTED = 1, FISCAL_SOURCE_ZSUM = 2 } fiscal_source_t;

enum { FISCAL_FLAG_CHECKED = 1, FISCAL_FLAG_OTHER_GROUPS = 2 };

typedef enum {
    FISCAL_PAY_CASH = 0,
    FISCAL_PAY_CARD = 1,
    FISCAL_PAY_OTHER = 2,
    FISCAL_PAY_TOTAL = 3,
    FISCAL_PAY_STORNO = 4
} fiscal_payment_index_t;

typedef enum {
    FISCAL_GROUP_A = 0,
    FISCAL_GROUP_B = 1,
    FISCAL_GROUP_V = 2,
    FISCAL_GROUP_G = 3,
    FISCAL_VAT_TOTAL = 4
} fiscal_vat_index_t;

enum {
    FISCAL_HELD_PAYMENTS_PRINTED = 1,
    FISCAL_HELD_PAYMENTS_ZSUM = 2,
    FISCAL_HELD_VAT_PRINTED = 4,
    FISCAL_HELD_VAT_ZSUM = 8
};

typedef enum {
    FISCAL_REJECT_BAD_FIELD = 1,
    FISCAL_REJECT_BAD_DATE = 2,
    FISCAL_REJECT_BAD_AMOUNT = 3,
    FISCAL_REJECT_UNKNOWN = 4,
    FISCAL_REJECT_NOT_ACTIVE = 5,
    FISCAL_REJECT_CLOSED = 6,
    FISCAL_REJECT_FIXED = 7,
    FISCAL_REJECT_PERSON_DECIDED = 8,
    FISCAL_REJECT_FULL = 9
} fiscal_reject_t;

typedef struct {
    uint8_t device;
    uint8_t register_kind;
    uint16_t pos_register;
    int32_t from_day;
    int32_t to_day;
    uint8_t serial_len;
    uint8_t memory_len;
    uint8_t label_len;
    uint8_t vendor;
    char serial[FISCAL_SERIAL_MAX];
    char memory[FISCAL_MEMORY_MAX];
    char label[FISCAL_LABEL_MAX];
    uint8_t mirror;
    uint8_t reserved[7];
} fiscal_device_t;

typedef struct {
    uint8_t device;
    uint8_t kind;
    uint16_t currency;
    int32_t month_day;
    uint32_t file;
    uint32_t first_z;
    uint32_t last_z;
    uint8_t flags;
    uint8_t review;
    uint8_t source;
    uint8_t z_count;
    int64_t amounts[FISCAL_AMOUNTS];
    uint16_t rates[FISCAL_RATES];
} fiscal_report_t;

typedef struct {
    int32_t month_day;
    uint16_t command;
    uint8_t device;
    uint8_t kind;
    uint8_t reason;
    uint8_t source;
    uint8_t reserved[6];
} fiscal_rejected_t;

typedef struct {
    fiscal_device_t devices[FISCAL_DEVICES_CAP];
    fiscal_report_t reports[FISCAL_REPORTS_CAP];
    uint32_t n_devices;
    uint32_t n_reports;
    uint32_t n_rejected;
    uint32_t reserved;
} fiscal_slice_t;

typedef struct {
    int64_t cash_cents;
    int64_t card_cents;
    int64_t other_cents;
    int64_t total_cents;
    int64_t tip_cents;
    int64_t refund_cents;
    int64_t turnover_cents[FISCAL_RATES];
    uint32_t nights;
    uint32_t reserved;
} fiscal_expected_t;

typedef struct {
    uint8_t device;
    uint8_t mirror;
    uint8_t held;
    uint8_t files;
    uint8_t vat_ok;
    uint8_t z_gap;
    uint8_t printed_agrees;
    uint8_t ok;
    uint32_t previous_last_z;
    uint32_t first_z;
    int64_t payments_difference[FISCAL_AMOUNTS];
    int64_t vat_difference[FISCAL_AMOUNTS];
} fiscal_device_check_t;

typedef struct {
    fiscal_expected_t expected;
    int64_t payments[FISCAL_AMOUNTS];
    int64_t vat[FISCAL_AMOUNTS];
    int64_t payments_difference[FISCAL_AMOUNTS];
    int64_t vat_difference[FISCAL_AMOUNTS];
    int64_t zsum_payments[FISCAL_AMOUNTS];
    int64_t zsum_vat[FISCAL_AMOUNTS];
    uint8_t register_kind;
    uint8_t pos_devices;
    uint8_t none_devices;
    uint8_t has_payments;
    uint8_t has_vat;
    uint8_t files_ok;
    uint8_t other_groups;
    uint8_t vat_ok;
    uint8_t ok;
    uint8_t reserved[7];
} fiscal_compare_t;

typedef struct {
    int64_t payments[FISCAL_AMOUNTS];
    int64_t vat[FISCAL_AMOUNTS];
    uint8_t register_kind;
    uint8_t devices;
    uint8_t from_receipts;
    uint8_t reserved[5];
} fiscal_register_month_t;

_Static_assert(sizeof(fiscal_device_t) == 72, "the device payloads are 72 bytes");
_Static_assert(offsetof(fiscal_device_t, register_kind) == 1, "fiscal_device_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_t, pos_register) == 2, "fiscal_device_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_t, from_day) == 4, "fiscal_device_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_t, to_day) == 8, "fiscal_device_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_t, serial_len) == 12, "fiscal_device_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_t, memory_len) == 13, "fiscal_device_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_t, label_len) == 14, "fiscal_device_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_t, vendor) == 15, "fiscal_device_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_t, serial) == 16, "fiscal_device_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_t, memory) == 32, "fiscal_device_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_t, label) == 48, "fiscal_device_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_t, mirror) == 64, "fiscal_device_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_t, reserved) == 65, "fiscal_device_t has no implicit padding");
_Static_assert(sizeof(fiscal_report_t) == 72, "the report payloads are 72 bytes");
_Static_assert(offsetof(fiscal_report_t, kind) == 1, "fiscal_report_t has no implicit padding");
_Static_assert(offsetof(fiscal_report_t, currency) == 2, "fiscal_report_t has no implicit padding");
_Static_assert(offsetof(fiscal_report_t, month_day) == 4, "fiscal_report_t has no implicit padding");
_Static_assert(offsetof(fiscal_report_t, file) == 8, "fiscal_report_t has no implicit padding");
_Static_assert(offsetof(fiscal_report_t, first_z) == 12, "fiscal_report_t has no implicit padding");
_Static_assert(offsetof(fiscal_report_t, last_z) == 16, "fiscal_report_t has no implicit padding");
_Static_assert(offsetof(fiscal_report_t, flags) == 20, "fiscal_report_t has no implicit padding");
_Static_assert(offsetof(fiscal_report_t, review) == 21, "fiscal_report_t has no implicit padding");
_Static_assert(offsetof(fiscal_report_t, source) == 22, "fiscal_report_t has no implicit padding");
_Static_assert(offsetof(fiscal_report_t, z_count) == 23, "fiscal_report_t has no implicit padding");
_Static_assert(offsetof(fiscal_report_t, amounts) == 24, "fiscal_report_t has no implicit padding");
_Static_assert(offsetof(fiscal_report_t, rates) == 64, "fiscal_report_t has no implicit padding");
_Static_assert(sizeof(fiscal_rejected_t) == 16, "FISCAL_REJECTED payload is 16 bytes");
_Static_assert(offsetof(fiscal_rejected_t, command) == 4, "fiscal_rejected_t has no implicit padding");
_Static_assert(offsetof(fiscal_rejected_t, device) == 6, "fiscal_rejected_t has no implicit padding");
_Static_assert(offsetof(fiscal_rejected_t, kind) == 7, "fiscal_rejected_t has no implicit padding");
_Static_assert(offsetof(fiscal_rejected_t, reason) == 8, "fiscal_rejected_t has no implicit padding");
_Static_assert(offsetof(fiscal_rejected_t, source) == 9, "fiscal_rejected_t has no implicit padding");
_Static_assert(offsetof(fiscal_rejected_t, reserved) == 10, "fiscal_rejected_t has no implicit padding");
_Static_assert(offsetof(fiscal_slice_t, reports) == 576, "fiscal_slice_t has no implicit padding");
_Static_assert(offsetof(fiscal_slice_t, n_devices) == 74304, "fiscal_slice_t has no implicit padding");
_Static_assert(sizeof(fiscal_slice_t) == 74320, "the fiscal slice is 74,320 bytes");
_Static_assert(sizeof(fiscal_expected_t) == 88, "fiscal_expected_t has no implicit padding");
_Static_assert(offsetof(fiscal_expected_t, nights) == 80, "fiscal_expected_t has no implicit padding");
_Static_assert(sizeof(fiscal_device_check_t) == 96, "fiscal_device_check_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_check_t, previous_last_z) == 8, "fiscal_device_check_t has no implicit padding");
_Static_assert(offsetof(fiscal_device_check_t, payments_difference) == 16,
               "fiscal_device_check_t has no implicit padding");
_Static_assert(sizeof(fiscal_compare_t) == 344, "fiscal_compare_t has no implicit padding");
_Static_assert(offsetof(fiscal_compare_t, register_kind) == 328, "fiscal_compare_t has no implicit padding");
_Static_assert(sizeof(fiscal_register_month_t) == 88, "fiscal_register_month_t has no implicit padding");
_Static_assert(offsetof(fiscal_register_month_t, register_kind) == 80, "fiscal_register_month_t has no implicit padding");
_Static_assert(FISCAL_REVIEW_MASK == (1 << FISCAL_AMOUNTS) - 1, "one review bit per amount");
_Static_assert(FISCAL_PUT_DEVICE == 0x1020, "fiscal commands are 0x1020..0x1021");
_Static_assert(FISCAL_PUT_REPORT == 0x1021, "fiscal commands are 0x1020..0x1021");
_Static_assert(FISCAL_DEVICE_SET == 0x1060, "fiscal facts are 0x1060..0x1062");
_Static_assert(FISCAL_REJECTED == 0x1062, "fiscal facts are 0x1060..0x1062");
_Static_assert(FISCAL_SLICE == 58, "FISCAL_SLICE is CLUB_SLICE_BOOKS + 2");

extern const ev_type_t fiscal_types[];
extern const size_t fiscal_n_types;
extern const club_module_t fiscal_module;

void fiscal_fold(void *slice, const ev_t *event);
void fiscal_react(const void *const *slices, const ev_t *event, rx_emit_t *out);

const fiscal_device_t *fiscal_device(const fiscal_slice_t *slice, uint8_t device);
size_t fiscal_devices(const fiscal_slice_t *slice, const fiscal_device_t **out, size_t cap);
const fiscal_device_t *fiscal_device_by_serial(const fiscal_slice_t *slice, core_str_t serial, int32_t day);
bool fiscal_active(const fiscal_slice_t *slice, uint8_t device, int32_t month_day);
const fiscal_report_t *fiscal_report(const fiscal_slice_t *slice, uint8_t device, uint8_t kind, int32_t month_day,
                                     uint16_t currency, uint8_t source);
bool fiscal_vat_ok(const fiscal_report_t *report);
bool fiscal_expected(const sales_slice_t *sales, uint8_t register_kind, int32_t month_day, fiscal_expected_t *out);
bool fiscal_device_check(const fiscal_slice_t *fiscal, uint8_t device, int32_t month_day, fiscal_device_check_t *out);
bool fiscal_compare(const fiscal_slice_t *fiscal, const sales_slice_t *sales, uint8_t register_kind, int32_t month_day,
                    fiscal_compare_t *out);
bool fiscal_register_month(const fiscal_slice_t *fiscal, const sales_slice_t *sales, uint8_t register_kind,
                           int32_t month_day, fiscal_register_month_t *out);
#endif

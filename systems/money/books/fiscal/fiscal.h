#ifndef SYSTEMS_MONEY_BOOKS_FISCAL_FISCAL_H
#define SYSTEMS_MONEY_BOOKS_FISCAL_FISCAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum {
    FISCAL_DEVICES_CAP = 8,
    FISCAL_REPORTS_CAP = 1024,
    FISCAL_MONTHS = 1200,
    FISCAL_MONTH_WORDS = 19,
    FISCAL_FIRST_YEAR = 2000,
    FISCAL_RATE_STANDARD = 2000,
    FISCAL_RATE_SCALE = 10000,
    FISCAL_TOLERANCE_CENTS = 100,
    FISCAL_EURO = 978,
    FISCAL_UTC_OFFSET_S = 7200,
    FISCAL_BOOK_BYTES = 74472
};

static const int64_t FISCAL_AMOUNT_MAX_CENTS = 10000000000;

enum { FISCAL_PAY_CASH = 0, FISCAL_PAY_CARD = 1, FISCAL_PAY_OTHER = 2, FISCAL_PAY_TOTAL = 3, FISCAL_PAY_STORNO = 4 };

enum { FISCAL_GROUP_A = 0, FISCAL_GROUP_B = 1, FISCAL_GROUP_V = 2, FISCAL_GROUP_G = 3, FISCAL_VAT_TOTAL = 4 };

enum {
    FISCAL_HELD_PAYMENTS_PRINTED = 1,
    FISCAL_HELD_PAYMENTS_ZSUM = 2,
    FISCAL_HELD_VAT_PRINTED = 4,
    FISCAL_HELD_VAT_ZSUM = 8
};

typedef struct fiscal_book {
    books_fiscal_device_set devices[FISCAL_DEVICES_CAP];
    books_fiscal_report_set reports[FISCAL_REPORTS_CAP];
    uint64_t closed[FISCAL_MONTH_WORDS];
    uint32_t n_devices;
    uint32_t n_reports;
    uint32_t n_rejected;
    uint32_t reserved;
} fiscal_book;

typedef struct fiscal_state {
    fiscal_book book;
} fiscal_state;

typedef struct fiscal_key {
    int32_t month_day;
    uint16_t currency;
    uint8_t device;
    uint8_t kind;
    uint8_t source;
    uint8_t reserved[3];
} fiscal_key;

typedef struct fiscal_month {
    int32_t month_day;
    uint8_t register_kind;
    uint8_t reserved[3];
} fiscal_month;

typedef struct fiscal_expected {
    int64_t cash_cents;
    int64_t card_cents;
    int64_t other_cents;
    int64_t total_cents;
    int64_t tip_cents;
    int64_t refund_cents;
    int64_t turnover_cents[BOOKS_RATES];
    uint32_t nights;
    uint32_t reserved;
} fiscal_expected;

typedef struct fiscal_device_check {
    uint8_t device;
    uint8_t mirror;
    uint8_t held;
    uint8_t files;
    uint8_t vat_ok;
    uint8_t z_gap;
    uint8_t printed_agrees;
    uint8_t in_order;
    uint32_t previous_last_z;
    uint32_t first_z;
    int64_t payments_difference[BOOKS_AMOUNTS];
    int64_t vat_difference[BOOKS_AMOUNTS];
} fiscal_device_check;

typedef struct fiscal_compare {
    fiscal_expected expected;
    int64_t payments[BOOKS_AMOUNTS];
    int64_t vat[BOOKS_AMOUNTS];
    int64_t payments_difference[BOOKS_AMOUNTS];
    int64_t vat_difference[BOOKS_AMOUNTS];
    int64_t zsum_payments[BOOKS_AMOUNTS];
    int64_t zsum_vat[BOOKS_AMOUNTS];
    uint8_t register_kind;
    uint8_t pos_devices;
    uint8_t none_devices;
    uint8_t has_payments;
    uint8_t has_vat;
    uint8_t files_ok;
    uint8_t other_groups;
    uint8_t vat_ok;
    uint8_t in_order;
    uint8_t reserved[7];
} fiscal_compare;

typedef struct fiscal_register_month {
    int64_t payments[BOOKS_AMOUNTS];
    int64_t vat[BOOKS_AMOUNTS];
    uint8_t register_kind;
    uint8_t devices;
    uint8_t from_receipts;
    uint8_t reserved[5];
} fiscal_register_month;

_Static_assert(offsetof(fiscal_book, reports) == 576, "fiscal_book has no implicit padding");
_Static_assert(offsetof(fiscal_book, closed) == 74304, "fiscal_book has no implicit padding");
_Static_assert(offsetof(fiscal_book, n_devices) == 74456, "fiscal_book has no implicit padding");
_Static_assert(sizeof(fiscal_book) == FISCAL_BOOK_BYTES, "the fiscal book is 74,472 bytes");
_Static_assert(sizeof(fiscal_state) == FISCAL_BOOK_BYTES, "the module state is the book");
_Static_assert(FISCAL_MONTH_WORDS * 64 >= FISCAL_MONTHS, "every month of 2000 to 2099 has a bit");
_Static_assert(sizeof(fiscal_key) == 12, "fiscal_key has no implicit padding");
_Static_assert(sizeof(fiscal_month) == 8, "fiscal_month has no implicit padding");
_Static_assert(sizeof(fiscal_expected) == 88, "fiscal_expected has no implicit padding");
_Static_assert(sizeof(fiscal_device_check) == 96, "fiscal_device_check has no implicit padding");
_Static_assert(sizeof(fiscal_compare) == 344, "fiscal_compare has no implicit padding");
_Static_assert(offsetof(fiscal_compare, register_kind) == 328, "fiscal_compare has no implicit padding");
_Static_assert(sizeof(fiscal_register_month) == 88, "fiscal_register_month has no implicit padding");
_Static_assert(FISCAL_DEVICES_CAP == BOOKS_DEVICES_MAX, "the catalog's device ids");
_Static_assert(BOOKS_AMOUNTS == 5 && BOOKS_RATES == 4, "five figures and four rates");

extern const ev_module fiscal_module;

const books_fiscal_device_set *fiscal_device(const fiscal_book *book, uint8_t device);
size_t fiscal_devices(const fiscal_book *book, const books_fiscal_device_set **out, size_t cap);
const books_fiscal_device_set *fiscal_device_by_serial(const fiscal_book *book, core_str_t serial, int32_t day);
bool fiscal_active(const fiscal_book *book, uint8_t device, int32_t month_day);
const books_fiscal_report_set *fiscal_report(const fiscal_book *book, const fiscal_key *key);
core_str_t fiscal_device_label(const fiscal_book *book, uint8_t device);
size_t fiscal_reports_held(const fiscal_book *book, const fiscal_key *key, const books_fiscal_report_set **held, size_t cap);
bool fiscal_month_closed(const fiscal_book *book, int32_t day);
bool fiscal_vat_ok(const books_fiscal_report_set *report);
bool fiscal_expected_of(const money_sales_shared_sales *sales, uint8_t register_kind, int32_t month_day,
                        fiscal_expected *out);
bool fiscal_device_check_of(const fiscal_book *book, uint8_t device, int32_t month_day, fiscal_device_check *out);
bool fiscal_compare_of(const fiscal_book *book, const money_sales_shared_sales *sales, const fiscal_month *month,
                       fiscal_compare *out);
int64_t fiscal_register_groups_vat(const fiscal_book *book, const fiscal_month *month);
bool fiscal_register_month_of(const fiscal_book *book, const money_sales_shared_sales *sales,
                              const fiscal_month *month, fiscal_register_month *out);

#endif

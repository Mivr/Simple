#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHECK_MONTHCHECK_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHECK_MONTHCHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    MONTHCHECK_MONTHS = 1200, MONTHCHECK_PENDING_CAP = 32, MONTHCHECK_RAISED_WORDS = 488, MONTHCHECK_ITEMS = 9,
    MONTHCHECK_CLOSE_FROM_DAY = 8, MONTHCHECK_CHANGED_MONTHS = 3, MONTHCHECK_EURO_FROM_DAY = 20485,
    MONTHCHECK_UTC_OFFSET_S = 7200, MONTHCHECK_RAISES_BYTES = 4944, MONTHCHECK_STATE_BYTES = 4944
};

enum {
    MONTHCHECK_BIND_LEDGER_ADDED = 3, MONTHCHECK_BIND_LEDGER_VOIDED = 4, MONTHCHECK_BIND_LEDGER_COUNTED = 5,
    MONTHCHECK_BIND_RECEIPT_SET = 6, MONTHCHECK_BIND_NIGHT_TOTALS_SET = 7, MONTHCHECK_BIND_NIGHT_TOTALS_DROPPED = 8,
    MONTHCHECK_BIND_TAKEN_UP_TO = 9, MONTHCHECK_BIND_COUNT = 7
};

enum {
    MONTHCHECK_TARGET_STATEMENTS = 3, MONTHCHECK_TARGET_INVOICES = 5, MONTHCHECK_TARGET_PAPER = 5,
    MONTHCHECK_TARGET_SHIFTS = 5, MONTHCHECK_TARGET_FISCAL = 8, MONTHCHECK_TARGET_MATCHING = 9,
    MONTHCHECK_TARGET_CASH = 9, MONTHCHECK_TARGET_UNDOCUMENTED = 9, MONTHCHECK_TARGET_CLOSE = 10,
    MONTHCHECK_INVOICES_FOUND_UNTIL = 9
};

enum {
    MONTHCHECK_DONE = 1, MONTHCHECK_WAIVED = 2, MONTHCHECK_OPEN = 3, MONTHCHECK_NOT_YET = 4, MONTHCHECK_UNKNOWN = 5,
    MONTHCHECK_BEFORE_BOOKS = 6
};

enum {
    MONTHCHECK_CODE_NONE = 0, MONTHCHECK_CODE_STATEMENT_GAP = 1, MONTHCHECK_CODE_BALANCE_BREAK = 2,
    MONTHCHECK_CODE_STATEMENT_INCOMPLETE = 3, MONTHCHECK_CODE_STATEMENT_NO_FILE = 4,
    MONTHCHECK_CODE_CLOSED_NOT_ZERO = 5, MONTHCHECK_CODE_REPORT_MISSING = 6, MONTHCHECK_CODE_REPORT_NO_FILE = 7,
    MONTHCHECK_CODE_VAT_NOT_ADDING_UP = 8, MONTHCHECK_CODE_Z_GAP = 9, MONTHCHECK_CODE_PRINTED_DIFFERS = 10,
    MONTHCHECK_CODE_RECEIPTS_DIFFER = 11, MONTHCHECK_CODE_FILES_WAITING = 12, MONTHCHECK_CODE_FIELDS_TO_CHECK = 13,
    MONTHCHECK_CODE_LINES_UNMATCHED = 14, MONTHCHECK_CODE_MATCH_UNBALANCED = 15, MONTHCHECK_CODE_NO_COUNT = 16,
    MONTHCHECK_CODE_CASH_UNMATCHED = 17, MONTHCHECK_CODE_NIGHT_UNSTAFFED = 18, MONTHCHECK_CODE_TIMES_NOT_FIXED = 19,
    MONTHCHECK_CODE_UNSEEN_NIGHTS = 20, MONTHCHECK_CODE_NOT_CONFIRMED = 21, MONTHCHECK_CODE_NO_ACCOUNT = 22,
    MONTHCHECK_CODE_NO_DEVICE = 23, MONTHCHECK_CODE_NO_SHIFT = 24
};

typedef struct monthcheck_pending {
    uint64_t seq;
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    uint16_t kind;
    uint8_t used;
    uint8_t reserved[5];
} monthcheck_pending;

typedef struct monthcheck_raises {
    uint64_t raised[MONTHCHECK_RAISED_WORDS];
    monthcheck_pending pending[MONTHCHECK_PENDING_CAP];
    uint32_t n_ignored;
    uint32_t n_pending_full;
    uint32_t wake_s;
    uint32_t reserved;
} monthcheck_raises;

typedef struct monthcheck_state {
    monthcheck_raises raises;
} monthcheck_state;

typedef struct monthcheck_inputs {
    const bankbook_book *bank;
    const monthend_months *months;
    const recon_matches *recon;
    const fiscal_book *fiscal;
    const money_ledger_shared_ledger *ledger;
    const money_invoices_slice *invoices;
    const money_sales_shared_sales *sales;
    const money_venue_venue *venue;
} monthcheck_inputs;

typedef struct monthcheck_world {
    const monthcheck_raises *raises;
    monthcheck_inputs inputs;
} monthcheck_world;

typedef struct monthcheck_item {
    uint8_t state;
    uint8_t code;
    uint16_t reserved;
    uint32_t subject;
    int32_t day;
    uint32_t count;
    int64_t amount_cents;
    int32_t target_day;
    uint32_t reserved2;
} monthcheck_item;

typedef struct monthcheck_list {
    monthcheck_item items[MONTHCHECK_ITEMS];
    int32_t month_day;
    int32_t close_from_day;
    uint8_t closed;
    uint8_t ready;
    uint8_t changed;
    uint8_t reserved[5];
} monthcheck_list;

_Static_assert(sizeof(monthcheck_pending) == 32, "a pending raise is 32 bytes");
_Static_assert(offsetof(monthcheck_raises, pending) == 3904, "monthcheck_raises has no implicit padding");
_Static_assert(sizeof(monthcheck_raises) == MONTHCHECK_RAISES_BYTES, "the raise book is 4,944 bytes");
_Static_assert(sizeof(monthcheck_state) == MONTHCHECK_STATE_BYTES, "the module state is the raise book");
_Static_assert(sizeof(monthcheck_item) == 32, "a checklist item is 32 bytes");
_Static_assert(sizeof(monthcheck_list) == 304, "the checklist is 9 items of 32 bytes and 16 bytes");
_Static_assert(offsetof(monthcheck_list, month_day) == 288, "monthcheck_list has no implicit padding");
_Static_assert(MONTHCHECK_RAISED_WORDS * 64 >= MONTHCHECK_MONTHS * (16 + 8 + 1 + 1), "every pair has a bit");

extern const ev_module monthcheck_module;
extern const clockwake_probe monthcheck_clock_probe;

bool monthcheck_check(const monthcheck_inputs *inputs, int32_t month_day, int32_t today, monthcheck_list *result);
bool monthcheck_figures(const monthcheck_inputs *inputs, int32_t month_day, books_month_figures *result);
bool monthcheck_month_changed(const monthcheck_inputs *inputs, int32_t month_day);
void monthcheck_subject_month(uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t offset, int32_t month_day);
clockwake_need monthcheck_need(const monthcheck_world *world, int64_t time_us);
clockwake_need monthcheck_need_view(const ev_view *view, int64_t time_us);
int32_t monthcheck_first_month(const monthcheck_inputs *inputs);
int32_t monthcheck_invoice_month(const money_invoices_slice *slice, uint32_t invoice);
int32_t monthcheck_invoice_month_issued(const money_invoices_slice *slice, uint32_t invoice);
bool monthcheck_invoice_counted(const money_invoices_slice *slice, uint32_t invoice, int32_t month);

int32_t monthcheck_month_index(int32_t month_day);
bool monthcheck_raised(const monthcheck_raises *raises, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
bool monthcheck_waiting(const monthcheck_raises *raises, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);

#endif

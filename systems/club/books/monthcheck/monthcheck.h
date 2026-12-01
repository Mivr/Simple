#ifndef MONTHCHECK_H
#define MONTHCHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/books/bankbook/bankbook.h"
#include "systems/club/books/fiscal/fiscal.h"
#include "systems/club/books/monthend/monthend.h"
#include "systems/club/books/recon/recon.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/invoices/invoices/invoices.h"
#include "systems/club/money/ledger/ledger.h"
#include "systems/club/money/sales/sales.h"
#include "systems/club/staff/shifts/shifts.h"

enum {
    MONTHCHECK_TARGET_STATEMENTS = 3,
    MONTHCHECK_TARGET_INVOICES = 5,
    MONTHCHECK_TARGET_PAPER = 5,
    MONTHCHECK_TARGET_SHIFTS = 5,
    MONTHCHECK_TARGET_FISCAL = 8,
    MONTHCHECK_TARGET_MATCHING = 9,
    MONTHCHECK_TARGET_CASH = 9,
    MONTHCHECK_TARGET_UNDOCUMENTED = 9,
    MONTHCHECK_TARGET_CLOSE = 10,
    MONTHCHECK_INVOICES_FOUND_UNTIL = 9,
    MONTHCHECK_CHANGED_MONTHS = 3,
    MONTHCHECK_EURO_FROM_DAY = 20485,
    MONTHCHECK_READ_SLICES = 11,
    MONTHCHECK_RAISE_PER_TICK = 1
};

typedef enum {
    MONTHCHECK_DONE = 1,
    MONTHCHECK_WAIVED = 2,
    MONTHCHECK_OPEN = 3,
    MONTHCHECK_NOT_YET = 4,
    MONTHCHECK_UNKNOWN = 5,
    MONTHCHECK_BEFORE_BOOKS = 6
} monthcheck_state_t;

typedef enum {
    MONTHCHECK_CODE_NONE = 0,
    MONTHCHECK_CODE_STATEMENT_GAP = 1,
    MONTHCHECK_CODE_BALANCE_BREAK = 2,
    MONTHCHECK_CODE_STATEMENT_INCOMPLETE = 3,
    MONTHCHECK_CODE_STATEMENT_NO_FILE = 4,
    MONTHCHECK_CODE_CLOSED_NOT_ZERO = 5,
    MONTHCHECK_CODE_REPORT_MISSING = 6,
    MONTHCHECK_CODE_REPORT_NO_FILE = 7,
    MONTHCHECK_CODE_VAT_NOT_ADDING_UP = 8,
    MONTHCHECK_CODE_Z_GAP = 9,
    MONTHCHECK_CODE_PRINTED_DIFFERS = 10,
    MONTHCHECK_CODE_RECEIPTS_DIFFER = 11,
    MONTHCHECK_CODE_FILES_WAITING = 12,
    MONTHCHECK_CODE_FIELDS_TO_CHECK = 13,
    MONTHCHECK_CODE_LINES_UNMATCHED = 14,
    MONTHCHECK_CODE_MATCH_UNBALANCED = 15,
    MONTHCHECK_CODE_NO_COUNT = 16,
    MONTHCHECK_CODE_CASH_UNMATCHED = 17,
    MONTHCHECK_CODE_NIGHT_UNSTAFFED = 18,
    MONTHCHECK_CODE_TIMES_NOT_FIXED = 19,
    MONTHCHECK_CODE_UNSEEN_NIGHTS = 20,
    MONTHCHECK_CODE_NOT_CONFIRMED = 21,
    MONTHCHECK_CODE_NO_ACCOUNT = 22,
    MONTHCHECK_CODE_NO_DEVICE = 23,
    MONTHCHECK_CODE_NO_SHIFT = 24
} monthcheck_code_t;

typedef struct {
    const monthend_slice_t *monthend;
    const bankbook_slice_t *bankbook;
    const recon_slice_t *recon;
    const fiscal_slice_t *fiscal;
    const ledger_slice_t *ledger;
    const invoices_slice_t *invoices;
    const invoices_texts_t *invoice_texts;
    const sales_slice_t *sales;
    const shifts_slice_t *shifts;
    const cal_slice_t *calendar;
} monthcheck_inputs_t;

typedef struct {
    uint8_t state;
    uint8_t code;
    uint16_t reserved;
    uint32_t subject;
    int32_t day;
    uint32_t count;
    int64_t amount_cents;
    int32_t target_day;
    uint32_t reserved2;
} monthcheck_item_t;

typedef struct {
    monthcheck_item_t items[MONTHEND_ITEMS];
    int32_t month_day;
    int32_t close_from_day;
    uint8_t closed;
    uint8_t ready;
    uint8_t changed;
    uint8_t reserved[5];
} monthcheck_t;

_Static_assert(sizeof(monthcheck_item_t) == 32, "a checklist item is 32 bytes");
_Static_assert(offsetof(monthcheck_item_t, subject) == 4, "monthcheck_item_t has no implicit padding");
_Static_assert(offsetof(monthcheck_item_t, day) == 8, "monthcheck_item_t has no implicit padding");
_Static_assert(offsetof(monthcheck_item_t, count) == 12, "monthcheck_item_t has no implicit padding");
_Static_assert(offsetof(monthcheck_item_t, amount_cents) == 16, "monthcheck_item_t has no implicit padding");
_Static_assert(offsetof(monthcheck_item_t, target_day) == 24, "monthcheck_item_t has no implicit padding");
_Static_assert(offsetof(monthcheck_item_t, reserved2) == 28, "monthcheck_item_t has no implicit padding");
_Static_assert(sizeof(monthcheck_t) == 304, "the checklist is 9 items of 32 bytes and 16 bytes");
_Static_assert(offsetof(monthcheck_t, month_day) == 288, "monthcheck_t has no implicit padding");
_Static_assert(offsetof(monthcheck_t, closed) == 296, "monthcheck_t has no implicit padding");

extern const club_module_t monthcheck_module;

void monthcheck_watch(const void *const *slices, const ev_t *event, rx_emit_t *out);

bool monthcheck_check(const monthcheck_inputs_t *inputs, int32_t month_day, int32_t today, monthcheck_t *out);
bool monthcheck_figures(const monthcheck_inputs_t *inputs, int32_t month_day, monthend_figures_t *out);
int32_t monthcheck_first_month(const monthcheck_inputs_t *inputs);
#endif

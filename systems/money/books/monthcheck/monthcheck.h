#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHECK_MONTHCHECK_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHECK_MONTHCHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    MONTHCHECK_ACCOUNTS_CAP = 16, MONTHCHECK_STATEMENTS_CAP = 1024, MONTHCHECK_LINES_CAP = 16384,
    MONTHCHECK_MONTHS = 1200, MONTHCHECK_MARKS_CAP = 2048, MONTHCHECK_PENDING_CAP = 32,
    MONTHCHECK_RAISED_WORDS = 5288, MONTHCHECK_ITEMS = 9, MONTHCHECK_CLOSE_FROM_DAY = 8,
    MONTHCHECK_CHANGED_MONTHS = 3, MONTHCHECK_EURO_FROM_DAY = 20485, MONTHCHECK_UTC_OFFSET_S = 7200,
    MONTHCHECK_BANK_BYTES = 303312, MONTHCHECK_MONTHS_BYTES = 138376, MONTHCHECK_RAISES_BYTES = 43336,
    MONTHCHECK_STATE_BYTES = 485024
};

enum {
    MONTHCHECK_TARGET_STATEMENTS = 3, MONTHCHECK_TARGET_INVOICES = 5, MONTHCHECK_TARGET_PAPER = 5,
    MONTHCHECK_TARGET_SHIFTS = 5, MONTHCHECK_TARGET_FISCAL = 8, MONTHCHECK_TARGET_MATCHING = 9,
    MONTHCHECK_TARGET_CASH = 9, MONTHCHECK_TARGET_UNDOCUMENTED = 9, MONTHCHECK_TARGET_CLOSE = 10,
    MONTHCHECK_INVOICES_FOUND_UNTIL = 9
};

enum { MONTHCHECK_MONTH_NONE = 0, MONTHCHECK_MONTH_OPEN = 1, MONTHCHECK_MONTH_CLOSED = 2 };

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

typedef struct {
    int32_t opened_day;
    int32_t closed_day;
    uint16_t currency;
    uint8_t reserved[2];
} monthcheck_account;

typedef struct {
    int64_t opening_cents;
    int64_t closing_cents;
    int32_t from_day;
    int32_t to_day;
    uint32_t file;
    uint32_t n_lines;
    uint8_t account;
    uint8_t void_reason;
    uint8_t reserved[6];
} monthcheck_statement;

typedef struct {
    int64_t amount_cents;
    int32_t booked_day;
    uint16_t statement;
    uint8_t account;
    uint8_t void_reason;
} monthcheck_line;

typedef struct {
    monthcheck_account accounts[MONTHCHECK_ACCOUNTS_CAP];
    monthcheck_statement statements[MONTHCHECK_STATEMENTS_CAP];
    monthcheck_line lines[MONTHCHECK_LINES_CAP];
    uint32_t n_accounts;
    uint32_t n_statements;
    uint32_t n_lines;
    uint32_t n_rejected;
} monthcheck_bank;

typedef struct {
    books_month_figures figures;
    int64_t closed_s;
    int64_t reopened_s;
    uint32_t closed_by;
    uint32_t reopened_by;
    uint8_t state;
    uint8_t closes;
    uint8_t reopens;
    uint8_t reserved[5];
} monthcheck_month;

typedef struct {
    int64_t decided_s;
    int32_t month_day;
    uint8_t item;
    uint8_t action;
    uint8_t subject;
    uint8_t report;
} monthcheck_mark;

typedef struct {
    monthcheck_month months[MONTHCHECK_MONTHS];
    monthcheck_mark marks[MONTHCHECK_MARKS_CAP];
    uint32_t n_marks;
    uint32_t n_rejected;
} monthcheck_months;

typedef struct {
    uint64_t seq;
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    uint16_t kind;
    uint8_t used;
    uint8_t reserved[5];
} monthcheck_pending;

typedef struct {
    uint64_t raised[MONTHCHECK_RAISED_WORDS];
    monthcheck_pending pending[MONTHCHECK_PENDING_CAP];
    uint32_t n_ignored;
    uint32_t n_pending_full;
} monthcheck_raises;

typedef struct {
    monthcheck_bank bank;
    monthcheck_months months;
    monthcheck_raises raises;
} monthcheck_state;

typedef struct {
    const monthcheck_bank *bank;
    const monthcheck_months *months;
    const recon_matches *recon;
    const fiscal_book *fiscal;
    const money_ledger_shared_ledger *ledger;
    const money_invoices_slice *invoices;
    const money_sales_shared_sales *sales;
    const money_venue_venue *venue;
} monthcheck_inputs;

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
} monthcheck_item;

typedef struct {
    monthcheck_item items[MONTHCHECK_ITEMS];
    int32_t month_day;
    int32_t close_from_day;
    uint8_t closed;
    uint8_t ready;
    uint8_t changed;
    uint8_t reserved[5];
} monthcheck_list;

_Static_assert(sizeof(monthcheck_account) == 12, "an account is 12 bytes");
_Static_assert(sizeof(monthcheck_statement) == 40, "a statement is 40 bytes");
_Static_assert(sizeof(monthcheck_line) == 16, "a line is 16 bytes");
_Static_assert(offsetof(monthcheck_bank, statements) == 192, "monthcheck_bank has no implicit padding");
_Static_assert(offsetof(monthcheck_bank, lines) == 41152, "monthcheck_bank has no implicit padding");
_Static_assert(sizeof(monthcheck_bank) == MONTHCHECK_BANK_BYTES, "the bank part is 303,312 bytes");
_Static_assert(sizeof(monthcheck_month) == 88, "a month is 88 bytes");
_Static_assert(offsetof(monthcheck_month, state) == 80, "monthcheck_month has no implicit padding");
_Static_assert(sizeof(monthcheck_mark) == 16, "a mark is 16 bytes");
_Static_assert(offsetof(monthcheck_months, marks) == 105600, "monthcheck_months has no implicit padding");
_Static_assert(sizeof(monthcheck_months) == MONTHCHECK_MONTHS_BYTES, "the months part is 138,376 bytes");
_Static_assert(sizeof(monthcheck_pending) == 32, "a pending raise is 32 bytes");
_Static_assert(offsetof(monthcheck_raises, pending) == 42304, "monthcheck_raises has no implicit padding");
_Static_assert(sizeof(monthcheck_raises) == MONTHCHECK_RAISES_BYTES, "the raise book is 43,336 bytes");
_Static_assert(sizeof(monthcheck_state) == MONTHCHECK_STATE_BYTES, "the module state is 485,024 bytes");
_Static_assert(sizeof(monthcheck_item) == 32, "a checklist item is 32 bytes");
_Static_assert(sizeof(monthcheck_list) == 304, "the checklist is 9 items of 32 bytes and 16 bytes");
_Static_assert(offsetof(monthcheck_list, month_day) == 288, "monthcheck_list has no implicit padding");
_Static_assert(MONTHCHECK_ACCOUNTS_CAP == BOOKS_ACCOUNTS_MAX && MONTHCHECK_STATEMENTS_CAP == BOOKS_STATEMENTS_MAX,
               "the account and statement ids of the catalog");
_Static_assert(MONTHCHECK_LINES_CAP == BOOKS_LINES_MAX, "the line ids of the catalog");
_Static_assert(MONTHCHECK_RAISED_WORDS * 64 >= MONTHCHECK_MONTHS * (16 + 8 + 1 + 1 + 256), "every pair has a bit");

extern const ev_module monthcheck_module;

bool monthcheck_check(const monthcheck_inputs *inputs, int32_t month_day, int32_t today, monthcheck_list *result);
bool monthcheck_figures(const monthcheck_inputs *inputs, int32_t month_day, books_month_figures *result);
int32_t monthcheck_first_month(const monthcheck_inputs *inputs);

int32_t monthcheck_month_index(int32_t month_day);
const monthcheck_month *monthcheck_month_of(const monthcheck_months *months, int32_t month_day);
const monthcheck_mark *monthcheck_mark_of(const monthcheck_months *months, const monthcheck_mark *key);
bool monthcheck_raised(const monthcheck_raises *raises, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
bool monthcheck_waiting(const monthcheck_raises *raises, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);

#endif

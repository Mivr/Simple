#ifndef SYSTEMS_MONEY_BOOKS_BANKBOOK_BANKBOOK_H
#define SYSTEMS_MONEY_BOOKS_BANKBOOK_BANKBOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/catalog/books_catalog.h"

enum {
    BANKBOOK_POOL_BYTES = 1048576,
    BANKBOOK_CLOSED_MONTHS = 240,
    BANKBOOK_TEXTS = 3,
    BANKBOOK_KINDS = 15,
    BANKBOOK_IBAN_MIN = 15,
    BANKBOOK_RANGE_DAYS_MAX = 400,
    BANKBOOK_VALUE_DAYS_MAX = 7,
    BANKBOOK_REF_TEXT_MAX = 36,
    BANKBOOK_VALID = 0
};

static const int64_t BANKBOOK_BALANCE_MAX_CENTS = 10000000000;
static const int64_t BANKBOOK_NO_BALANCE = INT64_MIN;

typedef struct bankbook_line {
    books_bankbook_line_set line;
    uint32_t text_at[BANKBOOK_TEXTS];
    uint32_t reserved;
} bankbook_line;

typedef struct bankbook_book {
    books_bankbook_account_set accounts[BOOKS_ACCOUNTS_MAX];
    books_bankbook_statement_set statements[BOOKS_STATEMENTS_MAX];
    bankbook_line lines[BOOKS_LINES_MAX];
    uint8_t pool[BANKBOOK_POOL_BYTES];
    int32_t closed_months[BANKBOOK_CLOSED_MONTHS];
    uint32_t n_accounts;
    uint32_t n_statements;
    uint32_t n_lines;
    uint32_t pool_used;
    uint32_t n_closed;
    uint32_t n_rejected;
    uint32_t n_refused;
    uint32_t reserved;
} bankbook_book;

typedef struct bankbook_state {
    bankbook_book book;
} bankbook_state;

typedef struct bankbook_coverage {
    int32_t needed_from;
    int32_t needed_to;
    uint32_t covered_days;
    int32_t first_gap_day;
    int32_t balance_break_day;
    uint16_t incomplete_statement;
    uint16_t no_file_statement;
    int64_t closing_cents;
    uint8_t clean;
    uint8_t closed_not_zero;
    uint8_t reserved[14];
} bankbook_coverage;

typedef struct bankbook_space {
    uint32_t accounts_used;
    uint32_t accounts_free;
    uint32_t statements_used;
    uint32_t statements_free;
    uint32_t lines_used;
    uint32_t lines_free;
    uint32_t pool_used;
    uint32_t pool_free;
} bankbook_space;

typedef struct bankbook_range {
    uint8_t account;
    int32_t from_day;
    int32_t to_day;
} bankbook_range;

typedef struct bankbook_page {
    size_t skip;
    uint32_t *lines;
    size_t cap;
    size_t matched;
} bankbook_page;

typedef struct bankbook_voiding {
    uint32_t target;
    uint8_t what;
    uint8_t reason;
    uint32_t person;
} bankbook_voiding;

_Static_assert(sizeof(bankbook_line) == 88, "a held line is 88 bytes");
_Static_assert(offsetof(bankbook_line, text_at) == 72, "bankbook_line has no implicit padding");
_Static_assert(offsetof(bankbook_book, statements) == 1152, "bankbook_book has no implicit padding");
_Static_assert(offsetof(bankbook_book, lines) == 66688, "bankbook_book has no implicit padding");
_Static_assert(offsetof(bankbook_book, pool) == 1508480, "bankbook_book has no implicit padding");
_Static_assert(offsetof(bankbook_book, closed_months) == 2557056, "bankbook_book has no implicit padding");
_Static_assert(offsetof(bankbook_book, n_accounts) == 2558016, "bankbook_book has no implicit padding");
_Static_assert(sizeof(bankbook_book) == 2558048, "the bank book selector is 2,558,048 bytes");
_Static_assert(sizeof(bankbook_coverage) == 48, "bankbook_coverage is 48 bytes");
_Static_assert(sizeof(bankbook_space) == 32, "bankbook_space has no implicit padding");

extern const ev_module bankbook_module;

const books_bankbook_account_set *bankbook_account(const bankbook_book *book, uint32_t account);
uint8_t bankbook_account_by_label(const bankbook_book *book, core_str_t label);
bool bankbook_account_label(const bankbook_book *book, uint32_t account, core_str_t *label);
bool bankbook_active(const bankbook_book *book, const bankbook_range *range);
const books_bankbook_statement_set *bankbook_statement(const bankbook_book *book, uint32_t statement);
size_t bankbook_statements_of(const bankbook_book *book, const bankbook_range *range, uint16_t *out, size_t cap);
bool bankbook_statement_done(const bankbook_book *book, uint32_t statement, uint32_t *lines, int64_t *sum);
bool bankbook_coverage_of(const bankbook_book *book, uint8_t account, int32_t month_day, bankbook_coverage *report);
const books_bankbook_line_set *bankbook_line_of(const bankbook_book *book, uint32_t line);
bool bankbook_line_euro(const bankbook_book *book, uint32_t line, int64_t *euro);
uint32_t bankbook_line_by_ref(const bankbook_book *book, uint8_t account, const uint8_t *bank_ref, bool aggregate);
size_t bankbook_lines_between(const bankbook_book *book, const bankbook_range *range, bankbook_page *page);
core_str_t bankbook_text(const bankbook_book *book, uint32_t line, uint8_t field);
bool bankbook_space_of(const bankbook_book *book, bankbook_space *report);
bool bankbook_month_closed(const bankbook_book *book, int32_t day);
int32_t bankbook_first_closed_month(const bankbook_book *book, int32_t from_day, int32_t to_day);
uint8_t bankbook_void_problem(const bankbook_book *book, const bankbook_voiding *voiding);
int32_t bankbook_void_day(const bankbook_book *book, const bankbook_voiding *voiding);

core_str_t bankbook_kind_name(uint8_t kind);
bool bankbook_kind_from_name(core_str_t name, uint8_t *kind);
bool bankbook_ref_from_text(core_str_t text, uint8_t *out);
size_t bankbook_ref_to_text(const uint8_t *ref, char *out, size_t cap);

#endif

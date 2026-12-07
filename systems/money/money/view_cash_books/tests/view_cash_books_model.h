#ifndef SYSTEMS_MONEY_MONEY_VIEW_CASH_BOOKS_TESTS_VIEW_CASH_BOOKS_MODEL_H
#define SYSTEMS_MONEY_MONEY_VIEW_CASH_BOOKS_TESTS_VIEW_CASH_BOOKS_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum { MODEL_TEXT_BYTES = 40000, MODEL_LINES_CAP = 7000 };

typedef struct model_picked {
    uint32_t slots[MODEL_LINES_CAP];
    uint32_t matched;
} model_picked;

typedef struct model_state {
    const money_ledger_shared_ledger *ledger;
    const money_sales_shared_sales *sales;
} model_state;

extern model_picked model_chosen;
void model_pick(const model_state *state, const money_answered_cash_books *answered, bool lists_entries);
bool model_valid_read(const money_answered_cash_books *answered);
void model_check_read(const model_state *state, const money_answered_cash_books *answered, core_str_t text);
void model_check_list(const model_state *state, const money_answered_cash_books *answered, core_str_t text);
void model_check_counts(const model_state *state, const money_answered_cash_books *answered, core_str_t text);
void model_check_balance(const model_state *state, const money_answered_cash_books *answered, core_str_t text);
void model_check_summary(const model_state *state, const money_answered_cash_books *answered, core_str_t text);

uint32_t model_entries(const money_ledger_shared_ledger *ledger);
uint32_t model_lines(const money_ledger_shared_ledger *ledger);
int32_t model_line_night(const money_ledger_shared_ledger *ledger, uint16_t line);
int64_t view_cash_books_model_signed(const money_ledger_shared_record *record);
int64_t model_balance_after(const money_ledger_shared_ledger *ledger, int64_t night);
int64_t model_balance_before(const money_ledger_shared_ledger *ledger, uint32_t slot);
void view_cash_books_model_require(bool holds);
size_t model_put(char *out, size_t used, const char *format, ...);
size_t view_cash_books_model_date(char *out, size_t used, int64_t night);
size_t model_cents(char *out, size_t used, int64_t cents);

#endif

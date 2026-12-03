#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argday/argday.h"
#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

static const char *const ask_cash_list_names[] = {"from_date", "to_date", "kind", "category", "direction", "offset"};
static const char *const ask_cash_balance_names[] = {"date"};
static const char *const ask_cash_range_names[] = {"from_date", "to_date", "offset"};

static const args_field ask_cash_list_offset = {.name = "offset", .missing = NULL,
                                                .wrong = "offset: give a whole number from 0 to 6656.", .bad = NULL,
                                                .low = 0, .high = MONEY_LEDGER_OFFSET_MAX};

static const args_field ask_cash_summary_offset = {.name = "offset", .missing = NULL,
                                                   .wrong = "offset: give a whole number from 0 to 366.", .bad = NULL,
                                                   .low = 0, .high = ASK_CASH_SUMMARY_OFFSET_MAX};

static const args_field ask_cash_counts_offset = {.name = "offset", .missing = NULL,
                                                  .wrong = "offset: give a whole number from 0 to 512.", .bad = NULL,
                                                  .low = 0, .high = ASK_CASH_COUNTS_OFFSET_MAX};

static const args_field ask_cash_balance_date = {
    .name = "date", .missing = NULL, .wrong = "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.",
    .bad = NULL, .low = 0, .high = 0};

static void ask_cash_close(const ask_cash_run *run, money_answered_cash_books *answered) {
    if (args_failing(run->reader)) {
        ask_cash_refuse(run);
        return;
    }
    ask_cash_read(run, answered);
}

void ask_cash_list(ask_cash_run *run) {
    money_answered_cash_books answered = {.outcome = MONEY_BOOKS_READ};
    (void)ask_cash_keys(run, ask_cash_list_names, 6);
    ask_cash_range(run, ASK_CASH_LIST_SPAN, &answered);
    (void)ask_cash_kind(run, &answered.kind);
    (void)ask_cash_category(run, &answered.category);
    (void)ask_cash_direction(run, &answered.direction);
    ask_cash_offset(run, &ask_cash_list_offset, &answered.offset);
    ask_cash_close(run, &answered);
}

void ask_cash_balance(ask_cash_run *run) {
    money_answered_cash_books answered = {.outcome = MONEY_BOOKS_READ};
    (void)ask_cash_keys(run, ask_cash_balance_names, 1);
    if (argday_day_2000(run->reader, &ask_cash_balance_date, &answered.night) == ARGS_GIVEN) answered.night_given = 1;
    ask_cash_close(run, &answered);
}

void ask_cash_summary(ask_cash_run *run) {
    money_answered_cash_books answered = {.outcome = MONEY_BOOKS_READ};
    (void)ask_cash_keys(run, ask_cash_range_names, 3);
    ask_cash_range_required(run, &answered);
    ask_cash_offset(run, &ask_cash_summary_offset, &answered.offset);
    ask_cash_close(run, &answered);
}

void ask_cash_counts(ask_cash_run *run) {
    money_answered_cash_books answered = {.outcome = MONEY_BOOKS_READ};
    (void)ask_cash_keys(run, ask_cash_range_names, 3);
    ask_cash_range(run, ASK_CASH_COUNTS_SPAN, &answered);
    ask_cash_offset(run, &ask_cash_counts_offset, &answered.offset);
    ask_cash_close(run, &answered);
}

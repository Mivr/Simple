#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argpick/argpick.h"
#include "systems/money/books/ask_lines/src/ask_lines_glue.h"

static const char *const ask_lines_source_words[] = {"bank", "cash"};
static const char *const ask_lines_status_words[] = {"unmatched", "matched", "all"};
static const args_keys ask_lines_sources = {.names = ask_lines_source_words, .count = 2};
static const args_keys ask_lines_statuses = {.names = ask_lines_status_words, .count = 3};

static void ask_lines_choose(args_reader *reader, const args_field *field, const args_keys *words, uint8_t *chosen) {
    argpick_choice choice = {.words = words};
    if (argpick_exact_word(reader, field, &choice) == ARGS_GIVEN) *chosen = (uint8_t)(choice.choice + 1u);
}

static void ask_lines_offset(args_reader *reader, uint32_t *offset) {
    args_field field = {.name = "offset", .wrong = "offset: give a whole number from 0 to 16384.", .low = 0,
                        .high = BOOKS_OFFSET_MAX};
    uint64_t given = 0;
    if (args_u64(reader, &field, &given) == ARGS_GIVEN) *offset = (uint32_t)given;
}

static void ask_lines_range_given(const ask_lines_run *run, ask_lines_range *range) {
    args_field source = {.name = "source", .wrong = "source: give bank or cash."};
    args_field status = {.name = "status", .wrong = "status: give unmatched, matched or all."};
    range->month_given = (uint8_t)(ask_lines_month(run->reader, &range->month) == ARGS_GIVEN ? 1u : 0u);
    (void)ask_lines_day(run->reader, "", "from_date", &range->from_day);
    (void)ask_lines_day(run->reader, "", "to_date", &range->to_day);
    (void)ask_lines_account(run, &range->account);
    ask_lines_choose(run->reader, &source, &ask_lines_sources, &range->source);
    ask_lines_choose(run->reader, &status, &ask_lines_statuses, &range->status);
    ask_lines_offset(run->reader, &range->offset);
}

static void ask_lines_combine_pair(args_reader *reader, bool has_from, bool has_to) {
    if (has_from && !has_to) args_fail(reader, "to_date: required with from_date.");
    if (has_to && !has_from) args_fail(reader, "from_date: required with to_date.");
}

static void ask_lines_combine_days(args_reader *reader, const ask_lines_range *range, bool has_from, bool has_to) {
    if (range->month_given != 0u && (has_from || has_to)) {
        args_fail(reader, "month: give either month or from_date and to_date.");
    }
    ask_lines_combine_pair(reader, has_from, has_to);
    if (!has_from || !has_to) return;
    if (range->to_day < range->from_day) args_fail(reader, "to_date: must not be before from_date.");
    if (range->to_day - range->from_day >= ASK_LINES_RANGE_DAYS) {
        args_fail(reader, "to_date: give at most 62 days from from_date.");
    }
}

static void ask_lines_combine(args_reader *reader, const ask_lines_range *range) {
    bool has_from = args_value(reader, "from_date") != NULL;
    bool has_to = args_value(reader, "to_date") != NULL;
    if (args_failing(reader)) return;
    ask_lines_combine_days(reader, range, has_from, has_to);
    if (range->account != 0u && range->source == BOOKS_FROM_CASH) args_fail(reader, "account: not with source cash.");
}

void ask_lines_read_range(const ask_lines_run *run, ask_lines_range *range) {
    *range = (ask_lines_range){.source = BOOKS_FROM_BANK, .status = BOOKS_STATUS_UNMATCHED};
    ask_lines_range_given(run, range);
    ask_lines_combine(run->reader, range);
    if (args_failing(run->reader) || range->from_day != 0 || range->to_day != 0) return;
    if (range->month_given == 0u) range->month = ask_lines_last_month(run->today);
    range->from_day = range->month;
    range->to_day = eutime_month_next(range->month) - 1;
}

void ask_lines_lines(const ask_lines_run *run) {
    static const char *const names[] = {"month", "from_date", "to_date", "account", "source", "status", "offset"};
    ask_lines_range range;
    books_answered answered = {.outcome = BOOKS_OUTCOME_READ};
    ask_lines_known(run, names, sizeof names / sizeof names[0]);
    ask_lines_read_range(run, &range);
    if (ask_lines_refused(run)) return;
    answered.month_day = range.month;
    answered.from_day = range.from_day;
    answered.to_day = range.to_day;
    answered.offset = range.offset;
    answered.account = range.account;
    answered.source = range.source;
    answered.status = range.status;
    answered.month_given = range.month_given;
    ask_lines_answer(run, &answered, (core_str_t){NULL, 0});
}

void ask_lines_accounts(const ask_lines_run *run) {
    static const char *const names[] = {"month"};
    books_answered answered = {.outcome = BOOKS_OUTCOME_READ};
    int32_t month = 0;
    ask_lines_known(run, names, 1);
    answered.month_given = (uint8_t)(ask_lines_month(run->reader, &month) == ARGS_GIVEN ? 1u : 0u);
    if (ask_lines_refused(run)) return;
    answered.month_day = answered.month_given != 0u ? month : ask_lines_this_month(run->today);
    ask_lines_answer(run, &answered, (core_str_t){NULL, 0});
}

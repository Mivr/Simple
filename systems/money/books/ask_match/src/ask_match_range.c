#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argday/argday.h"
#include "systems/money/books/ask_match/src/ask_match_glue.h"

enum { ASK_MATCH_SUGGEST_KEYS = 4, ASK_MATCH_APPLY_KEYS = 2, ASK_MATCH_SOURCES = 2 };

static const char ask_match_account_text[] = "account: give an account label or id from accounts.";
static const char ask_match_source_text[] = "source: give bank or cash.";

static const char *const ask_match_suggest_names[ASK_MATCH_SUGGEST_KEYS] = {"month", "account", "source", "offset"};
static const char *const ask_match_apply_names[ASK_MATCH_APPLY_KEYS] = {"month", "account"};
static const char *const ask_match_source_words[ASK_MATCH_SOURCES] = {"bank", "cash"};

static const args_keys ask_match_sources = {.names = ask_match_source_words, .count = ASK_MATCH_SOURCES};

static const args_field ask_match_month_field = {.name = "month", .wrong = "month: give a month as YYYY-MM."};
static const args_field ask_match_month_required = {.name = "month", .missing = "month: required.",
                                                    .wrong = "month: give a month as YYYY-MM."};
static const args_field ask_match_account_field = {.name = "account", .wrong = ask_match_account_text,
                                                   .low = 1, .high = BOOKS_ACCOUNTS_MAX};
static const args_field ask_match_source_field = {.name = "source", .wrong = ask_match_source_text};
static const args_field ask_match_offset_field = {.name = "offset",
                                                  .wrong = "offset: give a whole number from 0 to 16384.",
                                                  .low = 0, .high = BOOKS_OFFSET_MAX};

bool ask_match_keys(const ask_match_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                      .after = "."};
    return args_known(run->reader, &keys);
}

void ask_match_fail_number(const ask_match_run *run, const char *before, uint64_t number, const char *after) {
    if (args_failing(run->reader)) return;
    args_fail(run->reader, before);
    core_buf_put_u64(run->reader->text, number);
    core_buf_put_str(run->reader->text, core_str_from_cstr(after));
}

void ask_match_account(const ask_match_run *run, uint8_t *account) {
    args_ref given;
    memset(&given, 0, sizeof given);
    if (argpick_account(run->reader, &ask_match_account_field, &given) != ARGS_GIVEN) return;
    if (given.by_name != 0u) {
        *account = bankbook_account_by_label(run->reads->book, given.name);
    } else if (bankbook_account(run->reads->book, (uint32_t)given.number) != NULL) {
        *account = (uint8_t)given.number;
    }
    if (*account == 0u) args_fail(run->reader, ask_match_account_text);
}

static void ask_match_source(const ask_match_run *run, uint8_t *source) {
    argpick_choice choice = {.words = &ask_match_sources};
    if (argpick_exact_word(run->reader, &ask_match_source_field, &choice) != ARGS_GIVEN) return;
    *source = choice.choice == 0u ? BOOKS_FROM_BANK : BOOKS_FROM_CASH;
}

static void ask_match_offset(const ask_match_run *run, uint32_t *offset) {
    uint64_t number = 0;
    if (args_u64(run->reader, &ask_match_offset_field, &number) == ARGS_GIVEN) *offset = (uint32_t)number;
}

static int32_t ask_match_previous_month(int32_t today) {
    int32_t month = 0;
    if (today < BOOKS_DAY_MIN || today > BOOKS_DAY_MAX) return 0;
    month = eutime_month_first(eutime_month_first(today) - 1);
    return month >= BOOKS_DAY_MIN && month <= BOOKS_DAY_MAX ? month : 0;
}

static void ask_match_suggest_range(const ask_match_run *run, books_suggest *request, int32_t month) {
    int32_t first = month;
    if (args_failing(run->reader)) return;
    if (request->account != 0u && request->source == BOOKS_FROM_CASH) {
        args_fail(run->reader, "account: not with source cash.");
        return;
    }
    if (first == 0) first = ask_match_previous_month(run->today);
    if (first == 0) {
        args_fail(run->reader, "month: required.");
        return;
    }
    request->from_day = first;
    request->to_day = eutime_month_next(first) - 1;
}

void ask_match_suggest(const ask_match_run *run) {
    books_suggest request;
    int32_t month = 0;
    memset(&request, 0, sizeof request);
    request.call = *run->call;
    request.source = BOOKS_FROM_BANK;
    request.month_given = 1;
    if (ask_match_keys(run, ask_match_suggest_names, ASK_MATCH_SUGGEST_KEYS)) {
        (void)argday_month(run->reader, &ask_match_month_field, &month);
        ask_match_account(run, &request.account);
        ask_match_source(run, &request.source);
        ask_match_offset(run, &request.offset);
        ask_match_suggest_range(run, &request, month);
    }
    if (ask_match_settled(run)) return;
    (void)ask_match_emit_books_suggest(run->out, &request);
}

void ask_match_apply(const ask_match_run *run) {
    books_apply_suggestions request;
    memset(&request, 0, sizeof request);
    request.call = *run->call;
    if (ask_match_keys(run, ask_match_apply_names, ASK_MATCH_APPLY_KEYS)) {
        (void)argday_month(run->reader, &ask_match_month_required, &request.month_day);
        ask_match_account(run, &request.account);
    }
    if (ask_match_settled(run)) return;
    (void)ask_match_emit_books_apply_suggestions(run->out, &request);
}

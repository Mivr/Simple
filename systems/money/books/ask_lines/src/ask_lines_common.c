#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argpick/argpick.h"
#include "systems/money/books/ask_lines/src/ask_lines_glue.h"

static const char ask_lines_day_rest[] = ": give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";
static const char ask_lines_balance_rest[] = ": give an amount with at most two decimals, at most 100000000 in size.";

enum { ASK_LINES_JOINED_PARTS = 3 };

static void ask_lines_join(char *room, size_t room_bytes, const char *const *parts) {
    core_buf_t text;
    (void)core_buf_init(&text, room, room_bytes);
    for (size_t part = 0; part < ASK_LINES_JOINED_PARTS; part++) core_buf_put_str(&text, core_str_from_cstr(parts[part]));
    (void)core_buf_cstr(&text);
}

void ask_lines_name(ask_lines_naming *naming, const char *prefix, const char *name, const char *rest) {
    const char *const parts[ASK_LINES_JOINED_PARTS] = {prefix, name, rest};
    ask_lines_join(naming->wrong, sizeof naming->wrong, parts);
    naming->field = (args_field){.name = name, .wrong = naming->wrong};
}

void ask_lines_need(ask_lines_naming *naming, const char *prefix, const char *name) {
    const char *const parts[ASK_LINES_JOINED_PARTS] = {prefix, name, ": required."};
    ask_lines_join(naming->missing, sizeof naming->missing, parts);
    naming->field.missing = naming->missing;
}

void ask_lines_fail_number(args_reader *reader, const char *before, uint64_t number, const char *after) {
    if (args_failing(reader)) return;
    args_fail(reader, before);
    core_buf_put_u64(reader->text, number);
    core_buf_put_str(reader->text, core_str_from_cstr(after));
}

void ask_lines_put_label(core_buf_t *text, const bankbook_book *book, uint32_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    if (held != NULL) {
        core_buf_put(text, held->label, held->label_len < BOOKS_LABEL_MAX ? held->label_len : BOOKS_LABEL_MAX);
        return;
    }
    core_buf_put_str(text, core_str_from_cstr("account "));
    core_buf_put_u64(text, account);
}

static bool ask_lines_account_held(const bankbook_book *book, const args_ref *given, uint8_t *account) {
    uint8_t found = 0;
    if (given->by_name != 0u) found = bankbook_account_by_label(book, given->name);
    if (given->by_name == 0u && bankbook_account(book, (uint32_t)given->number) != NULL) found = (uint8_t)given->number;
    *account = found;
    return found != 0u;
}

args_rc ask_lines_account(const ask_lines_run *run, uint8_t *account) {
    static const char text[] = "account: give an account label or id from accounts.";
    args_field field = {.name = "account", .wrong = text, .low = 1, .high = BOOKS_ACCOUNTS_MAX};
    args_ref given = {0};
    args_rc got = argpick_account(run->reader, &field, &given);
    if (got != ARGS_GIVEN) return got;
    if (ask_lines_account_held(run->books->book, &given, account)) return ARGS_GIVEN;
    args_fail(run->reader, text);
    return ARGS_FAILED;
}

args_rc ask_lines_statement(const ask_lines_run *run, uint16_t *statement) {
    args_field field = {.name = "statement_id", .wrong = "statement_id: give a whole number from 1 to 1024.", .low = 1,
                        .high = BOOKS_STATEMENTS_MAX};
    uint64_t given = 0;
    args_rc got = args_u64(run->reader, &field, &given);
    if (got != ARGS_GIVEN) return got;
    *statement = (uint16_t)given;
    if (bankbook_statement(run->books->book, (uint32_t)given) != NULL) return ARGS_GIVEN;
    ask_lines_fail_number(run->reader, "statement_id: no statement ", given, ".");
    return ARGS_FAILED;
}

args_rc ask_lines_file(const ask_lines_run *run, const char *name, uint32_t *file) {
    const char *const parts[ASK_LINES_JOINED_PARTS] = {"", name, ": no file "};
    ask_lines_naming naming;
    uint64_t given = 0;
    args_rc got = ARGS_FAILED;
    ask_lines_name(&naming, "", name, ": give a whole number from 1 to 8192.");
    naming.field.low = 1;
    naming.field.high = BOOKS_FILES_MAX;
    got = args_u64(run->reader, &naming.field, &given);
    if (got != ARGS_GIVEN) return got;
    *file = (uint32_t)given;
    if (money_invoices_exists(run->books->invoices, (uint32_t)given)) return ARGS_GIVEN;
    ask_lines_join(naming.missing, sizeof naming.missing, parts);
    ask_lines_fail_number(run->reader, naming.missing, given, ".");
    return ARGS_FAILED;
}

args_rc ask_lines_day(args_reader *reader, const char *prefix, const char *name, int32_t *day) {
    ask_lines_naming naming;
    ask_lines_name(&naming, prefix, name, ask_lines_day_rest);
    return argday_day_2000(reader, &naming.field, day);
}

args_rc ask_lines_balance(args_reader *reader, const char *prefix, const char *name, int64_t *cents) {
    ask_lines_naming naming;
    ask_lines_name(&naming, prefix, name, ask_lines_balance_rest);
    naming.field.low = -ASK_LINES_BALANCE_MAX_CENTS;
    naming.field.high = ASK_LINES_BALANCE_MAX_CENTS;
    return argnum_cents_9(reader, &naming.field, cents);
}

args_rc ask_lines_month(args_reader *reader, int32_t *month) {
    args_field field = {.name = "month", .wrong = "month: give a month as YYYY-MM."};
    return argday_month(reader, &field, month);
}

static int32_t ask_lines_kept_day(int32_t day) {
    if (day < BOOKS_DAY_MIN) return BOOKS_DAY_MIN;
    return day > BOOKS_DAY_MAX ? BOOKS_DAY_MAX : day;
}

int32_t ask_lines_this_month(int32_t today) {
    return eutime_month_first(ask_lines_kept_day(today));
}

int32_t ask_lines_last_month(int32_t today) {
    int32_t month = eutime_month_first(ask_lines_this_month(today) - 1);
    return month >= BOOKS_DAY_MIN ? month : BOOKS_DAY_MIN;
}

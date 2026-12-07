#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_lines/src/view_lines_glue.h"

enum { KIND_WORDS = 5, PERCENT = 100, SPACE_PARTS = 4 };

static const char *const view_lines_kind_words[KIND_WORDS] = {"", "bank", "payment institution", "acquirer wallet",
                                                              "other"};
static const words_noun view_lines_line_noun = {"line", "lines"};

typedef struct view_lines_space_part {
    const char *part;
    uint32_t used;
    uint32_t free;
} view_lines_space_part;

static void view_lines_put_kind(rows *builder, uint8_t kind) {
    if (kind != 0u && kind < KIND_WORDS) {
        rows_literal(builder, view_lines_kind_words[kind]);
        return;
    }
    rows_literal(builder, "kind ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, kind);
}

static const books_bankbook_statement_set *view_lines_last_statement(const bankbook_book *book, uint8_t account) {
    const books_bankbook_statement_set *last = NULL;
    for (uint32_t statement = 1; statement <= BOOKS_STATEMENTS_MAX; statement++) {
        const books_bankbook_statement_set *held = bankbook_statement(book, statement);
        if (held == NULL) break;
        if (held->account != account || held->void_reason != 0u) continue;
        if (last == NULL || held->to_day >= last->to_day) last = held;
    }
    return last;
}

static void view_lines_put_last_balance(rows *builder, const bankbook_book *book, const books_bankbook_account_set *held) {
    const books_bankbook_statement_set *last = view_lines_last_statement(book, held->account);
    if (last == NULL) {
        rows_literal(builder, "no statement yet");
        return;
    }
    rows_literal(builder, "last balance ");
    words_put_money(builder, VIEW_LINES_KEY_AMOUNT, last->closing_cents, held->currency);
    rows_literal(builder, " on ");
    words_put_date(builder, VIEW_LINES_KEY_DATE, last->to_day);
}

static void view_lines_put_days(rows *builder, const books_bankbook_account_set *held) {
    rows_literal(builder, " | opened ");
    words_put_date(builder, VIEW_LINES_KEY_DATE, held->opened_day);
    if (held->closed_day == 0) return;
    rows_literal(builder, " | closed ");
    words_put_date(builder, VIEW_LINES_KEY_DATE, held->closed_day);
}

static void view_lines_put_iban(rows *builder, const books_bankbook_account_set *held) {
    if (held->iban_len == 0u) return;
    rows_literal(builder, " | IBAN ");
    rows_text(builder, VIEW_LINES_KEY_IBAN, (core_str_t){held->iban, held->iban_len < BOOKS_IBAN_MAX ? held->iban_len : BOOKS_IBAN_MAX});
}

void view_lines_put_account_line(rows *builder, const bankbook_book *book, uint32_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    if (held == NULL) return;
    rows_begin(builder, VIEW_LINES_SHAPE_LINE);
    rows_literal(builder, "Account ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, held->account);
    rows_literal(builder, " ");
    rows_text(builder, VIEW_LINES_KEY_LABEL, view_lines_label_of(held));
    rows_literal(builder, " | ");
    view_lines_put_kind(builder, held->kind);
    rows_literal(builder, " | ");
    words_put_code(builder, VIEW_LINES_KEY_TEXT, held->currency);
    view_lines_put_iban(builder, held);
    view_lines_put_days(builder, held);
    rows_literal(builder, " | ");
    view_lines_put_last_balance(builder, book, held);
    rows_literal(builder, "\n");
}

static void view_lines_put_incomplete(rows *builder, const bankbook_book *book, uint32_t statement, uint16_t currency) {
    const books_bankbook_statement_set *held = bankbook_statement(book, statement);
    uint32_t lines = 0;
    int64_t sum = 0;
    if (held == NULL || bankbook_statement_done(book, statement, &lines, &sum)) {
        rows_literal(builder, "covered");
        return;
    }
    rows_literal(builder, "statement ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, statement);
    rows_literal(builder, " incomplete (");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, lines);
    rows_literal(builder, " of ");
    words_put_count(builder, VIEW_LINES_KEY_NUMBER, held->n_lines, &view_lines_line_noun);
    rows_literal(builder, ", ");
    rows_cents(builder, VIEW_LINES_KEY_AMOUNT, sum);
    rows_literal(builder, " of ");
    words_put_sum(builder, VIEW_LINES_KEY_AMOUNT, view_lines_sub(held->closing_cents, held->opening_cents), currency);
    rows_literal(builder, ")");
}

static void view_lines_put_numbered(rows *builder, uint32_t statement) {
    rows_literal(builder, "statement ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, statement);
    rows_literal(builder, " has no file");
}

static void view_lines_put_closed(rows *builder, const bankbook_coverage *cover, uint16_t currency) {
    if (cover->closed_not_zero == 0u) {
        rows_literal(builder, "covered");
        return;
    }
    rows_literal(builder, "closed with ");
    words_put_money(builder, VIEW_LINES_KEY_AMOUNT, cover->closing_cents, currency);
    rows_literal(builder, ", not 0.00");
}

static void view_lines_put_unfinished(rows *builder, const bankbook_book *book, const bankbook_coverage *cover,
                                      uint16_t currency) {
    if (cover->incomplete_statement != 0u) {
        view_lines_put_incomplete(builder, book, cover->incomplete_statement, currency);
    } else if (cover->no_file_statement != 0u) {
        view_lines_put_numbered(builder, cover->no_file_statement);
    } else {
        view_lines_put_closed(builder, cover, currency);
    }
}

static void view_lines_put_state(rows *builder, const bankbook_book *book, const books_bankbook_account_set *held,
                                 int32_t month) {
    bankbook_coverage cover;
    if (!bankbook_coverage_of(book, held->account, month, &cover)) {
        rows_literal(builder, "not active");
    } else if (cover.first_gap_day != 0) {
        rows_literal(builder, "no statement from ");
        words_put_date(builder, VIEW_LINES_KEY_DATE, cover.first_gap_day);
    } else if (cover.balance_break_day != 0) {
        rows_literal(builder, "balance does not chain at ");
        words_put_date(builder, VIEW_LINES_KEY_DATE, cover.balance_break_day);
    } else {
        view_lines_put_unfinished(builder, book, &cover, held->currency);
    }
}

typedef struct view_lines_months {
    int32_t list[VIEW_LINES_MONTHS_SHOWN];
    size_t count;
} view_lines_months;

static void view_lines_put_months(rows *builder, const bankbook_book *book, uint32_t account, const view_lines_months *months) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    if (held == NULL) return;
    for (size_t place = 0; place < months->count; place++) {
        rows_begin(builder, VIEW_LINES_SHAPE_LINE);
        rows_literal(builder, "  ");
        words_put_month(builder, VIEW_LINES_KEY_DATE, months->list[place]);
        rows_literal(builder, ": ");
        view_lines_put_state(builder, book, held, months->list[place]);
        rows_literal(builder, "\n");
    }
}

static void view_lines_put_warning(rows *builder, const view_lines_space_part *part) {
    uint64_t cap = (uint64_t)part->used + part->free;
    uint64_t percent = cap == 0u ? 0u : (uint64_t)part->used * PERCENT / cap;
    if (percent < VIEW_LINES_NEARLY_FULL_PERCENT) return;
    rows_begin(builder, VIEW_LINES_SHAPE_LINE);
    rows_literal(builder, "Warning: the ");
    rows_literal(builder, part->part);
    rows_literal(builder, " of the bank books are ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, percent);
    rows_literal(builder, " % full (");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, part->used);
    rows_literal(builder, " of ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, cap);
    rows_literal(builder, ").\n");
}

static void view_lines_put_warnings(rows *builder, const bankbook_book *book) {
    bankbook_space space;
    view_lines_space_part parts[SPACE_PARTS];
    if (!bankbook_space_of(book, &space)) return;
    parts[0] = (view_lines_space_part){"accounts", space.accounts_used, space.accounts_free};
    parts[1] = (view_lines_space_part){"statements", space.statements_used, space.statements_free};
    parts[2] = (view_lines_space_part){"lines", space.lines_used, space.lines_free};
    parts[3] = (view_lines_space_part){"text store", space.pool_used, space.pool_free};
    for (size_t place = 0; place < SPACE_PARTS; place++) view_lines_put_warning(builder, &parts[place]);
}

static view_lines_months view_lines_months_of(const books_answered *answered) {
    view_lines_months months = {.count = 1};
    if (answered->month_given != 0u) {
        months.list[0] = answered->month_day;
        return months;
    }
    months.count = VIEW_LINES_MONTHS_SHOWN;
    months.list[VIEW_LINES_MONTHS_SHOWN - 1] = eutime_month_first(answered->month_day);
    for (size_t place = VIEW_LINES_MONTHS_SHOWN - 1; place > 0; place--) {
        months.list[place - 1u] = eutime_month_first(months.list[place] - 1);
    }
    return months;
}

void view_lines_fill_accounts(rows *builder, const void *subject) {
    const view_lines_subject *held = subject;
    const bankbook_book *book = held->reads.book;
    view_lines_months months = view_lines_months_of(held->answered);
    uint32_t accounts = book->n_accounts < BOOKS_ACCOUNTS_MAX ? book->n_accounts : BOOKS_ACCOUNTS_MAX;
    rows_begin(builder, VIEW_LINES_SHAPE_HEAD);
    rows_literal(builder, "Accounts: ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, accounts);
    rows_literal(builder, ".\n");
    if (accounts == 0u) return;
    for (uint32_t account = 1; account <= accounts; account++) {
        view_lines_put_account_line(builder, book, account);
        view_lines_put_months(builder, book, account, &months);
    }
    view_lines_put_warnings(builder, book);
}

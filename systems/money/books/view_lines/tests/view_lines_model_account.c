#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_lines/tests/view_lines_model.h"

enum { KINDS = 5, PARTS = 4, PERCENT_WARN = 90 };

static const char *const kind_words[KINDS] = {"", "bank", "payment institution", "acquirer wallet", "other"};

core_str_t view_lines_model_label(const bankbook_book *book, uint32_t account) {
    core_str_t none = {NULL, 0};
    if (account == 0u || account > book->n_accounts || account > BOOKS_ACCOUNTS_MAX) return none;
    return (core_str_t){book->accounts[account - 1u].label,
                        book->accounts[account - 1u].label_len < BOOKS_LABEL_MAX ? book->accounts[account - 1u].label_len : BOOKS_LABEL_MAX};
}

uint16_t model_currency(const bankbook_book *book, uint32_t account) {
    if (account == 0u || account > book->n_accounts || account > BOOKS_ACCOUNTS_MAX) return 978;
    return book->accounts[account - 1u].currency;
}

void model_account_label(const bankbook_book *book, uint32_t account) {
    core_str_t label = view_lines_model_label(book, account);
    if (account != 0u && account <= book->n_accounts && account <= BOOKS_ACCOUNTS_MAX) {
        view_lines_model_put_bytes(label.ptr, label.len);
        return;
    }
    view_lines_model_put("account ");
    view_lines_model_u64(account);
}

static const books_bankbook_statement_set *last_statement(const bankbook_book *book, uint8_t account) {
    const books_bankbook_statement_set *best = NULL;
    uint32_t count = book->n_statements < BOOKS_STATEMENTS_MAX ? book->n_statements : BOOKS_STATEMENTS_MAX;
    for (uint32_t place = 0; place < count; place++) {
        const books_bankbook_statement_set *held = &book->statements[place];
        if (held->account != account || held->void_reason != 0u) continue;
        if (best == NULL || held->to_day >= best->to_day) best = held;
    }
    return best;
}

static void kind_text(uint8_t kind) {
    if (kind >= 1u && kind < KINDS) {
        view_lines_model_put(kind_words[kind]);
        return;
    }
    view_lines_model_put("kind ");
    view_lines_model_u64(kind);
}

static void balance_text(const bankbook_book *book, const books_bankbook_account_set *held) {
    const books_bankbook_statement_set *last = last_statement(book, held->account);
    if (last == NULL) {
        view_lines_model_put("no statement yet");
        return;
    }
    view_lines_model_put("last balance ");
    model_money(last->closing_cents, held->currency);
    view_lines_model_put(" on ");
    view_lines_model_date(last->to_day);
}

void model_account_line(const bankbook_book *book, uint32_t account) {
    const books_bankbook_account_set *held;
    if (account == 0u || account > book->n_accounts || account > BOOKS_ACCOUNTS_MAX) return;
    held = &book->accounts[account - 1u];
    view_lines_model_put("Account ");
    view_lines_model_u64(held->account);
    view_lines_model_put(" ");
    model_account_label(book, account);
    view_lines_model_put(" | ");
    kind_text(held->kind);
    view_lines_model_put(" | ");
    model_code(held->currency);
    if (held->iban_len > 0u) {
        view_lines_model_put(" | IBAN ");
        view_lines_model_put_bytes(held->iban, held->iban_len < BOOKS_IBAN_MAX ? held->iban_len : BOOKS_IBAN_MAX);
    }
    view_lines_model_put(" | opened ");
    view_lines_model_date(held->opened_day);
    if (held->closed_day != 0) {
        view_lines_model_put(" | closed ");
        view_lines_model_date(held->closed_day);
    }
    view_lines_model_put(" | ");
    balance_text(book, held);
    view_lines_model_put("\n");
}

static void incomplete_text(const bankbook_book *book, const bankbook_coverage *cover, uint16_t currency) {
    uint32_t lines = 0;
    int64_t sum = 0;
    const books_bankbook_statement_set *statement = bankbook_statement(book, cover->incomplete_statement);
    if (statement == NULL || bankbook_statement_done(book, cover->incomplete_statement, &lines, &sum)) {
        view_lines_model_put("covered");
        return;
    }
    view_lines_model_put("statement ");
    view_lines_model_u64(cover->incomplete_statement);
    view_lines_model_put(" incomplete (");
    view_lines_model_u64(lines);
    view_lines_model_put(" of ");
    view_lines_model_count(statement->n_lines, "line", "lines");
    view_lines_model_put(", ");
    view_lines_model_cents(sum);
    view_lines_model_put(" of ");
    model_sum(model_subtract(statement->closing_cents, statement->opening_cents), currency);
    view_lines_model_put(")");
}

static void late_text(const bankbook_book *book, const bankbook_coverage *cover, uint16_t currency) {
    if (cover->incomplete_statement != 0u) {
        incomplete_text(book, cover, currency);
    } else if (cover->no_file_statement != 0u) {
        view_lines_model_put("statement ");
        view_lines_model_u64(cover->no_file_statement);
        view_lines_model_put(" has no file");
    } else if (cover->closed_not_zero != 0u) {
        view_lines_model_put("closed with ");
        model_money(cover->closing_cents, currency);
        view_lines_model_put(", not 0.00");
    } else {
        view_lines_model_put("covered");
    }
}

static void state_text(const bankbook_book *book, const books_bankbook_account_set *held, int32_t month) {
    bankbook_coverage cover;
    if (!bankbook_coverage_of(book, held->account, month, &cover)) {
        view_lines_model_put("not active");
    } else if (cover.first_gap_day != 0) {
        view_lines_model_put("no statement from ");
        view_lines_model_date(cover.first_gap_day);
    } else if (cover.balance_break_day != 0) {
        view_lines_model_put("balance does not chain at ");
        view_lines_model_date(cover.balance_break_day);
    } else {
        late_text(book, &cover, held->currency);
    }
}

static void warnings(const bankbook_book *book) {
    bankbook_space space;
    const char *names[PARTS] = {"accounts", "statements", "lines", "text store"};
    uint32_t usedv[PARTS];
    uint32_t freev[PARTS];
    if (!bankbook_space_of(book, &space)) return;
    usedv[0] = space.accounts_used; freev[0] = space.accounts_free;
    usedv[1] = space.statements_used; freev[1] = space.statements_free;
    usedv[2] = space.lines_used; freev[2] = space.lines_free;
    usedv[3] = space.pool_used; freev[3] = space.pool_free;
    for (size_t part = 0; part < PARTS; part++) {
        uint64_t cap = (uint64_t)usedv[part] + freev[part];
        uint64_t percent = cap == 0u ? 0u : (uint64_t)usedv[part] * 100u / cap;
        if (percent < PERCENT_WARN) continue;
        view_lines_model_put("Warning: the ");
        view_lines_model_put(names[part]);
        view_lines_model_put(" of the bank books are ");
        view_lines_model_u64(percent);
        view_lines_model_put(" % full (");
        view_lines_model_u64(usedv[part]);
        view_lines_model_put(" of ");
        view_lines_model_u64(cap);
        view_lines_model_put(").\n");
    }
}

void model_accounts(const model_state *state, const books_answered *answered) {
    const bankbook_book *book = state->book;
    uint32_t count = book->n_accounts < BOOKS_ACCOUNTS_MAX ? book->n_accounts : BOOKS_ACCOUNTS_MAX;
    int32_t months[3];
    size_t shown = 1;
    months[0] = answered->month_day;
    if (answered->month_given == 0u) {
        shown = 3;
        months[2] = eutime_month_first(answered->month_day);
        months[1] = eutime_month_first(months[2] - 1);
        months[0] = eutime_month_first(months[1] - 1);
    }
    view_lines_model_put("Accounts: ");
    view_lines_model_u64(count);
    view_lines_model_put(".\n");
    for (uint32_t account = 1; account <= count; account++) {
        model_account_line(book, account);
        for (size_t place = 0; place < shown; place++) {
            view_lines_model_put("  ");
            view_lines_model_month(months[place]);
            view_lines_model_put(": ");
            state_text(book, &book->accounts[account - 1u], months[place]);
            view_lines_model_put("\n");
        }
    }
    if (count > 0u) warnings(book);
}

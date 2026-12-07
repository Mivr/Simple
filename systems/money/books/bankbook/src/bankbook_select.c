#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/bankbook/src/bankbook_part.h"

const books_bankbook_account_set *bankbook_account(const bankbook_book *book, uint32_t account) {
    if (book == NULL || account == 0u || account > bankbook_accounts_used(book)) return NULL;
    return &book->accounts[account - 1u];
}

bool bankbook_account_label(const bankbook_book *book, uint32_t account, core_str_t *label) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    if (label == NULL) return false;
    *label = (core_str_t){NULL, 0};
    if (held == NULL) return false;
    *label = (core_str_t){held->label, held->label_len < BOOKS_LABEL_MAX ? held->label_len : BOOKS_LABEL_MAX};
    return true;
}

uint8_t bankbook_account_by_label(const bankbook_book *book, core_str_t label) {
    uint32_t used;
    if (book == NULL || label.ptr == NULL || label.len == 0u || label.len > BOOKS_LABEL_MAX) return 0;
    used = bankbook_accounts_used(book);
    for (uint32_t place = 0; place < used; place++) {
        const books_bankbook_account_set *account = &book->accounts[place];
        if (account->label_len == label.len && memcmp(account->label, label.ptr, label.len) == 0) {
            return (uint8_t)(place + 1u);
        }
    }
    return 0;
}

bool bankbook_active(const bankbook_book *book, const bankbook_range *range) {
    const books_bankbook_account_set *held;
    if (range == NULL) return false;
    held = bankbook_account(book, range->account);
    if (held == NULL || range->from_day > range->to_day || range->to_day < held->opened_day) return false;
    return held->closed_day == 0 || range->from_day <= held->closed_day;
}

const books_bankbook_statement_set *bankbook_statement(const bankbook_book *book, uint32_t statement) {
    if (book == NULL || statement == 0u || statement > bankbook_statements_used(book)) return NULL;
    return &book->statements[statement - 1u];
}

static bool bankbook_statement_before(const bankbook_book *book, uint16_t left, uint16_t right) {
    int32_t left_from = book->statements[left - 1u].from_day;
    int32_t right_from = book->statements[right - 1u].from_day;
    return left_from < right_from || (left_from == right_from && left < right);
}

typedef struct bankbook_sorted {
    uint16_t *statements;
    size_t count;
    size_t cap;
} bankbook_sorted;

static void bankbook_insert_sorted(const bankbook_book *book, bankbook_sorted *sorted, uint16_t statement) {
    uint16_t *kept = sorted->statements;
    size_t place = sorted->count;
    if (sorted->count == sorted->cap && !bankbook_statement_before(book, statement, kept[sorted->count - 1u])) return;
    if (sorted->count == sorted->cap) place = sorted->count - 1u;
    while (place > 0u && bankbook_statement_before(book, statement, kept[place - 1u])) {
        kept[place] = kept[place - 1u];
        place--;
    }
    kept[place] = statement;
    if (sorted->count < sorted->cap) sorted->count++;
}

static bool bankbook_overlaps(const books_bankbook_statement_set *statement, const bankbook_range *range) {
    return statement->account == range->account && statement->from_day <= range->to_day &&
           statement->to_day >= range->from_day;
}

size_t bankbook_statements_of(const bankbook_book *book, const bankbook_range *range, uint16_t *out, size_t cap) {
    bankbook_sorted sorted = {.statements = out, .count = 0, .cap = cap};
    uint32_t used;
    if (book == NULL || range == NULL || out == NULL || cap == 0u || range->account == 0u) return 0;
    if (range->from_day > range->to_day) return 0;
    used = bankbook_statements_used(book);
    for (uint32_t place = 0; place < used; place++) {
        if (bankbook_overlaps(&book->statements[place], range)) bankbook_insert_sorted(book, &sorted, (uint16_t)(place + 1u));
    }
    return sorted.count;
}

static bool bankbook_add_checked(int64_t *sum, int64_t amount) {
    if ((amount > 0 && *sum > INT64_MAX - amount) || (amount < 0 && *sum < INT64_MIN - amount)) return false;
    *sum += amount;
    return true;
}

static bool bankbook_counts_in(const books_bankbook_statement_set *held, const books_bankbook_line_set *line) {
    if (line->account != held->account || line->void_reason != 0u) return false;
    return line->booked_day >= held->from_day && line->booked_day <= held->to_day;
}

static bool bankbook_difference(int64_t closing, int64_t opening, int64_t *difference) {
    if ((opening < 0 && closing > INT64_MAX + opening) || (opening > 0 && closing < INT64_MIN + opening)) return false;
    *difference = closing - opening;
    return true;
}

static bool bankbook_sum_lines(const bankbook_book *book, const books_bankbook_statement_set *held, uint32_t *lines,
                               int64_t *sum) {
    uint32_t used = bankbook_lines_used(book);
    bool exact = true;
    *lines = 0;
    *sum = 0;
    for (uint32_t place = 0; place < used; place++) {
        if (!bankbook_counts_in(held, &book->lines[place].line)) continue;
        *lines += 1u;
        if (!bankbook_add_checked(sum, book->lines[place].line.amount_cents)) exact = false;
    }
    return exact;
}

bool bankbook_statement_done(const bankbook_book *book, uint32_t statement, uint32_t *lines, int64_t *sum) {
    const books_bankbook_statement_set *held = bankbook_statement(book, statement);
    int64_t expected = 0;
    bool exact;
    if (held == NULL || lines == NULL || sum == NULL) return false;
    exact = bankbook_sum_lines(book, held, lines, sum);
    if (!bankbook_difference(held->closing_cents, held->opening_cents, &expected)) exact = false;
    return exact && held->void_reason == 0u && *lines == held->n_lines && *sum == expected;
}

bool bankbook_space_of(const bankbook_book *book, bankbook_space *report) {
    if (book == NULL || report == NULL) return false;
    report->accounts_used = bankbook_accounts_used(book);
    report->accounts_free = BOOKS_ACCOUNTS_MAX - report->accounts_used;
    report->statements_used = bankbook_statements_used(book);
    report->statements_free = BOOKS_STATEMENTS_MAX - report->statements_used;
    report->lines_used = bankbook_lines_used(book);
    report->lines_free = BOOKS_LINES_MAX - report->lines_used;
    report->pool_used = bankbook_pool_used(book);
    report->pool_free = BANKBOOK_POOL_BYTES - report->pool_used;
    return true;
}

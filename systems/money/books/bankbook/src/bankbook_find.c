#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "systems/money/books/bankbook/src/bankbook_part.h"

static const bankbook_line *bankbook_record(const bankbook_book *book, uint32_t line) {
    if (book == NULL || line == 0u || line > bankbook_lines_used(book)) return NULL;
    return &book->lines[line - 1u];
}

const books_bankbook_line_set *bankbook_line_of(const bankbook_book *book, uint32_t line) {
    const bankbook_line *record = bankbook_record(book, line);
    return record != NULL ? &record->line : NULL;
}

bool bankbook_line_euro(const bankbook_book *book, uint32_t line, int64_t *euro) {
    const books_bankbook_line_set *held = bankbook_line_of(book, line);
    const books_bankbook_account_set *account;
    if (held == NULL || euro == NULL) return false;
    account = bankbook_account(book, held->account);
    if (account == NULL) return false;
    return euro_from_cents(held->amount_cents, account->currency, euro);
}

uint32_t bankbook_line_by_ref(const bankbook_book *book, uint8_t account, const uint8_t *bank_ref, bool aggregate) {
    uint32_t used;
    if (book == NULL || bank_ref == NULL) return 0;
    used = bankbook_lines_used(book);
    for (uint32_t place = 0; place < used; place++) {
        const books_bankbook_line_set *line = &book->lines[place].line;
        bool line_aggregate = (line->flags & BOOKS_LINE_AGGREGATE) != 0u;
        if (line->account != account || line_aggregate != aggregate) continue;
        if (memcmp(line->bank_ref, bank_ref, BOOKS_REF_BYTES) == 0) return place + 1u;
    }
    return 0;
}

static int bankbook_order(int64_t left, int64_t right) {
    if (left == right) return 0;
    return left < right ? -1 : 1;
}

static int bankbook_compare(const books_bankbook_line_set *left, const books_bankbook_line_set *right) {
    int order = bankbook_order(left->booked_day, right->booked_day);
    if (order == 0) order = bankbook_order(left->account, right->account);
    if (order == 0) order = bankbook_order(left->statement, right->statement);
    if (order == 0) order = bankbook_order(left->seq, right->seq);
    return order != 0 ? order : bankbook_order(left->line, right->line);
}

static bool bankbook_in_window(const books_bankbook_line_set *line, const bankbook_range *range) {
    if (range->account != 0u && line->account != range->account) return false;
    return line->booked_day >= range->from_day && line->booked_day <= range->to_day;
}

static const books_bankbook_line_set *bankbook_next_after(const bankbook_book *book,
                                                          const books_bankbook_line_set *previous,
                                                          const bankbook_range *range) {
    const books_bankbook_line_set *best = NULL;
    uint32_t used = bankbook_lines_used(book);
    for (uint32_t place = 0; place < used; place++) {
        const books_bankbook_line_set *line = &book->lines[place].line;
        if (!bankbook_in_window(line, range)) continue;
        if (previous != NULL && bankbook_compare(line, previous) <= 0) continue;
        if (best == NULL || bankbook_compare(line, best) < 0) best = line;
    }
    return best;
}

static size_t bankbook_count_window(const bankbook_book *book, const bankbook_range *range) {
    uint32_t used = bankbook_lines_used(book);
    size_t count = 0;
    for (uint32_t place = 0; place < used; place++) {
        if (bankbook_in_window(&book->lines[place].line, range)) count++;
    }
    return count;
}

static bool bankbook_page_ok(const bankbook_book *book, const bankbook_range *range, const bankbook_page *page) {
    if (book == NULL || range == NULL || page == NULL || (page->lines == NULL && page->cap > 0u)) return false;
    return range->from_day <= range->to_day;
}

size_t bankbook_lines_between(const bankbook_book *book, const bankbook_range *range, bankbook_page *page) {
    const books_bankbook_line_set *line = NULL;
    size_t written = 0;
    if (page != NULL) page->matched = 0;
    if (!bankbook_page_ok(book, range, page)) return 0;
    page->matched = bankbook_count_window(book, range);
    for (size_t rank = 0; rank < page->matched && written < page->cap; rank++) {
        line = bankbook_next_after(book, line, range);
        if (line == NULL) break;
        if (rank >= page->skip) page->lines[written++] = line->line;
    }
    return written;
}

core_str_t bankbook_text(const bankbook_book *book, uint32_t line, uint8_t field) {
    const bankbook_line *record = bankbook_record(book, line);
    core_str_t empty = {NULL, 0};
    core_str_t text;
    uint32_t length, offset;
    if (record == NULL || field < BOOKS_TEXT_NAME || field > BOOKS_TEXT_PARTY_ACCOUNT) return empty;
    if ((record->line.text_missing & (1u << (field - 1u))) != 0u) return empty;
    length = field == BOOKS_TEXT_NAME        ? record->line.name_len
             : field == BOOKS_TEXT_REFERENCE ? record->line.reference_len
                                             : record->line.party_account_len;
    offset = record->text_at[field - 1u];
    if (length == 0u || offset > (uint32_t)BANKBOOK_POOL_BYTES - length) return empty;
    text.ptr = (const char *)(book->pool + offset);
    text.len = length;
    return text;
}

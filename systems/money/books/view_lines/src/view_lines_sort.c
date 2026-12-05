#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_lines/src/view_lines_glue.h"

static int view_lines_order(int64_t first, int64_t second) {
    if (first == second) return 0;
    return first < second ? -1 : 1;
}

static int view_lines_compare_lines(const bankbook_book *book, uint32_t left, uint32_t right) {
    const books_bankbook_line_set *first = bankbook_line_of(book, left);
    const books_bankbook_line_set *second = bankbook_line_of(book, right);
    int order = view_lines_order(first->booked_day, second->booked_day);
    if (order == 0) order = view_lines_order(first->account, second->account);
    if (order == 0) order = view_lines_order(first->statement, second->statement);
    if (order == 0) order = view_lines_order(first->seq, second->seq);
    return order != 0 ? order : view_lines_order(first->line, second->line);
}

static int view_lines_compare_entries(const money_ledger_shared_ledger *ledger, uint32_t left, uint32_t right) {
    int order = view_lines_order(money_ledger_shared_entry(ledger, left)->night,
                                 money_ledger_shared_entry(ledger, right)->night);
    return order != 0 ? order : view_lines_order(left, right);
}

static bool view_lines_before(const view_lines_subject *subject, uint32_t left, uint32_t right) {
    if (subject->answered->source == BOOKS_FROM_BANK) return view_lines_compare_lines(subject->reads.book, left, right) < 0;
    return view_lines_compare_entries(subject->reads.ledger, left, right) < 0;
}

static void view_lines_sift(const view_lines_subject *subject, size_t root, size_t end) {
    uint32_t *items = subject->reads.scratch->order;
    for (size_t child = 2u * root + 1u; child < end; child = 2u * root + 1u) {
        if (child + 1u < end && view_lines_before(subject, items[child], items[child + 1u])) child++;
        if (!view_lines_before(subject, items[root], items[child])) return;
        uint32_t held = items[root];
        items[root] = items[child];
        items[child] = held;
        root = child;
    }
}

void view_lines_sort(const view_lines_subject *subject, size_t count) {
    uint32_t *items = subject->reads.scratch->order;
    for (size_t start = count / 2u; start > 0; start--) view_lines_sift(subject, start - 1u, count);
    for (size_t end = count; end > 1u; end--) {
        uint32_t held = items[0];
        items[0] = items[end - 1u];
        items[end - 1u] = held;
        view_lines_sift(subject, 0, end - 1u);
    }
}

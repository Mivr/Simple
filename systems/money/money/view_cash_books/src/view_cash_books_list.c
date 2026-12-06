#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/view_cash_books/src/view_cash_books_glue.h"

typedef struct view_cash_books_list {
    view_cash_books_paging paging;
    money_ledger_shared_filter filter;
} view_cash_books_list;

typedef struct view_cash_books_page {
    const money_ledger_shared_view *views;
    size_t got;
} view_cash_books_page;

static const words_noun view_cash_books_lines = {"line", "lines"};

static money_ledger_shared_filter view_cash_books_filter_of(const money_answered_cash_books *answered) {
    money_ledger_shared_filter filter;
    bool narrowed = answered->kind != 0 || answered->category != 0 || answered->direction != 0;
    memset(&filter, 0, sizeof filter);
    filter.from_night = answered->first_night;
    filter.to_night = answered->last_night;
    if (answered->kind != 0) filter.kinds = (uint16_t)(1u << answered->kind);
    if (answered->category != 0) filter.categories = (uint16_t)(1u << answered->category);
    if (answered->direction != 0) filter.directions = (uint8_t)(1u << answered->direction);
    filter.with_counts = narrowed ? 0 : 1;
    return filter;
}

static void view_cash_books_put_part(rows *builder, bool *first, const char *label, core_str_t value) {
    if (value.len == 0) return;
    rows_literal(builder, *first ? ", entries only (" : ", ");
    *first = false;
    rows_literal(builder, label);
    rows_text(builder, VIEW_CASH_BOOKS_KEY_TEXT, value);
}

static void view_cash_books_put_range(rows *builder, const money_answered_cash_books *answered) {
    bool first = true;
    rows_literal(builder, " in the cash ledger from ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, answered->first_night);
    rows_literal(builder, " to ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, answered->last_night);
    view_cash_books_put_part(builder, &first, "kind ", money_ledger_shared_kind_name(answered->kind));
    view_cash_books_put_part(builder, &first, "category ", money_ledger_shared_category_name(answered->category));
    if (answered->direction != 0) {
        view_cash_books_put_part(builder, &first, "direction ",
                                 core_str_from_cstr(answered->direction == LEDGER_SHARED_IN ? "in" : "out"));
    }
    if (!first) rows_literal(builder, ")");
}

static void view_cash_books_put_closing(rows *builder, const money_ledger_shared_ledger *ledger, int32_t to_night) {
    rows_begin(builder, VIEW_CASH_BOOKS_SHAPE_HEAD);
    rows_literal(builder, "Book balance after ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, to_night);
    rows_literal(builder, ": ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE, money_ledger_shared_balance_after(ledger, to_night));
    rows_literal(builder, ".\n");
}

static uint32_t view_cash_books_closing_bytes(rows *builder, const money_ledger_shared_ledger *ledger, int32_t to_night) {
    rows mark = *builder;
    uint32_t before = rows_shown(builder);
    uint32_t bytes;
    view_cash_books_put_closing(builder, ledger, to_night);
    bytes = rows_shown(builder) - before;
    rows_restore(builder, &mark);
    return bytes;
}

static void view_cash_books_put_row(rows *builder, const view_cash_books_subject *subject, const money_ledger_shared_view *row) {
    money_ledger_shared_count_view count;
    if (row->entry != 0) {
        view_cash_books_put_entry_line(builder, subject, row);
        return;
    }
    if (!money_ledger_shared_count_view_of(subject->ledger, row->count, &count)) return;
    view_cash_books_put_count_line(builder, subject, &count);
    rows_literal(builder, "\n");
}

static bool view_cash_books_put_page(rows *builder, const view_cash_books_list *list, const view_cash_books_page *page,
                                     uint64_t *shown) {
    for (size_t slot = 0; slot < page->got; slot++) {
        rows mark = *builder;
        view_cash_books_put_row(builder, list->paging.subject, &page->views[slot]);
        if (rows_shown(builder) > list->paging.limit) {
            rows_restore(builder, &mark);
            return false;
        }
        (*shown)++;
    }
    return true;
}

static uint64_t view_cash_books_put_lines(rows *builder, const view_cash_books_list *list) {
    money_ledger_shared_view *views = list->paging.subject->scratch->views;
    uint64_t shown = 0;
    size_t got;
    do {
        money_ledger_shared_page page = {.skip = list->paging.offset + shown, .cap = VIEW_CASH_BOOKS_PAGE_LINES, .matched = 0};
        view_cash_books_page held;
        got = money_ledger_shared_lines(list->paging.subject->ledger, &list->filter, &page, views);
        held.views = views;
        held.got = got;
        if (!view_cash_books_put_page(builder, list, &held, &shown)) break;
    } while (got > 0);
    return shown;
}

static void view_cash_books_put_header(rows *builder, const view_cash_books_subject *subject, uint64_t matched) {
    const money_answered_cash_books *answered = subject->answered;
    rows_begin(builder, VIEW_CASH_BOOKS_SHAPE_HEAD);
    words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, matched, &(words_noun){"line", "lines"});
    view_cash_books_put_range(builder, answered);
    rows_literal(builder, ". Amounts in EUR. Book balance before ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, answered->first_night);
    rows_literal(builder, ": ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE,
               money_ledger_shared_balance_after(subject->ledger, answered->first_night - 1));
    rows_literal(builder, ".\n");
}

static void view_cash_books_put_empty(rows *builder, const view_cash_books_subject *subject) {
    const money_answered_cash_books *answered = subject->answered;
    rows_begin(builder, VIEW_CASH_BOOKS_SHAPE_HEAD);
    rows_literal(builder, "No lines");
    view_cash_books_put_range(builder, answered);
    rows_literal(builder, ". Book balance after ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, answered->last_night);
    rows_literal(builder, ": ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE, money_ledger_shared_balance_after(subject->ledger, answered->last_night));
    rows_literal(builder, " EUR.\n");
}

static uint64_t view_cash_books_matched(const view_cash_books_list *list) {
    money_ledger_shared_view first[1];
    money_ledger_shared_page page = {.skip = 0, .cap = 1, .matched = 0};
    (void)money_ledger_shared_lines(list->paging.subject->ledger, &list->filter, &page, first);
    return page.matched;
}

static void view_cash_books_put_body(rows *builder, view_cash_books_list *list, uint64_t matched) {
    const view_cash_books_subject *held = list->paging.subject;
    int32_t last_night = held->answered->last_night;
    uint64_t shown;
    view_cash_books_put_header(builder, held, matched);
    list->paging.limit = view_cash_books_budget_left(view_cash_books_closing_bytes(builder, held->ledger, last_night));
    shown = list->paging.offset < matched ? view_cash_books_put_lines(builder, list) : 0;
    if (list->paging.offset + shown < matched) {
        view_cash_books_put_not_shown(builder, matched - list->paging.offset - shown, list->paging.offset + shown,
                                      &view_cash_books_lines);
    }
    view_cash_books_put_closing(builder, held->ledger, last_night);
}

void view_cash_books_fill_list(rows *builder, const void *subject) {
    const view_cash_books_subject *held = subject;
    view_cash_books_list list = {.paging = {.subject = held, .offset = held->answered->offset},
                                 .filter = view_cash_books_filter_of(held->answered)};
    uint64_t matched = view_cash_books_matched(&list);
    if (matched == 0) {
        view_cash_books_put_empty(builder, held);
        return;
    }
    view_cash_books_put_body(builder, &list, matched);
}

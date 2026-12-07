#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_books/src/view_cash_books_glue.h"

typedef struct view_cash_books_counts {
    view_cash_books_paging paging;
    money_ledger_shared_range range;
} view_cash_books_counts;

typedef struct view_cash_books_page {
    const money_ledger_shared_count_view *views;
    size_t got;
} view_cash_books_page;

static const words_noun view_cash_books_counts_noun = {"count", "counts"};

void view_cash_books_put_since_line(rows *builder, const money_ledger_shared_count_view *figures) {
    if (figures->previous == 0) {
        rows_literal(builder, " | since the start: in ");
    } else {
        rows_literal(builder, " | since count ");
        rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_ID, figures->previous);
        rows_literal(builder, ": in ");
    }
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, figures->since_in_cents);
    rows_literal(builder, ", out ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, figures->since_out_cents);
    rows_literal(builder, " in ");
    words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, figures->since_entries, &(words_noun){"entry", "entries"});
    if (figures->since_voided > 0) {
        rows_literal(builder, " (");
        rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_NUMBER, figures->since_voided);
        rows_literal(builder, " voided)");
    }
    rows_literal(builder, "\n");
}

static bool view_cash_books_put_page(rows *builder, const view_cash_books_counts *counts, const view_cash_books_page *page,
                                     uint64_t *shown) {
    for (size_t slot = 0; slot < page->got; slot++) {
        rows mark = *builder;
        view_cash_books_put_count_line(builder, counts->paging.subject, &page->views[slot]);
        view_cash_books_put_since_line(builder, &page->views[slot]);
        if (rows_shown(builder) > counts->paging.limit) {
            rows_restore(builder, &mark);
            return false;
        }
        (*shown)++;
    }
    return true;
}

static uint64_t view_cash_books_put_counts(rows *builder, const view_cash_books_counts *counts) {
    money_ledger_shared_count_view *views = counts->paging.subject->scratch->counts;
    uint64_t shown = 0;
    size_t got;
    do {
        money_ledger_shared_page page = {.skip = counts->paging.offset + shown, .cap = VIEW_CASH_BOOKS_COUNTS_COMPARED, .matched = 0};
        view_cash_books_page held;
        got = money_ledger_shared_counts_between(counts->paging.subject->ledger, &counts->range, &page, views);
        held.views = views;
        held.got = got;
        if (!view_cash_books_put_page(builder, counts, &held, &shown)) break;
    } while (got > 0);
    return shown;
}

static void view_cash_books_put_range(rows *builder, const money_ledger_shared_range *range) {
    rows_literal(builder, " from ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, range->from_night);
    rows_literal(builder, " to ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, range->to_night);
}

static uint64_t view_cash_books_matched(const view_cash_books_counts *counts) {
    money_ledger_shared_count_view first[1];
    money_ledger_shared_page page = {.skip = 0, .cap = 1, .matched = 0};
    (void)money_ledger_shared_counts_between(counts->paging.subject->ledger, &counts->range, &page, first);
    return page.matched;
}

static void view_cash_books_put_body(rows *builder, view_cash_books_counts *counts, uint64_t matched) {
    uint64_t shown;
    rows_begin(builder, VIEW_CASH_BOOKS_SHAPE_HEAD);
    words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, matched, &(words_noun){"count", "counts"});
    view_cash_books_put_range(builder, &counts->range);
    rows_literal(builder, ". Amounts in EUR.\n");
    counts->paging.limit = view_cash_books_budget_left(0);
    shown = counts->paging.offset < matched ? view_cash_books_put_counts(builder, counts) : 0;
    if (counts->paging.offset + shown < matched) {
        view_cash_books_put_not_shown(builder, matched - counts->paging.offset - shown, counts->paging.offset + shown,
                                      &view_cash_books_counts_noun);
    }
}

void view_cash_books_fill_counts(rows *builder, const void *subject) {
    const view_cash_books_subject *held = subject;
    view_cash_books_counts counts = {.paging = {.subject = held, .offset = held->answered->offset},
                                     .range = {.from_night = held->answered->first_night, .to_night = held->answered->last_night}};
    uint64_t matched = view_cash_books_matched(&counts);
    if (matched == 0) {
        rows_begin(builder, VIEW_CASH_BOOKS_SHAPE_HEAD);
        rows_literal(builder, "No counts");
        view_cash_books_put_range(builder, &counts.range);
        rows_literal(builder, ".\n");
        return;
    }
    view_cash_books_put_body(builder, &counts, matched);
}

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/view_cash_books/src/view_cash_books_glue.h"

typedef struct view_cash_books_night {
    bool listed;
    bool imported;
    bool final;
    bool booked;
    int64_t pos_cents;
    int64_t booked_cents;
} view_cash_books_night;

typedef struct view_cash_books_totals {
    uint32_t listed;
    uint32_t pos_nights;
    uint32_t not_booked;
    uint32_t reserved;
    int64_t pos_cents;
    int64_t booked_cents;
} view_cash_books_totals;

static const words_noun view_cash_books_nights = {"night", "nights"};

static view_cash_books_night view_cash_books_night_of(const view_cash_books_subject *subject, int32_t night) {
    const money_sales_shared_night *record = money_sales_shared_night_of(subject->sales, night);
    bool receipts = record != NULL && record->source == MONEY_SOURCE_RECEIPTS;
    view_cash_books_night figures = {0};
    figures.booked = money_ledger_shared_till_entry(subject->ledger, night) != 0;
    figures.listed = figures.booked || (receipts && record->cash_cents != 0);
    figures.imported = record != NULL && record->source == MONEY_SOURCE_TOTALS;
    figures.pos_cents = receipts ? record->cash_cents : 0;
    figures.final = !receipts || money_sales_shared_night_final(subject->sales, night);
    figures.booked_cents = money_ledger_shared_till_cash(subject->ledger, night);
    return figures;
}

static void view_cash_books_add_night(view_cash_books_totals *totals, const view_cash_books_night *figures) {
    totals->listed++;
    if (figures->imported) return;
    totals->pos_nights++;
    totals->pos_cents += figures->pos_cents;
    totals->booked_cents += figures->booked_cents;
    if (!figures->booked) totals->not_booked++;
}

static view_cash_books_totals view_cash_books_gather(const view_cash_books_subject *subject) {
    view_cash_books_totals totals = {0};
    for (int64_t night = subject->answered->first_night; night <= subject->answered->last_night; night++) {
        view_cash_books_night figures = view_cash_books_night_of(subject, (int32_t)night);
        if (figures.listed) view_cash_books_add_night(&totals, &figures);
    }
    return totals;
}

static void view_cash_books_put_night_head(rows *builder, int32_t night) {
    rows_begin(builder, VIEW_CASH_BOOKS_SHAPE_LINE);
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, night);
    rows_literal(builder, " ");
    view_cash_books_put_weekday(builder, night);
}

static void view_cash_books_put_night_booked(rows *builder, const view_cash_books_night *figures) {
    if (!figures->booked) {
        rows_literal(builder, " | booked none | not booked\n");
        return;
    }
    rows_literal(builder, " | booked ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE, figures->booked_cents);
    rows_literal(builder, " | difference ");
    words_put_signed(builder, VIEW_CASH_BOOKS_KEY_DIFFERENCE, figures->booked_cents - figures->pos_cents);
    rows_literal(builder, "\n");
}

static void view_cash_books_put_night(rows *builder, int32_t night, const view_cash_books_night *figures) {
    view_cash_books_put_night_head(builder, night);
    if (figures->imported) {
        rows_literal(builder, " | POS cash not known (imported night totals) | booked ");
        rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE, figures->booked_cents);
        rows_literal(builder, "\n");
        return;
    }
    rows_literal(builder, " | POS cash ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, figures->pos_cents);
    if (!figures->final) rows_literal(builder, ", not final");
    view_cash_books_put_night_booked(builder, figures);
}

static void view_cash_books_put_closing(rows *builder, const view_cash_books_totals *totals) {
    rows_literal(builder, "POS cash ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, totals->pos_cents);
    rows_literal(builder, " on ");
    words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, totals->pos_nights, &(words_noun){"night", "nights"});
    rows_literal(builder, totals->pos_nights == 1u ? "; till cash booked on that night " : "; till cash booked on those nights ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE, totals->booked_cents);
    rows_literal(builder, "; difference ");
    words_put_signed(builder, VIEW_CASH_BOOKS_KEY_DIFFERENCE, totals->booked_cents - totals->pos_cents);
    rows_literal(builder, "; ");
    words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, totals->not_booked, &(words_noun){"night", "nights"});
    rows_literal(builder, " not booked");
    if (totals->listed != totals->pos_nights) {
        rows_literal(builder, "; ");
        words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, totals->listed - totals->pos_nights, &(words_noun){"night", "nights"});
        rows_literal(builder, " of imported night totals left out");
    }
    rows_literal(builder, ".\n");
}

static uint32_t view_cash_books_closing_bytes(rows *builder, const view_cash_books_totals *totals) {
    rows mark = *builder;
    uint32_t before = rows_shown(builder);
    uint32_t bytes;
    view_cash_books_put_closing(builder, totals);
    bytes = rows_shown(builder) - before;
    rows_restore(builder, &mark);
    return bytes;
}

static uint64_t view_cash_books_put_nights(rows *builder, const view_cash_books_paging *paging) {
    const money_answered_cash_books *answered = paging->subject->answered;
    uint64_t index = 0;
    uint64_t shown = 0;
    for (int64_t night = answered->first_night; night <= answered->last_night; night++) {
        rows mark = *builder;
        view_cash_books_night figures = view_cash_books_night_of(paging->subject, (int32_t)night);
        if (!figures.listed || index++ < paging->offset) continue;
        view_cash_books_put_night(builder, (int32_t)night, &figures);
        if (rows_shown(builder) > paging->limit) {
            rows_restore(builder, &mark);
            break;
        }
        shown++;
    }
    return shown;
}

void view_cash_books_put_till(rows *builder, const view_cash_books_subject *subject) {
    view_cash_books_totals totals = view_cash_books_gather(subject);
    view_cash_books_paging paging = {.subject = subject, .offset = subject->answered->offset};
    uint64_t shown;
    if (totals.listed == 0) return;
    rows_literal(builder, "Till cash against the POS receipts (cash paid on the night's receipts, refunds subtracted, tips "
                          "recorded at the POS included):\n");
    paging.limit = view_cash_books_budget_left(view_cash_books_closing_bytes(builder, &totals));
    shown = paging.offset < totals.listed ? view_cash_books_put_nights(builder, &paging) : 0;
    if (paging.offset + shown < totals.listed) {
        view_cash_books_put_not_shown(builder, totals.listed - paging.offset - shown, paging.offset + shown, &view_cash_books_nights);
    }
    view_cash_books_put_closing(builder, &totals);
}

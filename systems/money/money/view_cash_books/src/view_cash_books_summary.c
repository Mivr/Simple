#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_books/src/view_cash_books_glue.h"

typedef struct view_cash_books_tally {
    uint64_t matched;
    int64_t differences;
    uint32_t exact;
    uint32_t till_change;
    uint32_t recheck;
    uint32_t real_gap;
    uint32_t booked;
    uint32_t reserved;
} view_cash_books_tally;

static void view_cash_books_put_range(rows *builder, const money_ledger_shared_totals *totals) {
    uint64_t nights = (uint64_t)((int64_t)totals->to_night - totals->from_night + 1);
    rows_begin(builder, VIEW_CASH_BOOKS_SHAPE_HEAD);
    rows_literal(builder, "Cash ledger from ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, totals->from_night);
    rows_literal(builder, " to ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, totals->to_night);
    rows_literal(builder, " (");
    words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, nights, &(words_noun){"night", "nights"});
    rows_literal(builder, "). Amounts in EUR.\n");
}

static void view_cash_books_put_head(rows *builder, const money_ledger_shared_totals *totals) {
    view_cash_books_put_range(builder, totals);
    rows_literal(builder, "Book balance before ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, totals->from_night);
    rows_literal(builder, ": ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE, totals->opening_cents);
    rows_literal(builder, "; after ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, totals->to_night);
    rows_literal(builder, ": ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE, totals->closing_cents);
    rows_literal(builder, "; change ");
    words_put_signed(builder, VIEW_CASH_BOOKS_KEY_DIFFERENCE, totals->closing_cents - totals->opening_cents);
    rows_literal(builder, ".\n");
}

static void view_cash_books_put_flows(rows *builder, const money_ledger_shared_totals *totals) {
    rows_literal(builder, "In ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, totals->in_cents);
    rows_literal(builder, " in ");
    words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, totals->in_entries, &(words_noun){"entry", "entries"});
    rows_literal(builder, "; out ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, totals->out_cents);
    rows_literal(builder, " in ");
    words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, totals->out_entries, &(words_noun){"entry", "entries"});
    if (totals->voided > 0) {
        rows_literal(builder, "; ");
        words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, totals->voided, &(words_noun){"voided entry", "voided entries"});
        rows_literal(builder, " not counted");
    }
    rows_literal(builder, ".\n");
}

static void view_cash_books_put_cell(rows *builder, const money_ledger_shared_totals *totals, const uint8_t cell[3]) {
    uint8_t direction = cell[0];
    uint8_t kind = cell[1];
    uint8_t category = cell[2];
    if (totals->entries[direction][kind][category] == 0) return;
    view_cash_books_put_direction(builder, direction);
    rows_literal(builder, " ");
    rows_text(builder, VIEW_CASH_BOOKS_KEY_KIND, money_ledger_shared_kind_name(kind));
    rows_literal(builder, "/");
    rows_text(builder, VIEW_CASH_BOOKS_KEY_CATEGORY, money_ledger_shared_category_name(category));
    rows_literal(builder, " ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, totals->cents[direction][kind][category]);
    rows_literal(builder, " (");
    words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, totals->entries[direction][kind][category], &(words_noun){"entry", "entries"});
    rows_literal(builder, ")\n");
}

static void view_cash_books_put_kind_cells(rows *builder, const money_ledger_shared_totals *totals, uint8_t direction) {
    for (uint8_t kind = 1; kind < LEDGER_SHARED_KIND_SLOTS; kind++) {
        for (uint8_t category = 1; category < LEDGER_SHARED_CATEGORY_SLOTS; category++) {
            const uint8_t cell[3] = {direction, kind, category};
            view_cash_books_put_cell(builder, totals, cell);
        }
    }
}

static void view_cash_books_put_till_booked(rows *builder, const money_ledger_shared_totals *totals) {
    if (totals->till_entries == 0) return;
    rows_literal(builder, "Till cash booked: ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, totals->till_cents);
    rows_literal(builder, " in ");
    words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, totals->till_entries, &(words_noun){"entry", "entries"});
    rows_literal(builder, ".\n");
}

static void view_cash_books_tally_count(const view_cash_books_subject *subject, const money_ledger_shared_count_view *figures,
                                        view_cash_books_tally *tally) {
    const money_ledger_shared_count *count = money_ledger_shared_count_of(subject->ledger, figures->count);
    int64_t size = figures->difference_cents < 0 ? -figures->difference_cents : figures->difference_cents;
    if (size == 0) tally->exact++;
    else if (size <= VIEW_CASH_BOOKS_TILL_CHANGE_CENTS) tally->till_change++;
    else if (size <= VIEW_CASH_BOOKS_RECHECK_CENTS) tally->recheck++;
    else tally->real_gap++;
    tally->differences += figures->difference_cents;
    if (count != NULL && count->correction_entry != 0) tally->booked++;
}

static view_cash_books_tally view_cash_books_gather_counts(const view_cash_books_subject *subject) {
    money_ledger_shared_count_view *views = subject->scratch->counts;
    money_ledger_shared_range range = {.from_night = subject->answered->first_night, .to_night = subject->answered->last_night};
    money_ledger_shared_page page = {.skip = 0, .cap = VIEW_CASH_BOOKS_COUNTS_COMPARED, .matched = 0};
    view_cash_books_tally tally = {0};
    size_t got;
    do {
        got = money_ledger_shared_counts_between(subject->ledger, &range, &page, views);
        for (size_t slot = 0; slot < got; slot++) view_cash_books_tally_count(subject, &views[slot], &tally);
        page.skip += got;
    } while (got > 0 && page.skip < page.matched);
    tally.matched = page.matched;
    return tally;
}

static void view_cash_books_put_bands(rows *builder, const view_cash_books_tally *tally) {
    rows_literal(builder, "Counts: ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_NUMBER, tally->matched);
    rows_literal(builder, ": exact ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_NUMBER, tally->exact);
    rows_literal(builder, ", till change ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_NUMBER, tally->till_change);
    rows_literal(builder, ", recheck ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_NUMBER, tally->recheck);
    rows_literal(builder, ", real gap ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_NUMBER, tally->real_gap);
}

static void view_cash_books_put_counts(rows *builder, const view_cash_books_subject *subject) {
    view_cash_books_tally tally = view_cash_books_gather_counts(subject);
    if (tally.matched == 0) {
        rows_literal(builder, "Counts: none.\n");
        return;
    }
    view_cash_books_put_bands(builder, &tally);
    rows_literal(builder, "; differences sum ");
    words_put_signed(builder, VIEW_CASH_BOOKS_KEY_DIFFERENCE, tally.differences);
    rows_literal(builder, "; ");
    words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, tally.booked, &(words_noun){"booked as a correction", "booked as corrections"});
    rows_literal(builder, ".\n");
}

void view_cash_books_fill_summary(rows *builder, const void *subject) {
    const view_cash_books_subject *held = subject;
    money_ledger_shared_totals *totals = &held->scratch->totals;
    if (!money_ledger_shared_totals_of(held->ledger, held->answered->first_night, held->answered->last_night, totals)) return;
    view_cash_books_put_head(builder, totals);
    view_cash_books_put_flows(builder, totals);
    for (uint8_t direction = LEDGER_SHARED_IN; direction <= LEDGER_SHARED_OUT; direction++) {
        view_cash_books_put_kind_cells(builder, totals, direction);
    }
    view_cash_books_put_till_booked(builder, totals);
    view_cash_books_put_counts(builder, held);
    view_cash_books_put_till(builder, held);
}

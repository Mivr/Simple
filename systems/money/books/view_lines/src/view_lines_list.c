#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_lines/src/view_lines_glue.h"

static const words_noun view_lines_line_noun = {"line", "lines"};
static const words_noun view_lines_entry_noun = {"entry", "entries"};

static bool view_lines_in_window(const view_lines_subject *subject, uint32_t item) {
    const books_answered *answered = subject->answered;
    const books_bankbook_line_set *line = bankbook_line_of(subject->reads.book, item);
    const money_ledger_shared_record *entry = money_ledger_shared_entry(subject->reads.ledger, item);
    if (answered->source == BOOKS_FROM_BANK) {
        if (line == NULL || line->booked_day < answered->from_day || line->booked_day > answered->to_day) return false;
        return answered->account == 0u || line->account == answered->account;
    }
    return entry != NULL && entry->night >= answered->from_day && entry->night <= answered->to_day;
}

static void view_lines_count_item(view_lines_subject *subject, uint32_t item) {
    view_lines_totals *totals = &subject->totals;
    int64_t amount = view_lines_item_amount(subject, item);
    if (view_lines_listed(subject, item)) totals->listed++;
    if (view_lines_item_voided(subject, item)) return;
    totals->count++;
    if (amount > 0) totals->in_cents = view_lines_sum(totals->in_cents, amount);
    if (amount < 0) totals->out_cents = view_lines_sum(totals->out_cents, amount);
    if (view_lines_item_settled(subject, item)) return;
    totals->open_count++;
    totals->open_cents = view_lines_sum(totals->open_cents, view_lines_magnitude(view_lines_item_open(subject, item)));
}

static uint32_t view_lines_items_used(const view_lines_subject *subject) {
    uint32_t used = subject->reads.book->n_lines;
    if (subject->answered->source == BOOKS_FROM_BANK) return used < BOOKS_LINES_MAX ? used : BOOKS_LINES_MAX;
    used = subject->reads.ledger->n_entries;
    return used < LEDGER_SHARED_ENTRIES_CAP ? used : LEDGER_SHARED_ENTRIES_CAP;
}

void view_lines_collect(view_lines_subject *subject) {
    uint32_t used = view_lines_items_used(subject);
    size_t count = 0;
    subject->totals = (view_lines_totals){0};
    for (uint32_t item = 1; item <= used; item++) {
        if (!view_lines_in_window(subject, item)) continue;
        subject->reads.scratch->order[count++] = item;
        view_lines_count_item(subject, item);
    }
    subject->totals.window = count;
    view_lines_sort(subject, count);
}

static void view_lines_put_range(rows *builder, const books_answered *answered) {
    if (answered->month_day != 0) {
        words_put_month(builder, VIEW_LINES_KEY_DATE, answered->month_day);
        return;
    }
    words_put_date(builder, VIEW_LINES_KEY_DATE, answered->from_day);
    rows_literal(builder, " to ");
    words_put_date(builder, VIEW_LINES_KEY_DATE, answered->to_day);
}

static void view_lines_put_sums(rows *builder, const view_lines_totals *totals, bool bank) {
    rows_literal(builder, ": ");
    words_put_count(builder, VIEW_LINES_KEY_NUMBER, totals->count, bank ? &view_lines_line_noun : &view_lines_entry_noun);
    rows_literal(builder, ", in ");
    words_put_euro(builder, VIEW_LINES_KEY_AMOUNT, totals->in_cents);
    rows_literal(builder, ", out ");
    words_put_euro(builder, VIEW_LINES_KEY_AMOUNT, totals->out_cents);
    rows_literal(builder, bank ? "; unmatched " : "; unexplained ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, totals->open_count);
    rows_literal(builder, ", ");
    words_put_euro(builder, VIEW_LINES_KEY_AMOUNT, totals->open_cents);
    rows_literal(builder, ".\n");
}

static void view_lines_put_totals(rows *builder, const view_lines_subject *subject) {
    const books_answered *answered = subject->answered;
    bool bank = answered->source == BOOKS_FROM_BANK;
    rows_begin(builder, VIEW_LINES_SHAPE_HEAD);
    rows_literal(builder, bank ? "Bank lines " : "Cash entries ");
    view_lines_put_range(builder, answered);
    if (answered->account != 0u) {
        rows_literal(builder, " of ");
        view_lines_put_label(builder, subject->reads.book, answered->account);
    }
    view_lines_put_sums(builder, &subject->totals, bank);
}

static void view_lines_put_none(rows *builder, const books_answered *answered) {
    if (answered->status == BOOKS_STATUS_ALL) return;
    rows_begin(builder, VIEW_LINES_SHAPE_LINE);
    rows_literal(builder, answered->status == BOOKS_STATUS_MATCHED ? "No matched " : "No unmatched ");
    rows_literal(builder, answered->source == BOOKS_FROM_BANK ? "lines.\n" : "entries.\n");
}

static bool view_lines_show_item(rows *builder, const view_lines_subject *subject, uint32_t item, view_lines_page *page) {
    rows mark = *builder;
    if (!view_lines_listed(subject, item)) return true;
    if (page->skipped < subject->answered->offset) {
        page->skipped++;
        return true;
    }
    view_lines_put_item(builder, subject, item);
    if (rows_shown(builder) > VIEW_LINES_TEXT_BUDGET - VIEW_LINES_NOT_SHOWN_RESERVE) {
        rows_restore(builder, &mark);
        page->cut = true;
        return false;
    }
    page->shown++;
    return true;
}

void view_lines_fill_lines(rows *builder, const void *subject) {
    const view_lines_subject *held = subject;
    const uint32_t *order = held->reads.scratch->order;
    view_lines_page page = {0, 0, false};
    uint64_t consumed;
    view_lines_put_totals(builder, held);
    for (size_t place = 0; place < held->totals.window; place++) {
        if (!view_lines_show_item(builder, held, order[place], &page)) break;
    }
    if (page.shown == 0u && !page.cut) view_lines_put_none(builder, held->answered);
    consumed = (uint64_t)held->answered->offset + page.shown;
    if (page.cut) view_lines_put_not_shown(builder, held->totals.listed > consumed ? held->totals.listed - consumed : 0u, consumed);
}

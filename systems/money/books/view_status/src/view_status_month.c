#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_status/src/view_status_glue.h"

static const words_noun view_status_step_noun = {"step", "steps"};

static bool view_status_settled(uint8_t state) {
    return state == MONTHCHECK_DONE || state == MONTHCHECK_WAIVED;
}

static uint32_t view_status_steps_open(const monthcheck_list *list) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < VIEW_STATUS_ITEMS_COMPUTED; index++) {
        if (!view_status_settled(list->items[index].state)) count++;
    }
    return count;
}

static bool view_status_before_books(const monthcheck_list *list) {
    for (uint32_t index = 0; index < VIEW_STATUS_ITEMS; index++) {
        if (list->items[index].state != MONTHCHECK_BEFORE_BOOKS) return false;
    }
    return true;
}

static void view_status_put_changed(rows *builder, const view_status_subject *subject, const monthend_month_row *row) {
    const char *separator = " ";
    books_month_figures now;
    bool differs[4];
    static const char *const names[4] = {"cash net", "invoices", "receipts", "shift pay"};
    if (subject->scratch->list.changed == 0u || !monthcheck_figures(&subject->reads, subject->scratch->list.month_day, &now)) return;
    differs[0] = now.cash_net_cents != row->figures.cash_net_cents;
    differs[1] = now.invoices_euro_cents != row->figures.invoices_euro_cents;
    differs[2] = now.receipts_cents != row->figures.receipts_cents;
    differs[3] = now.shift_pay_cents != row->figures.shift_pay_cents;
    rows_literal(builder, " Figures changed since:");
    for (size_t index = 0; index < 4u; index++) {
        if (!differs[index]) continue;
        rows_literal(builder, separator);
        rows_literal(builder, names[index]);
        separator = ", ";
    }
    rows_literal(builder, ".");
}

static void view_status_put_closed(rows *builder, const view_status_subject *subject) {
    const monthend_month_row *row = monthend_month_of(subject->reads.months, subject->scratch->list.month_day);
    if (row == NULL) return;
    rows_literal(builder, "closed on ");
    words_put_date(builder, VIEW_STATUS_KEY_DATE, eutime_local_day(row->closed_utc, VIEW_STATUS_UTC_OFFSET_S));
    rows_literal(builder, " ");
    words_put_clock(builder, VIEW_STATUS_KEY_TEXT, row->closed_utc, VIEW_STATUS_UTC_OFFSET_S);
    rows_literal(builder, " by ");
    view_status_put_person(builder, subject->reads.venue, row->closed_by);
    if (row->closes > 1u) {
        rows_literal(builder, " (closed ");
        rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, row->closes);
        rows_literal(builder, " times)");
    }
    rows_literal(builder, ".");
    view_status_put_changed(builder, subject, row);
}

static void view_status_put_open(rows *builder, const view_status_subject *subject) {
    const monthcheck_list *list = &subject->scratch->list;
    if (list->ready != 0u) {
        rows_literal(builder, "open, ready to close.");
        return;
    }
    rows_literal(builder, "open, not ready (");
    words_put_count(builder, VIEW_STATUS_KEY_NUMBER, view_status_steps_open(list), &view_status_step_noun);
    rows_literal(builder, " open");
    if (subject->today < list->close_from_day) {
        rows_literal(builder, "; closing is possible from ");
        words_put_date(builder, VIEW_STATUS_KEY_DATE, list->close_from_day);
    }
    rows_literal(builder, ").");
}

static bool view_status_put_first(rows *builder, const view_status_subject *subject) {
    rows_begin(builder, VIEW_STATUS_SHAPE_LINE);
    rows_literal(builder, "Month ");
    words_put_month(builder, VIEW_STATUS_KEY_DATE, subject->scratch->list.month_day);
    rows_literal(builder, ": ");
    if (view_status_before_books(&subject->scratch->list)) {
        rows_literal(builder, "before the books (the first account opened in ");
        words_put_month(builder, VIEW_STATUS_KEY_DATE, monthcheck_first_month(&subject->reads));
        rows_literal(builder, "); nothing to check.\n");
        return false;
    }
    if (subject->scratch->list.closed != 0u) {
        view_status_put_closed(builder, subject);
    } else {
        view_status_put_open(builder, subject);
    }
    rows_literal(builder, "\n");
    return true;
}

void view_status_fill_status(rows *builder, const void *subject) {
    const view_status_subject *held = subject;
    if (held->listed == 0u) {
        rows_begin(builder, VIEW_STATUS_SHAPE_TEXT);
        rows_literal(builder, "Refused: the checklist could not be computed.\n");
        return;
    }
    if (!view_status_put_first(builder, held)) return;
    for (uint8_t item = 1; item <= VIEW_STATUS_ITEMS; item++) view_status_put_item_line(builder, held, item);
}

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/books/view_status/tests/view_status_model.h"

enum { OFFSET_SECONDS = 7200, SECONDS_PER_DAY = 86400 };

static const int64_t last_utc_second = 7258118399;

static uint32_t steps_open(const monthcheck_list *list) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < 8u; place++) {
        if (list->items[place].state != MONTHCHECK_DONE && list->items[place].state != MONTHCHECK_WAIVED) count++;
    }
    return count;
}

static bool before_books(const monthcheck_list *list) {
    for (uint32_t place = 0; place < 9u; place++) {
        if (list->items[place].state != MONTHCHECK_BEFORE_BOOKS) return false;
    }
    return true;
}

static void clock_text(model_buffer *buffer, int64_t utc) {
    int64_t held = utc < 0 ? 0 : (utc > last_utc_second ? last_utc_second : utc);
    int64_t second = (held + eutime_offset_s(held, OFFSET_SECONDS)) % SECONDS_PER_DAY;
    char shown[6] = {(char)('0' + second / 36000), (char)('0' + second / 3600 % 10), ':', (char)('0' + second % 3600 / 600),
                     (char)('0' + second % 600 / 60), 0};
    model_text(buffer, shown);
}

static void changed_figures(model_buffer *buffer, const model_frame *frame, const monthend_month_row *row) {
    books_month_figures now;
    const char *names[4] = {"cash net", "invoices", "receipts", "shift pay"};
    bool differs[4];
    const char *separator = " ";
    if (frame->list->changed == 0u || !monthcheck_figures(&frame->state->reads, frame->list->month_day, &now)) return;
    differs[0] = now.cash_net_cents != row->figures.cash_net_cents;
    differs[1] = now.invoices_euro_cents != row->figures.invoices_euro_cents;
    differs[2] = now.receipts_cents != row->figures.receipts_cents;
    differs[3] = now.shift_pay_cents != row->figures.shift_pay_cents;
    model_text(buffer, " Figures changed since:");
    for (uint32_t place = 0; place < 4u; place++) {
        if (!differs[place]) continue;
        model_text(buffer, separator);
        model_text(buffer, names[place]);
        separator = ", ";
    }
    model_text(buffer, ".");
}

static void closed_line(model_buffer *buffer, const model_frame *frame) {
    const monthend_month_row *row = monthend_month_of(frame->state->reads.months, frame->list->month_day);
    if (row == NULL) return;
    model_text(buffer, "closed on ");
    view_status_model_date(buffer, eutime_local_day(row->closed_utc, OFFSET_SECONDS));
    model_text(buffer, " ");
    clock_text(buffer, row->closed_utc);
    model_text(buffer, " by ");
    model_person(buffer, frame->state, row->closed_by);
    if (row->closes > 1u) {
        model_text(buffer, " (closed ");
        model_unsigned(buffer, row->closes);
        model_text(buffer, " times)");
    }
    model_text(buffer, ".");
    changed_figures(buffer, frame, row);
}

static void open_line(model_buffer *buffer, const model_frame *frame) {
    uint32_t steps = steps_open(frame->list);
    if (frame->list->ready != 0u) {
        model_text(buffer, "open, ready to close.");
        return;
    }
    model_text(buffer, "open, not ready (");
    model_unsigned(buffer, steps);
    model_text(buffer, steps == 1u ? " step open" : " steps open");
    if (frame->state->today < frame->list->close_from_day) {
        model_text(buffer, "; closing is possible from ");
        view_status_model_date(buffer, frame->list->close_from_day);
    }
    model_text(buffer, ").");
}

void model_status(model_buffer *buffer, const model_frame *frame) {
    model_text(buffer, "Month ");
    model_month(buffer, frame->list->month_day);
    model_text(buffer, ": ");
    if (before_books(frame->list)) {
        model_text(buffer, "before the books (the first account opened in ");
        model_month(buffer, monthcheck_first_month(&frame->state->reads));
        model_text(buffer, "); nothing to check.\n");
        return;
    }
    if (frame->list->closed != 0u) closed_line(buffer, frame);
    else open_line(buffer, frame);
    model_text(buffer, "\n");
    for (uint8_t item = 1; item <= 9u; item++) model_item_line(buffer, frame, item);
}

static void marked_subject(model_buffer *buffer, const model_frame *frame) {
    const books_answered *answered = frame->answered;
    if (answered->mark_subject == 0u) return;
    model_text(buffer, " for ");
    if (answered->checklist_item == BOOKS_ITEM_STATEMENTS) {
        model_account(buffer, frame->state, answered->mark_subject);
        return;
    }
    model_device(buffer, frame->state, answered->mark_subject);
    if (answered->report == BOOKS_REPORT_BOTH) return;
    model_text(buffer, answered->report == BOOKS_REPORT_VAT ? " (vat report)" : " (payments report)");
}

static void item_of_month(model_buffer *buffer, const books_answered *answered) {
    model_item_name(buffer, answered->checklist_item);
    model_text(buffer, " of ");
    model_month(buffer, answered->month_day);
}

static void marked_sentence(model_buffer *buffer, const model_frame *frame) {
    const books_answered *answered = frame->answered;
    if (answered->mark == BOOKS_MARK_CONFIRM) {
        model_text(buffer, "Confirmed ");
        item_of_month(buffer, answered);
    } else if (answered->mark == BOOKS_MARK_WAIVE) {
        model_text(buffer, "Waived ");
        item_of_month(buffer, answered);
        marked_subject(buffer, frame);
        model_text(buffer, ": ");
        model_bytes(buffer, frame->tail, frame->tail_bytes);
    } else {
        model_text(buffer, answered->what == BOOKS_MARK_CONFIRM ? "Withdrew the confirmation of " : "Withdrew the waiver of ");
        item_of_month(buffer, answered);
        marked_subject(buffer, frame);
    }
    model_text(buffer, ".\n");
}

void model_confirm(model_buffer *buffer, const model_frame *frame) {
    const books_answered *answered = frame->answered;
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        view_status_model_refusal(buffer, answered, 0);
        return;
    }
    if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) model_text(buffer, "Unchanged.\n");
    else marked_sentence(buffer, frame);
    if (frame->list != NULL && answered->checklist_item >= 1u && answered->checklist_item <= 9u) {
        model_item_line(buffer, frame, answered->checklist_item);
    }
}

static void figures_line(model_buffer *buffer, const books_month_figures *figures) {
    model_text(buffer, "Figures stored: bank net ");
    model_euro(buffer, figures->bank_net_cents);
    model_text(buffer, "; cash net ");
    model_euro(buffer, figures->cash_net_cents);
    model_text(buffer, "; invoices ");
    model_euro(buffer, figures->invoices_euro_cents);
    model_text(buffer, "; receipts ");
    model_euro(buffer, figures->receipts_cents);
    model_text(buffer, "; fiscal ");
    model_euro(buffer, figures->fiscal_cents);
    model_text(buffer, "; undocumented ");
    model_euro(buffer, figures->undocumented_cents);
    model_text(buffer, "; shift pay ");
    model_euro(buffer, figures->shift_pay_cents);
    model_text(buffer, ".\n");
}

void view_status_model_close(model_buffer *buffer, const model_frame *frame) {
    const books_answered *answered = frame->answered;
    const monthend_month_row *row = monthend_month_of(frame->state->reads.months, answered->month_day);
    if (answered->outcome != BOOKS_OUTCOME_DONE) {
        if (answered->reason == BOOKS_MONTHEND_REJECT_NOT_MARKED) model_not_ready(buffer, answered);
        else view_status_model_refusal(buffer, answered, 1);
        return;
    }
    model_text(buffer, "Closed ");
    model_month(buffer, answered->month_day);
    model_text(buffer, ".\n");
    if (row != NULL) figures_line(buffer, &row->figures);
    model_text(buffer, "Build the package with the pack program, send it, then confirm package_sent.\n");
}

void model_reopen(model_buffer *buffer, const model_frame *frame) {
    const books_answered *answered = frame->answered;
    if (answered->outcome != BOOKS_OUTCOME_DONE) {
        view_status_model_refusal(buffer, answered, 2);
        return;
    }
    model_text(buffer, "Reopened ");
    model_month(buffer, answered->month_day);
    model_text(buffer, " (reopen ");
    model_unsigned(buffer, answered->reopens);
    model_text(buffer, "): ");
    model_bytes(buffer, frame->tail, frame->tail_bytes);
    model_text(buffer, ".\nThe package of ");
    model_month(buffer, answered->month_day);
    model_text(buffer, " is out of date: fix the books, close the month again and send the new package.\n");
}

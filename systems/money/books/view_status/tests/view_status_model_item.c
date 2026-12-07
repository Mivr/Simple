#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/euro/euro.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/books/view_status/tests/view_status_model.h"

enum { OFFSET_SECONDS = 7200 };

static const char *const state_words[] = {"open", "done", "waived", "open", "not yet", "unknown", "before the books"};
static const char *const unknown_modules[] = {"", "bankbook", "fiscal", "invoices", "recon", "recon", "shifts", "monthend", "monthend", "monthend"};

static bool model_waiting(uint8_t state) {
    return state == MONTHCHECK_OPEN || state == MONTHCHECK_NOT_YET;
}

static void model_state_word(model_buffer *buffer, uint8_t item, uint8_t state) {
    model_text(buffer, state < 7u ? state_words[state] : "open");
    if (state != MONTHCHECK_UNKNOWN) return;
    model_text(buffer, " (");
    model_text(buffer, unknown_modules[item]);
    model_text(buffer, " not available)");
}

static void model_local_date(model_buffer *buffer, int64_t utc) {
    view_status_model_date(buffer, eutime_local_day(utc, OFFSET_SECONDS));
}

static void model_confirmed(model_buffer *buffer, const model_frame *frame, uint8_t item) {
    books_monthend_marked key = {.month_day = frame->list->month_day, .item = item};
    const monthend_mark_row *mark = monthend_mark_of(frame->state->reads.months, &key);
    if (item < 7u || mark == NULL || mark->action != BOOKS_MARK_CONFIRM) return;
    model_text(buffer, " (confirmed by ");
    model_person(buffer, frame->state, mark->person);
    model_text(buffer, " on ");
    model_local_date(buffer, mark->decided_utc);
    model_text(buffer, ")");
}

static void model_waiver_for(model_buffer *buffer, const model_state *state, const monthend_mark_row *mark) {
    if (mark->subject == 0u) return;
    model_text(buffer, " for ");
    if (mark->item == BOOKS_ITEM_STATEMENTS) {
        model_account(buffer, state, mark->subject);
        return;
    }
    model_device(buffer, state, mark->subject);
    if (mark->report == BOOKS_REPORT_BOTH) return;
    model_text(buffer, mark->report == BOOKS_REPORT_VAT ? " (vat report)" : " (payments report)");
}

static void model_waiver(model_buffer *buffer, const model_state *state, const monthend_mark_row *mark) {
    const char *stop = memchr(mark->note, 0, sizeof mark->note);
    model_text(buffer, " Waived");
    model_waiver_for(buffer, state, mark);
    model_text(buffer, " by ");
    model_person(buffer, state, mark->person);
    model_text(buffer, " on ");
    model_local_date(buffer, mark->decided_utc);
    model_text(buffer, ": ");
    model_bytes(buffer, mark->note, stop == NULL ? sizeof mark->note : (size_t)(stop - mark->note));
    model_text(buffer, ".");
}

static void model_waivers(model_buffer *buffer, const model_frame *frame, uint8_t item) {
    const monthend_months *months = frame->state->reads.months;
    uint32_t stored = monthend_marks_stored(months);
    for (uint32_t place = 0; place < stored; place++) {
        const monthend_mark_row *mark = &months->marks[place];
        if (mark->month_day == frame->list->month_day && mark->item == item && mark->action == BOOKS_MARK_WAIVE) {
            model_waiver(buffer, frame->state, mark);
        }
    }
}

static void model_hint(model_buffer *buffer, int32_t month_day, uint8_t item) {
    if (item == 7u) {
        model_text(buffer, " Confirm when every paper invoice of ");
        model_month(buffer, month_day);
        model_text(buffer, " is scanned.");
    } else if (item == 8u) {
        model_text(buffer, " Review with pnl view real, then confirm.");
    } else if (item == 9u) {
        model_text(buffer, " Build the package with the pack program, send it, then confirm.");
    }
}

static void model_item_end(model_buffer *buffer, const model_frame *frame, uint8_t item) {
    const monthcheck_item *held = &frame->list->items[item - 1u];
    bool waiting = model_waiting(held->state);
    if (waiting) {
        model_text(buffer, " (target ");
        view_status_model_date(buffer, held->target_day);
        model_text(buffer, ")");
    }
    model_text(buffer, ".");
    if (waiting) model_gap(buffer, frame, held);
    model_waivers(buffer, frame, item);
    if (waiting) model_hint(buffer, frame->list->month_day, item);
    model_text(buffer, "\n");
}

void model_item_line(model_buffer *buffer, const model_frame *frame, uint8_t item) {
    const monthcheck_item *held = &frame->list->items[item - 1u];
    model_unsigned(buffer, item);
    model_text(buffer, " ");
    model_item_name(buffer, item);
    model_text(buffer, ": ");
    if (item == 9u && frame->list->closed == 0u) {
        model_text(buffer, "after closing.\n");
        return;
    }
    model_state_word(buffer, item, held->state);
    if (held->state == MONTHCHECK_DONE) model_confirmed(buffer, frame, item);
    model_item_end(buffer, frame, item);
}

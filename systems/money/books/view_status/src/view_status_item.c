#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_status/src/view_status_glue.h"

enum { STATE_WORDS = 7 };

static const char *const view_status_states[STATE_WORDS] = {"open", "done", "waived", "open", "not yet", "unknown",
                                                           "before the books"};
static const char *const view_status_modules[VIEW_STATUS_ITEMS] = {"bankbook", "fiscal",  "invoices",
                                                                   "recon",    "recon",   "shifts",
                                                                   "monthend", "monthend", "monthend"};

static bool view_status_waiting(uint8_t state) {
    return state == MONTHCHECK_OPEN || state == MONTHCHECK_NOT_YET;
}

static void view_status_put_state(rows *builder, uint8_t item, uint8_t state) {
    rows_literal(builder, state < STATE_WORDS ? view_status_states[state] : "open");
    if (state != MONTHCHECK_UNKNOWN) return;
    rows_literal(builder, " (");
    rows_literal(builder, view_status_modules[item - 1u]);
    rows_literal(builder, " not available)");
}

static void view_status_put_confirmed_by(rows *builder, const view_status_subject *subject, uint8_t item) {
    books_monthend_marked key = {.month_day = subject->scratch->list.month_day, .item = item};
    const monthend_mark_row *mark = monthend_mark_of(subject->reads.months, &key);
    if (item < BOOKS_ITEM_PAPER_INVOICES_SCANNED || mark == NULL || mark->action != BOOKS_MARK_CONFIRM) return;
    rows_literal(builder, " (confirmed by ");
    view_status_put_person(builder, subject->reads.venue, mark->person);
    rows_literal(builder, " on ");
    words_put_date(builder, VIEW_STATUS_KEY_DATE, eutime_local_day(mark->decided_utc, VIEW_STATUS_UTC_OFFSET_S));
    rows_literal(builder, ")");
}

static void view_status_put_waiver_subject(rows *builder, const view_status_subject *subject, const monthend_mark_row *mark) {
    if (mark->subject == 0u) return;
    rows_literal(builder, " for ");
    if (mark->item == BOOKS_ITEM_STATEMENTS) {
        view_status_put_account(builder, subject->reads.bank, mark->subject);
        return;
    }
    view_status_put_device(builder, subject->reads.fiscal, mark->subject);
    if (mark->report == BOOKS_REPORT_BOTH) return;
    rows_literal(builder, " (");
    view_status_put_kind(builder, mark->report);
    rows_literal(builder, " report)");
}

static void view_status_put_waiver(rows *builder, const view_status_subject *subject, const monthend_mark_row *mark) {
    rows_literal(builder, " Waived");
    view_status_put_waiver_subject(builder, subject, mark);
    rows_literal(builder, " by ");
    view_status_put_person(builder, subject->reads.venue, mark->person);
    rows_literal(builder, " on ");
    words_put_date(builder, VIEW_STATUS_KEY_DATE, eutime_local_day(mark->decided_utc, VIEW_STATUS_UTC_OFFSET_S));
    rows_literal(builder, ": ");
    rows_text(builder, VIEW_STATUS_KEY_NOTE, view_status_note_of(mark->note, sizeof mark->note));
    rows_literal(builder, ".");
}

static void view_status_put_waivers(rows *builder, const view_status_subject *subject, uint8_t item) {
    const monthend_months *months = subject->reads.months;
    uint32_t stored = monthend_marks_stored(months);
    for (uint32_t position = 0; position < stored; position++) {
        const monthend_mark_row *mark = &months->marks[position];
        if (mark->month_day != subject->scratch->list.month_day || mark->item != item || mark->action != BOOKS_MARK_WAIVE) continue;
        view_status_put_waiver(builder, subject, mark);
    }
}

static void view_status_put_hint(rows *builder, int32_t month_day, uint8_t item) {
    if (item == BOOKS_ITEM_PAPER_INVOICES_SCANNED) {
        rows_literal(builder, " Confirm when every paper invoice of ");
        words_put_month(builder, VIEW_STATUS_KEY_DATE, month_day);
        rows_literal(builder, " is scanned.");
    } else if (item == BOOKS_ITEM_UNDOCUMENTED_REVIEWED) {
        rows_literal(builder, " Review with pnl view real, then confirm.");
    } else if (item == BOOKS_ITEM_PACKAGE_SENT) {
        rows_literal(builder, " Build the package with the pack program, send it, then confirm.");
    }
}

static void view_status_put_target(rows *builder, const monthcheck_item *held) {
    rows_literal(builder, " (target ");
    words_put_date(builder, VIEW_STATUS_KEY_DATE, held->target_day);
    rows_literal(builder, ")");
}

static void view_status_put_item_tail(rows *builder, const view_status_subject *subject, uint8_t item) {
    const monthcheck_list *list = &subject->scratch->list;
    const monthcheck_item *held = &list->items[item - 1u];
    bool waiting = view_status_waiting(held->state);
    if (waiting) view_status_put_target(builder, held);
    rows_literal(builder, ".");
    if (waiting) view_status_put_gap(builder, subject, held);
    view_status_put_waivers(builder, subject, item);
    if (waiting) view_status_put_hint(builder, list->month_day, item);
    rows_literal(builder, "\n");
}

static void view_status_put_item_head(rows *builder, uint8_t item) {
    rows_begin(builder, VIEW_STATUS_SHAPE_LINE);
    rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, item);
    rows_literal(builder, " ");
    view_status_put_item_name(builder, item);
    rows_literal(builder, ": ");
}

void view_status_put_item_line(rows *builder, const view_status_subject *subject, uint8_t item) {
    const monthcheck_list *list = &subject->scratch->list;
    const monthcheck_item *held = &list->items[item - 1u];
    view_status_put_item_head(builder, item);
    if (item == BOOKS_ITEM_PACKAGE_SENT && list->closed == 0u) {
        rows_literal(builder, "after closing.\n");
        return;
    }
    view_status_put_state(builder, item, held->state);
    if (held->state == MONTHCHECK_DONE) view_status_put_confirmed_by(builder, subject, item);
    view_status_put_item_tail(builder, subject, item);
}

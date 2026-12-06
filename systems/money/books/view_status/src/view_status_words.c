#include <stdint.h>

#include "systems/money/books/view_status/src/view_status_glue.h"

static const char *const view_status_objects[] = {"mark", "close", "reopen"};

static void view_status_put_bad_field(rows *builder, const view_status_refusal *refusal) {
    rows_literal(builder, "the ");
    rows_literal(builder, view_status_objects[refusal->object % 3u]);
    rows_literal(builder, " is not valid (a field outside its limits)");
}

static void view_status_put_not_closed(rows *builder, const view_status_refusal *refusal) {
    words_put_month(builder, VIEW_STATUS_KEY_DATE, refusal->month_day);
    rows_literal(builder, " is not closed");
    if (refusal->object == VIEW_STATUS_OBJECT_MARK) rows_literal(builder, "; package_sent is confirmed after closing");
}

static void view_status_put_month_said(rows *builder, const view_status_refusal *refusal, const char *said) {
    words_put_month(builder, VIEW_STATUS_KEY_DATE, refusal->month_day);
    rows_literal(builder, said);
}

static void view_status_put_too_early(rows *builder, const view_status_refusal *refusal) {
    view_status_put_month_said(builder, refusal, " can be closed from ");
    words_put_date(builder, VIEW_STATUS_KEY_DATE, refusal->ready_day);
}

static void view_status_put_bad_month(rows *builder, const view_status_refusal *refusal) {
    bool before_books = refusal->object == VIEW_STATUS_OBJECT_CLOSE && refusal->ready_day != 0;
    view_status_put_month_said(builder, refusal, before_books ? " is before the books" : " has not started yet");
}

static void view_status_put_not_marked(rows *builder, const view_status_refusal *refusal) {
    view_status_put_item_name(builder, refusal->item);
    rows_literal(builder, " has no confirmation or waiver to withdraw");
}

static bool view_status_put_closing_words(rows *builder, const view_status_refusal *refusal) {
    switch (refusal->reason) {
    case BOOKS_MONTHEND_REJECT_CLOSED:
        view_status_put_month_said(builder, refusal, " is closed; only package_sent can be confirmed");
        return true;
    case BOOKS_MONTHEND_REJECT_NOT_CLOSED: view_status_put_not_closed(builder, refusal); return true;
    case BOOKS_MONTHEND_REJECT_ALREADY: view_status_put_month_said(builder, refusal, " is already closed"); return true;
    case BOOKS_MONTHEND_REJECT_TOO_EARLY: view_status_put_too_early(builder, refusal); return true;
    default: return false;
    }
}

static bool view_status_put_field_words(rows *builder, const view_status_refusal *refusal) {
    switch (refusal->reason) {
    case BOOKS_MONTHEND_REJECT_BAD_FIELD: view_status_put_bad_field(builder, refusal); return true;
    case BOOKS_MONTHEND_REJECT_BAD_MONTH: view_status_put_bad_month(builder, refusal); return true;
    case BOOKS_MONTHEND_REJECT_UNKNOWN: rows_literal(builder, "the account or device is not known"); return true;
    case BOOKS_MONTHEND_REJECT_NOT_MARKED: view_status_put_not_marked(builder, refusal); return true;
    case BOOKS_MONTHEND_REJECT_FULL:
        rows_literal(builder, "the month-end store is full (240 months, 2048 marks or 512 classes)");
        return true;
    default: return false;
    }
}

void view_status_put_words(rows *builder, const view_status_refusal *refusal) {
    if (view_status_put_field_words(builder, refusal) || view_status_put_closing_words(builder, refusal)) return;
    rows_literal(builder, "the change is not valid (reason ");
    rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, refusal->reason);
    rows_literal(builder, ")");
}

static bool view_status_words_hold_semicolon(const view_status_refusal *refusal) {
    if (refusal->reason == BOOKS_MONTHEND_REJECT_NOT_CLOSED) return refusal->object == VIEW_STATUS_OBJECT_MARK;
    return refusal->reason == BOOKS_MONTHEND_REJECT_CLOSED;
}

void view_status_put_refusal(rows *builder, const view_status_refusal *refusal) {
    rows_begin(builder, VIEW_STATUS_SHAPE_TEXT);
    rows_literal(builder, "Refused: ");
    view_status_put_words(builder, refusal);
    rows_literal(builder, view_status_words_hold_semicolon(refusal) ? ". Nothing changed.\n" : "; nothing changed.\n");
}

void view_status_put_not_ready(rows *builder, const view_status_refusal *refusal) {
    const char *separator = ": ";
    rows_begin(builder, VIEW_STATUS_SHAPE_TEXT);
    rows_literal(builder, "Refused: ");
    words_put_month(builder, VIEW_STATUS_KEY_DATE, refusal->month_day);
    rows_literal(builder, " is not ready");
    for (uint32_t index = 0; index < VIEW_STATUS_ITEMS_COMPUTED; index++) {
        if ((refusal->not_ready & (1u << index)) == 0u) continue;
        rows_literal(builder, separator);
        view_status_put_item_name(builder, (uint8_t)(index + 1u));
        separator = ", ";
    }
    rows_literal(builder, ". Nothing changed.\n");
}

view_status_refusal view_status_refusal_of(const books_answered *answered, uint8_t object) {
    return (view_status_refusal){.object = object, .reason = answered->reason, .item = answered->checklist_item,
                                 .month_day = answered->month_day, .ready_day = answered->ready_day,
                                 .not_ready = answered->not_ready};
}

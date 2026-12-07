#include "systems/money/books/view_status/tests/view_status_model.h"

static void bad_field_words(model_buffer *buffer, uint8_t object) {
    const char *objects[] = {"mark", "close", "reopen"};
    model_text(buffer, "the ");
    model_text(buffer, objects[object]);
    model_text(buffer, " is not valid (a field outside its limits)");
}

static void month_words(model_buffer *buffer, const books_answered *answered, const char *words) {
    model_month(buffer, answered->month_day);
    model_text(buffer, words);
}

static void early_words(model_buffer *buffer, const books_answered *answered) {
    month_words(buffer, answered, " can be closed from ");
    view_status_model_date(buffer, answered->ready_day);
}

static void closed_words(model_buffer *buffer, const books_answered *answered, uint8_t object) {
    month_words(buffer, answered, " is not closed");
    if (object == 0u) model_text(buffer, "; package_sent is confirmed after closing");
}

static void not_marked_words(model_buffer *buffer, const books_answered *answered) {
    model_item_name(buffer, answered->checklist_item);
    model_text(buffer, " has no confirmation or waiver to withdraw");
}

static void default_words(model_buffer *buffer, const books_answered *answered) {
    model_text(buffer, "the change is not valid (reason ");
    model_unsigned(buffer, answered->reason);
    model_text(buffer, ")");
}

static void bad_month_words(model_buffer *buffer, const books_answered *answered, uint8_t object) {
    bool before_books = object == 1u && answered->ready_day != 0;
    month_words(buffer, answered, before_books ? " is before the books" : " has not started yet");
}

static void closing_words(model_buffer *buffer, const books_answered *answered, uint8_t object) {
    switch (answered->reason) {
    case BOOKS_MONTHEND_REJECT_CLOSED: month_words(buffer, answered, " is closed; only package_sent can be confirmed"); return;
    case BOOKS_MONTHEND_REJECT_NOT_CLOSED: closed_words(buffer, answered, object); return;
    case BOOKS_MONTHEND_REJECT_ALREADY: month_words(buffer, answered, " is already closed"); return;
    default: early_words(buffer, answered);
    }
}

static void words(model_buffer *buffer, const books_answered *answered, uint8_t object) {
    switch (answered->reason) {
    case BOOKS_MONTHEND_REJECT_BAD_FIELD: bad_field_words(buffer, object); return;
    case BOOKS_MONTHEND_REJECT_BAD_MONTH: bad_month_words(buffer, answered, object); return;
    case BOOKS_MONTHEND_REJECT_UNKNOWN: model_text(buffer, "the account or device is not known"); return;
    case BOOKS_MONTHEND_REJECT_CLOSED:
    case BOOKS_MONTHEND_REJECT_NOT_CLOSED:
    case BOOKS_MONTHEND_REJECT_ALREADY:
    case BOOKS_MONTHEND_REJECT_TOO_EARLY: closing_words(buffer, answered, object); return;
    case BOOKS_MONTHEND_REJECT_NOT_MARKED: not_marked_words(buffer, answered); return;
    case BOOKS_MONTHEND_REJECT_FULL: model_text(buffer, "the month-end store is full (240 months, 2048 marks or 512 classes)"); return;
    default: default_words(buffer, answered);
    }
}

void view_status_model_refusal(model_buffer *buffer, const books_answered *answered, uint8_t object) {
    bool full_stop = answered->reason == BOOKS_MONTHEND_REJECT_CLOSED ||
                     (answered->reason == BOOKS_MONTHEND_REJECT_NOT_CLOSED && object == 0u);
    model_text(buffer, "Refused: ");
    words(buffer, answered, object);
    model_text(buffer, full_stop ? ". Nothing changed.\n" : "; nothing changed.\n");
}

void model_not_ready(model_buffer *buffer, const books_answered *answered) {
    const char *separator = ": ";
    model_text(buffer, "Refused: ");
    model_month(buffer, answered->month_day);
    model_text(buffer, " is not ready");
    for (uint32_t place = 0; place < 8u; place++) {
        if ((answered->not_ready & (1u << place)) == 0u) continue;
        model_text(buffer, separator);
        model_item_name(buffer, (uint8_t)(place + 1u));
        separator = ", ";
    }
    model_text(buffer, ". Nothing changed.\n");
}

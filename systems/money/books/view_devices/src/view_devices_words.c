#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_devices/src/view_devices_glue.h"

static void view_devices_put_month_said(rows *builder, const view_devices_refusal *refusal, const char *said) {
    words_put_month(builder, VIEW_DEVICES_KEY_DATE, refusal->month_day);
    rows_literal(builder, said);
}

static void view_devices_put_report_named(rows *builder, const fiscal_book *book, const view_devices_refusal *refusal) {
    rows_literal(builder, "a person already checked the ");
    rows_literal(builder, view_devices_kind_word(refusal->kind));
    rows_literal(builder, " report (");
    rows_literal(builder, view_devices_source_word(refusal->source));
    rows_literal(builder, ") of ");
    view_devices_put_label(builder, book, refusal->device);
    rows_literal(builder, " for ");
    words_put_month(builder, VIEW_DEVICES_KEY_DATE, refusal->month_day);
    rows_literal(builder, "; give checked true to replace it");
}

static void view_devices_put_object(rows *builder, const view_devices_refusal *refusal) {
    bool device = refusal->object == VIEW_DEVICES_OBJECT_DEVICE;
    rows_literal(builder, device ? "the device" : "the report");
    rows_literal(builder, " is not valid (a field outside its limits)");
}

static void view_devices_put_full(rows *builder, const view_devices_refusal *refusal) {
    if (refusal->object == VIEW_DEVICES_OBJECT_DEVICE) {
        rows_literal(builder, "the list of fiscal devices is full (8)");
    } else {
        rows_literal(builder, "the list of fiscal reports is full (1024)");
    }
}

static void view_devices_put_not_active(rows *builder, const fiscal_book *book, const view_devices_refusal *refusal) {
    view_devices_put_label(builder, book, refusal->device);
    rows_literal(builder, " was not in use in ");
    words_put_month(builder, VIEW_DEVICES_KEY_DATE, refusal->month_day);
}

static void view_devices_put_unknown(rows *builder, const view_devices_refusal *refusal) {
    rows_literal(builder, "device ");
    rows_unsigned(builder, VIEW_DEVICES_KEY_NUMBER, refusal->device);
    rows_literal(builder, " is not known");
}

static bool view_devices_put_fixed_words(rows *builder, const fiscal_book *book, const view_devices_refusal *refusal) {
    switch (refusal->reason) {
    case BOOKS_FISCAL_REJECT_NOT_ACTIVE: view_devices_put_not_active(builder, book, refusal); return true;
    case BOOKS_FISCAL_REJECT_CLOSED: view_devices_put_month_said(builder, refusal, " is closed; reopen it first"); return true;
    case BOOKS_FISCAL_REJECT_FIXED:
        rows_literal(builder, "serial, fiscal memory, vendor, mirror and register cannot change; add the device again "
                              "from the first of a month");
        return true;
    case BOOKS_FISCAL_REJECT_PERSON_DECIDED: view_devices_put_report_named(builder, book, refusal); return true;
    case BOOKS_FISCAL_REJECT_FULL: view_devices_put_full(builder, refusal); return true;
    default: return false;
    }
}

static bool view_devices_put_known_words(rows *builder, const fiscal_book *book, const view_devices_refusal *refusal) {
    switch (refusal->reason) {
    case BOOKS_FISCAL_REJECT_BAD_FIELD: view_devices_put_object(builder, refusal); return true;
    case BOOKS_FISCAL_REJECT_BAD_DATE: rows_literal(builder, "the days, the month or the Z numbers are not valid"); return true;
    case BOOKS_FISCAL_REJECT_BAD_AMOUNT: rows_literal(builder, "a figure is above 100000000 in size"); return true;
    case BOOKS_FISCAL_REJECT_UNKNOWN: view_devices_put_unknown(builder, refusal); return true;
    default: return view_devices_put_fixed_words(builder, book, refusal);
    }
}

void view_devices_put_words(rows *builder, const fiscal_book *book, const view_devices_refusal *refusal) {
    if (view_devices_put_known_words(builder, book, refusal)) return;
    rows_literal(builder, "the change is not valid (reason ");
    rows_unsigned(builder, VIEW_DEVICES_KEY_NUMBER, refusal->reason);
    rows_literal(builder, ")");
}

static bool view_devices_label_holds_semicolon(const fiscal_book *book, uint8_t device) {
    const books_fiscal_device_set *record = fiscal_device(book, device);
    uint8_t length = record == NULL ? 0u : view_devices_held_length(record->label_len, BOOKS_DEVICE_LABEL_MAX);
    for (uint8_t position = 0; position < length; position++) {
        if (record->label[position] == ';') return true;
    }
    return false;
}

static bool view_devices_words_hold_semicolon(const fiscal_book *book, const view_devices_refusal *refusal) {
    switch (refusal->reason) {
    case BOOKS_FISCAL_REJECT_CLOSED:
    case BOOKS_FISCAL_REJECT_FIXED:
    case BOOKS_FISCAL_REJECT_PERSON_DECIDED: return true;
    case BOOKS_FISCAL_REJECT_NOT_ACTIVE: return view_devices_label_holds_semicolon(book, refusal->device);
    default: return false;
    }
}

void view_devices_put_refusal(rows *builder, const fiscal_book *book, const view_devices_refusal *refusal) {
    rows_literal(builder, "Refused: ");
    view_devices_put_words(builder, book, refusal);
    rows_literal(builder, view_devices_words_hold_semicolon(book, refusal) ? ". Nothing changed.\n" : "; nothing changed.\n");
}

void view_devices_fill_text(rows *builder, const void *subject) {
    const view_devices_subject *held = subject;
    rows_begin(builder, VIEW_DEVICES_SHAPE_TEXT);
    rows_text(builder, VIEW_DEVICES_KEY_TEXT, held->text);
    rows_literal(builder, "\n");
}

void view_devices_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_DEVICES_SHAPE_TEXT);
    rows_literal(builder, "the month-end tools are not available.\n");
}

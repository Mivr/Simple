#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/view_lines/src/view_lines_glue.h"

static const char *const view_lines_object_names[] = {"account", "statement", "line", "text"};

static const char view_lines_date_words[] =
    "a date is outside its limits (the days of the statement, at most 400 days, value_date within 7 days)";

static void view_lines_put_bad_field(rows *builder, const view_lines_refusal *refusal) {
    rows_literal(builder, "the ");
    rows_literal(builder, view_lines_object_names[refusal->object & VIEW_LINES_OBJECT_TEXT]);
    rows_literal(builder, " is not valid (a field outside its limits)");
}

static void view_lines_put_full(rows *builder, const view_lines_refusal *refusal) {
    if (refusal->object == VIEW_LINES_OBJECT_ACCOUNT) {
        rows_literal(builder, "the list of accounts is full (16)");
    } else if (refusal->object == VIEW_LINES_OBJECT_STATEMENT) {
        rows_literal(builder, "the list of statements is full (1024)");
    } else {
        rows_literal(builder, "the list of bank lines is full (16384)");
    }
}

static void view_lines_put_changed(rows *builder, const view_lines_refusal *refusal) {
    if (refusal->object != VIEW_LINES_OBJECT_STATEMENT) {
        rows_literal(builder, "a line with this bank_ref is held with other content");
        return;
    }
    rows_literal(builder, "statement ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, refusal->subject);
    rows_literal(builder, " differs; only file_id can be set");
}

static void view_lines_put_has_lines(rows *builder, const view_lines_refusal *refusal) {
    rows_literal(builder, "account ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, refusal->account);
    rows_literal(builder, " has lines or statements outside those days (first ");
    words_put_date(builder, VIEW_LINES_KEY_DATE, refusal->day);
    rows_literal(builder, ")");
}

static void view_lines_put_voided(rows *builder, const view_lines_refusal *refusal) {
    rows_literal(builder, "statement ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, refusal->subject);
    rows_literal(builder, refusal->object == VIEW_LINES_OBJECT_LINE ? " is voided" : " is already voided");
}

static bool view_lines_put_dated(rows *builder, const bankbook_book *book, const view_lines_refusal *refusal) {
    switch (refusal->reason) {
    case BOOKS_BANKBOOK_REJECT_NOT_ACTIVE:
        view_lines_put_label(builder, book, refusal->account);
        rows_literal(builder, " was not active on ");
        words_put_date(builder, VIEW_LINES_KEY_DATE, refusal->day);
        return true;
    case BOOKS_BANKBOOK_REJECT_CLOSED:
        words_put_month(builder, VIEW_LINES_KEY_DATE, refusal->day);
        rows_literal(builder, " is closed; reopen it first");
        return true;
    case BOOKS_BANKBOOK_REJECT_HAS_LINES: view_lines_put_has_lines(builder, refusal); return true;
    default: return false;
    }
}

static bool view_lines_put_shaped(rows *builder, const view_lines_refusal *refusal) {
    switch (refusal->reason) {
    case BOOKS_BANKBOOK_REJECT_BAD_FIELD: view_lines_put_bad_field(builder, refusal); return true;
    case BOOKS_BANKBOOK_REJECT_CHANGED: view_lines_put_changed(builder, refusal); return true;
    case BOOKS_BANKBOOK_REJECT_FULL: view_lines_put_full(builder, refusal); return true;
    case BOOKS_BANKBOOK_REJECT_VOIDED: view_lines_put_voided(builder, refusal); return true;
    default: return false;
    }
}

static const char *view_lines_fixed_words(uint8_t reason) {
    switch (reason) {
    case BOOKS_BANKBOOK_REJECT_BAD_DATE: return view_lines_date_words;
    case BOOKS_BANKBOOK_REJECT_BAD_AMOUNT: return "an amount is 0 or too large";
    case BOOKS_BANKBOOK_REJECT_UNKNOWN: return "the account, statement or line is not known";
    case BOOKS_BANKBOOK_REJECT_FIXED: return "kind, currency and IBAN cannot change; add a new account instead";
    case BOOKS_BANKBOOK_REJECT_TEXTS_FULL: return "the text store of the bank books is full";
    case BOOKS_BANKBOOK_REJECT_TEXT_ORDER: return "a text part came out of order";
    case BOOKS_BANKBOOK_REJECT_TEXT_DONE: return "the text is already complete with other content";
    default: return NULL;
    }
}

void view_lines_put_words(rows *builder, const bankbook_book *book, const view_lines_refusal *refusal) {
    const char *fixed = view_lines_fixed_words(refusal->reason);
    if (view_lines_put_dated(builder, book, refusal) || view_lines_put_shaped(builder, refusal)) return;
    if (fixed != NULL) {
        rows_literal(builder, fixed);
        return;
    }
    rows_literal(builder, "the change is not valid (reason ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, refusal->reason);
    rows_literal(builder, ")");
}

static bool view_lines_label_has_semicolon(const bankbook_book *book, uint32_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    core_str_t label;
    if (held == NULL) return false;
    label = view_lines_label_of(held);
    return label.len > 0u && memchr(label.ptr, ';', label.len) != NULL;
}

static bool view_lines_words_hold_semicolon(const bankbook_book *book, const view_lines_refusal *refusal) {
    if (refusal->reason == BOOKS_BANKBOOK_REJECT_NOT_ACTIVE) return view_lines_label_has_semicolon(book, refusal->account);
    if (refusal->reason == BOOKS_BANKBOOK_REJECT_CHANGED) return refusal->object == VIEW_LINES_OBJECT_STATEMENT;
    return refusal->reason == BOOKS_BANKBOOK_REJECT_CLOSED || refusal->reason == BOOKS_BANKBOOK_REJECT_FIXED;
}

void view_lines_put_refusal(rows *builder, const bankbook_book *book, const view_lines_refusal *refusal) {
    rows_literal(builder, "Refused: ");
    view_lines_put_words(builder, book, refusal);
    rows_literal(builder, view_lines_words_hold_semicolon(book, refusal) ? ". Nothing changed.\n" : "; nothing changed.\n");
}

void view_lines_put_not_recorded(rows *builder, const char *done) {
    rows_literal(builder, "Not ");
    rows_literal(builder, done);
    rows_literal(builder, ": the change could not be recorded.\n");
}

void view_lines_fill_text(rows *builder, const void *subject) {
    const view_lines_subject *held = subject;
    rows_begin(builder, VIEW_LINES_SHAPE_TEXT);
    rows_text(builder, VIEW_LINES_KEY_TEXT, held->text);
    rows_literal(builder, "\n");
}

void view_lines_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_LINES_SHAPE_TEXT);
    rows_literal(builder, "the bank books are not available.\n");
}

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_write/src/view_cash_write_glue.h"

static void view_cash_write_put_full(rows *builder, const view_cash_write_subject *subject) {
    money_ledger_shared_space space = {0};
    if (money_ledger_shared_space_of(subject->ledger, &space) && space.counts_free == 0u) {
        rows_literal(builder, "Refused: the list of cash counts is full (");
        rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, LEDGER_SHARED_COUNTS_CAP);
        rows_literal(builder, "); nothing changed.\n");
        return;
    }
    rows_literal(builder, "Refused: the cash ledger is full (");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, LEDGER_SHARED_ENTRIES_CAP);
    rows_literal(builder, " entries), so the difference cannot be booked; record the count with book_difference false. "
                          "Nothing changed.\n");
}

static uint64_t view_cash_write_difference_size(const view_cash_write_subject *subject) {
    int64_t balance = money_ledger_shared_balance(subject->ledger);
    return view_cash_write_magnitude((int64_t)subject->answered->counted_cents - balance);
}

static void view_cash_write_put_too_large(rows *builder, uint64_t size) {
    rows_literal(builder, "Refused: the difference (");
    rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, (int64_t)size);
    rows_literal(builder, ") is larger than one entry may be (20000.00); record the count with book_difference false. "
                          "Nothing changed.\n");
}

static void view_cash_write_put_not_last(rows *builder, const view_cash_write_subject *subject) {
    rows_literal(builder, "Refused: the cash ledger already has lines for a later night (up to ");
    words_put_date(builder, VIEW_CASH_WRITE_KEY_DAY, money_ledger_shared_last_night_not_voided(subject->ledger));
    rows_literal(builder, "); a count can only go at the end. Nothing changed.\n");
}

static bool view_cash_write_settles_too_much(const view_cash_write_subject *subject) {
    const money_answered_cash_write *answered = subject->answered;
    if (answered->reason != VIEW_CASH_WRITE_REASON_BAD_AMOUNT) return false;
    if ((answered->flags & LEDGER_SHARED_COUNT_SETTLE) == 0u) return false;
    return view_cash_write_difference_size(subject) > VIEW_CASH_WRITE_ENTRY_MAX_CENTS;
}

void view_cash_write_fill_refused_count(rows *builder, const void *subject) {
    const view_cash_write_subject *view_subject = subject;
    uint8_t reason = view_subject->answered->reason;
    rows_begin(builder, VIEW_CASH_WRITE_SHAPE_HEAD);
    if (reason == VIEW_CASH_WRITE_REASON_COUNT_NOT_LAST) {
        view_cash_write_put_not_last(builder, view_subject);
    } else if (reason == VIEW_CASH_WRITE_REASON_FULL) {
        view_cash_write_put_full(builder, view_subject);
    } else if (view_cash_write_settles_too_much(view_subject)) {
        view_cash_write_put_too_large(builder, view_cash_write_difference_size(view_subject));
    } else if (reason == VIEW_CASH_WRITE_REASON_TEXTS_FULL) {
        view_cash_write_put_texts_full(builder, "record the count without a note.");
    } else {
        view_cash_write_put_other(builder, "count", reason);
    }
}

static void view_cash_write_put_settlement(rows *builder, const view_cash_write_subject *subject,
                                           const money_ledger_shared_count_view *figures) {
    const money_ledger_shared_count *count = money_ledger_shared_count_of(subject->ledger, figures->count);
    const money_ledger_shared_record *correction = NULL;
    if (count != NULL) correction = money_ledger_shared_entry(subject->ledger, count->correction_entry);
    if (correction != NULL) {
        rows_literal(builder, "Booked the difference as correction entry ");
        rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, count->correction_entry);
        rows_literal(builder, ": ");
        view_cash_write_put_direction(builder, correction->direction);
        rows_literal(builder, " ");
        rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, correction->amount_cents);
        rows_literal(builder, "; the book now follows the count.\n");
    } else if (figures->difference_cents == 0) {
        rows_literal(builder, "The count matches the book; nothing to book.\n");
    } else {
        rows_literal(builder, "The difference was not booked; the book stays at ");
        rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, figures->book_cents);
        rows_literal(builder, ".\n");
    }
}

void view_cash_write_fill_recorded(rows *builder, const void *subject) {
    const view_cash_write_subject *view_subject = subject;
    uint32_t number = view_subject->answered->subject;
    money_ledger_shared_count_view view;
    rows_begin(builder, VIEW_CASH_WRITE_SHAPE_HEAD);
    rows_literal(builder, "Recorded count ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, number);
    rows_literal(builder, ".\n");
    if (money_ledger_shared_count_view_of(view_subject->ledger, number, &view)) {
        view_cash_write_put_count_line(builder, view_subject, &view);
        rows_literal(builder, "\n");
        view_cash_write_put_settlement(builder, view_subject, &view);
    }
    view_cash_write_put_note_warning(builder, money_ledger_shared_count_note_missing(view_subject->ledger, number));
    view_cash_write_put_balance_now(builder, view_subject);
    view_cash_write_put_nearly_full(builder, view_subject);
}

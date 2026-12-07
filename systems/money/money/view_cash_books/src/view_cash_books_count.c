#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_books/src/view_cash_books_glue.h"

enum { CENTS_PER_EURO = 100 };

typedef struct view_cash_books_counted {
    const view_cash_books_subject *subject;
    const money_ledger_shared_count *count;
    const money_ledger_shared_count_view *figures;
} view_cash_books_counted;

static void view_cash_books_put_count_head(rows *builder, int32_t night, uint32_t number) {
    rows_begin(builder, VIEW_CASH_BOOKS_SHAPE_LINE);
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, night);
    rows_literal(builder, " count ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_ID, number);
    rows_literal(builder, ": ");
}

static void view_cash_books_put_piece(rows *builder, bool *first, uint32_t pieces, int32_t cents) {
    if (!*first) rows_literal(builder, " + ");
    *first = false;
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_NUMBER, pieces);
    rows_literal(builder, "x");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, (uint64_t)cents / CENTS_PER_EURO);
}

void view_cash_books_put_pieces(rows *builder, const money_ledger_shared_count *count) {
    bool first = true;
    for (size_t slot = 0; slot < LEDGER_SHARED_DENOMINATIONS; slot++) {
        if (count->pieces[slot] != 0) {
            view_cash_books_put_piece(builder, &first, count->pieces[slot], money_ledger_shared_denomination_cents[slot]);
        }
    }
    if (count->coins_cents <= 0 && !first) return;
    if (!first) rows_literal(builder, " + ");
    rows_literal(builder, "coins ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, count->coins_cents);
}

static void view_cash_books_put_counted(rows *builder, const view_cash_books_counted *line) {
    rows_literal(builder, "counted ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, line->count->counted_cents);
    if ((line->count->flags & LEDGER_SHARED_COUNT_HAS_PIECES) != 0) {
        rows_literal(builder, " = ");
        view_cash_books_put_pieces(builder, line->count);
    }
    rows_literal(builder, " | book ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE, line->figures->book_cents);
    rows_literal(builder, " | difference ");
    words_put_signed(builder, VIEW_CASH_BOOKS_KEY_DIFFERENCE, line->figures->difference_cents);
    rows_literal(builder, " (");
    view_cash_books_put_verdict(builder, line->figures->difference_cents);
    rows_literal(builder, ")");
}

static void view_cash_books_put_count_recorded(rows *builder, const view_cash_books_counted *line) {
    const money_ledger_shared_count *count = line->count;
    rows_literal(builder, " | ");
    if ((count->flags & LEDGER_SHARED_COUNT_IMPORTED) != 0) {
        rows_literal(builder, "imported (row ");
        words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, count->night);
        rows_literal(builder, " #");
        rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_ID, count->import_key);
        rows_literal(builder, ")");
        return;
    }
    rows_literal(builder, "by ");
    view_cash_books_put_person(builder, line->subject->venue, count->recorded_by);
    rows_literal(builder, " ");
    words_put_time(builder, VIEW_CASH_BOOKS_KEY_TIME, view_cash_books_clamped_moment(count->counted_utc), VIEW_CASH_BOOKS_UTC_OFFSET_S);
}

static void view_cash_books_put_count_extras(rows *builder, const view_cash_books_counted *line) {
    const money_ledger_shared_record *correction = money_ledger_shared_entry(line->subject->ledger, line->count->correction_entry);
    if ((line->count->flags & LEDGER_SHARED_COUNT_PROVISIONAL) != 0) rows_literal(builder, " | provisional");
    if (line->count->book_cents != line->figures->book_cents) {
        rows_literal(builder, " | the book said ");
        rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE, line->count->book_cents);
        rows_literal(builder, " when counted");
    }
    if (correction == NULL) return;
    view_cash_books_put_reference(builder, " | difference booked as entry ", line->count->correction_entry);
    if ((correction->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) rows_literal(builder, " (voided)");
}

void view_cash_books_put_count_line(rows *builder, const view_cash_books_subject *subject,
                                    const money_ledger_shared_count_view *figures) {
    const money_ledger_shared_ledger *ledger = subject->ledger;
    view_cash_books_counted line = {.subject = subject, .count = money_ledger_shared_count_of(ledger, figures->count), .figures = figures};
    view_cash_books_note note = {.text = money_ledger_shared_count_note(ledger, figures->count),
                                 .missing = money_ledger_shared_count_note_missing(ledger, figures->count),
                                 .complete = money_ledger_shared_count_note_complete(ledger, figures->count)};
    if (line.count == NULL) return;
    view_cash_books_put_count_head(builder, line.count->night, figures->count);
    view_cash_books_put_counted(builder, &line);
    view_cash_books_put_count_recorded(builder, &line);
    view_cash_books_put_count_extras(builder, &line);
    view_cash_books_put_note(builder, &note);
}

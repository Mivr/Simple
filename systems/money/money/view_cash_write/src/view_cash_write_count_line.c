#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_write/src/view_cash_write_glue.h"

static void view_cash_write_put_piece(rows *builder, bool *first, uint16_t pieces, int32_t cents) {
    if (!*first) rows_literal(builder, " + ");
    *first = false;
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, pieces);
    rows_literal(builder, "x");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, cents > 0 ? (uint64_t)cents / VIEW_CASH_WRITE_CENTS_PER_EURO : 0u);
}

static void view_cash_write_put_pieces(rows *builder, const money_ledger_shared_count *count) {
    bool first = true;
    for (size_t slot = 0; slot < LEDGER_SHARED_DENOMINATIONS; slot++) {
        if (count->pieces[slot] == 0u) continue;
        view_cash_write_put_piece(builder, &first, count->pieces[slot], money_ledger_shared_denomination_cents[slot]);
    }
    if (count->coins_cents <= 0 && !first) return;
    if (!first) rows_literal(builder, " + ");
    rows_literal(builder, "coins ");
    rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, count->coins_cents);
}

static void view_cash_write_put_counted(rows *builder, const money_ledger_shared_count *count,
                                        const money_ledger_shared_count_view *figures) {
    rows_literal(builder, "counted ");
    rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, count->counted_cents);
    if ((count->flags & LEDGER_SHARED_COUNT_HAS_PIECES) != 0u) {
        rows_literal(builder, " = ");
        view_cash_write_put_pieces(builder, count);
    }
    rows_literal(builder, " | book ");
    rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, figures->book_cents);
    rows_literal(builder, " | difference ");
    words_put_signed(builder, VIEW_CASH_WRITE_KEY_MONEY, figures->difference_cents);
    rows_literal(builder, " (");
    view_cash_write_put_verdict(builder, figures->difference_cents);
    rows_literal(builder, ")");
}

static void view_cash_write_put_recorded(rows *builder, const view_cash_write_subject *subject,
                                         const money_ledger_shared_count *count) {
    rows_literal(builder, " | ");
    if ((count->flags & LEDGER_SHARED_COUNT_IMPORTED) != 0u) {
        rows_literal(builder, "imported (row ");
        words_put_date(builder, VIEW_CASH_WRITE_KEY_DAY, count->night);
        rows_literal(builder, " #");
        rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, count->import_key);
        rows_literal(builder, ")");
        return;
    }
    rows_literal(builder, "by ");
    view_cash_write_put_person(builder, subject, count->recorded_by);
    rows_literal(builder, " ");
    words_put_time(builder, VIEW_CASH_WRITE_KEY_TIME, view_cash_write_clamped_utc(count->counted_utc), VIEW_CASH_WRITE_UTC_OFFSET_S);
}

static void view_cash_write_put_extras(rows *builder, const view_cash_write_subject *subject,
                                       const money_ledger_shared_count *count,
                                       const money_ledger_shared_count_view *figures) {
    const money_ledger_shared_record *correction = money_ledger_shared_entry(subject->ledger, count->correction_entry);
    if ((count->flags & LEDGER_SHARED_COUNT_PROVISIONAL) != 0u) rows_literal(builder, " | provisional");
    if (count->book_cents != figures->book_cents) {
        rows_literal(builder, " | the book said ");
        rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, count->book_cents);
        rows_literal(builder, " when counted");
    }
    if (correction == NULL) return;
    view_cash_write_put_reference(builder, " | difference booked as entry ", count->correction_entry);
    if ((correction->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u) rows_literal(builder, " (voided)");
}

static void view_cash_write_put_count_note(rows *builder, const view_cash_write_subject *subject, uint32_t number) {
    const money_ledger_shared_ledger *ledger = subject->ledger;
    if (money_ledger_shared_count_note_missing(ledger, number)) {
        rows_literal(builder, " | note incomplete");
    } else if (money_ledger_shared_count_note_complete(ledger, number)) {
        rows_literal(builder, " | note: ");
        rows_text(builder, VIEW_CASH_WRITE_KEY_TEXT, money_ledger_shared_count_note(ledger, number));
    }
}

void view_cash_write_put_count_line(rows *builder, const view_cash_write_subject *subject,
                                    const money_ledger_shared_count_view *figures) {
    const money_ledger_shared_count *count = money_ledger_shared_count_of(subject->ledger, figures->count);
    if (count == NULL) return;
    words_put_date(builder, VIEW_CASH_WRITE_KEY_DAY, count->night);
    rows_literal(builder, " count ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, figures->count);
    rows_literal(builder, ": ");
    view_cash_write_put_counted(builder, count, figures);
    view_cash_write_put_recorded(builder, subject, count);
    view_cash_write_put_extras(builder, subject, count, figures);
    view_cash_write_put_count_note(builder, subject, figures->count);
}

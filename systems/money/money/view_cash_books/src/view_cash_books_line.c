#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_books/src/view_cash_books_glue.h"

typedef struct view_cash_books_entry {
    const view_cash_books_subject *subject;
    const money_ledger_shared_record *record;
    uint32_t entry;
    int64_t balance;
} view_cash_books_entry;

static void view_cash_books_put_entry_head(rows *builder, int32_t night, const char *what, uint32_t number) {
    rows_begin(builder, VIEW_CASH_BOOKS_SHAPE_LINE);
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, night);
    rows_literal(builder, what);
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_ID, number);
    rows_literal(builder, ": ");
}

static void view_cash_books_put_till_name(rows *builder, uint8_t till) {
    if (till == LEDGER_SHARED_TILL_NONE) return;
    rows_literal(builder, " | till ");
    if (till == LEDGER_SHARED_TILL_DOOR) rows_literal(builder, "door");
    if (till == LEDGER_SHARED_TILL_BAR) rows_literal(builder, "bar");
    if (till == LEDGER_SHARED_TILL_BOTH) rows_literal(builder, "both registers (POS)");
}

static void view_cash_books_put_movement(rows *builder, const view_cash_books_entry *line) {
    const money_ledger_shared_record *record = line->record;
    core_str_t counterparty = money_ledger_shared_counterparty(line->subject->ledger, line->entry);
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) rows_literal(builder, "VOIDED, was ");
    view_cash_books_put_direction(builder, record->direction);
    rows_literal(builder, " ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, record->amount_cents);
    rows_literal(builder, " | ");
    rows_text(builder, VIEW_CASH_BOOKS_KEY_KIND, money_ledger_shared_kind_name(record->kind));
    rows_literal(builder, "/");
    rows_text(builder, VIEW_CASH_BOOKS_KEY_CATEGORY, money_ledger_shared_category_name(record->category));
    view_cash_books_put_till_name(builder, record->till);
    rows_literal(builder, " | ");
    if (counterparty.len == 0) rows_literal(builder, "(none)");
    else rows_text(builder, VIEW_CASH_BOOKS_KEY_PARTY, counterparty);
    rows_literal(builder, " | balance ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE, line->balance);
}

static void view_cash_books_put_imported_row(rows *builder, int32_t night, uint32_t import_key) {
    rows_literal(builder, "imported (row ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, night);
    rows_literal(builder, " #");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_ID, import_key);
    rows_literal(builder, ")");
}

static void view_cash_books_put_entry_recorded(rows *builder, const view_cash_books_entry *line) {
    const money_ledger_shared_record *record = line->record;
    rows_literal(builder, " | ");
    if ((record->flags & LEDGER_SHARED_FLAG_IMPORTED) == 0) {
        rows_literal(builder, "by ");
        view_cash_books_put_person(builder, line->subject->venue, record->recorded_by);
        rows_literal(builder, " ");
        words_put_time(builder, VIEW_CASH_BOOKS_KEY_TIME, view_cash_books_clamped_moment(record->recorded_utc), VIEW_CASH_BOOKS_UTC_OFFSET_S);
    } else if ((record->flags & LEDGER_SHARED_FLAG_FROM_COUNT) != 0) {
        rows_literal(builder, "imported");
    } else if (record->kind == LEDGER_SHARED_KIND_OPENING) {
        rows_literal(builder, "imported (opening balance)");
    } else {
        view_cash_books_put_imported_row(builder, record->night, record->import_key);
    }
}

static void view_cash_books_put_voided(rows *builder, const view_cash_books_entry *line) {
    const money_ledger_shared_ledger *ledger = line->subject->ledger;
    const money_ledger_shared_void *voided = money_ledger_shared_void_of(ledger, line->entry);
    if (voided == NULL) return;
    rows_literal(builder, " | voided by ");
    view_cash_books_put_person(builder, line->subject->venue, voided->voided_by);
    rows_literal(builder, " ");
    words_put_time(builder, VIEW_CASH_BOOKS_KEY_TIME, view_cash_books_clamped_moment(voided->voided_utc), VIEW_CASH_BOOKS_UTC_OFFSET_S);
    rows_literal(builder, ": ");
    rows_text(builder, VIEW_CASH_BOOKS_KEY_REASON, money_ledger_shared_void_reason(ledger, line->entry));
    view_cash_books_put_reference(builder, "; replaced by entry ", voided->replaced_by);
}

static void view_cash_books_put_entry_note(rows *builder, const money_ledger_shared_ledger *ledger, uint32_t entry) {
    view_cash_books_note note = {.text = money_ledger_shared_note(ledger, entry),
                                 .missing = money_ledger_shared_note_missing(ledger, entry),
                                 .complete = money_ledger_shared_note_complete(ledger, entry)};
    view_cash_books_put_note(builder, &note);
}

void view_cash_books_put_entry_line(rows *builder, const view_cash_books_subject *subject, const money_ledger_shared_view *row) {
    view_cash_books_entry line = {.subject = subject, .record = money_ledger_shared_entry(subject->ledger, row->entry),
                                  .entry = row->entry, .balance = row->balance_cents};
    if (line.record == NULL) return;
    view_cash_books_put_entry_head(builder, line.record->night, " entry ", row->entry);
    view_cash_books_put_movement(builder, &line);
    view_cash_books_put_entry_recorded(builder, &line);
    if ((line.record->flags & LEDGER_SHARED_FLAG_PROVISIONAL) != 0) rows_literal(builder, " | provisional");
    view_cash_books_put_reference(builder, " | replaces entry ", money_ledger_shared_replaced_entry(subject->ledger, row->entry));
    view_cash_books_put_reference(builder, " | correction of count ", money_ledger_shared_corrected_count(subject->ledger, row->entry));
    view_cash_books_put_voided(builder, &line);
    view_cash_books_put_entry_note(builder, subject->ledger, row->entry);
    rows_literal(builder, "\n");
}

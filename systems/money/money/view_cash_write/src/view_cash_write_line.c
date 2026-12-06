#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_write/src/view_cash_write_glue.h"

static void view_cash_write_put_head(rows *builder, int32_t night, const char *what, uint32_t identifier) {
    words_put_date(builder, VIEW_CASH_WRITE_KEY_DAY, night);
    rows_literal(builder, what);
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, identifier);
    rows_literal(builder, ": ");
}

static void view_cash_write_put_till(rows *builder, uint8_t till) {
    if (till == LEDGER_SHARED_TILL_NONE) return;
    rows_literal(builder, " | till ");
    if (till == LEDGER_SHARED_TILL_DOOR) rows_literal(builder, "door");
    if (till == LEDGER_SHARED_TILL_BAR) rows_literal(builder, "bar");
    if (till == LEDGER_SHARED_TILL_BOTH) rows_literal(builder, "both registers (POS)");
}

static void view_cash_write_put_movement(rows *builder, const view_cash_write_subject *subject, uint32_t entry,
                                         const money_ledger_shared_record *record) {
    core_str_t counterparty = money_ledger_shared_counterparty(subject->ledger, entry);
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u) rows_literal(builder, "VOIDED, was ");
    view_cash_write_put_direction(builder, record->direction);
    rows_literal(builder, " ");
    rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, record->amount_cents);
    rows_literal(builder, " | ");
    rows_text(builder, VIEW_CASH_WRITE_KEY_NAME, money_ledger_shared_kind_name(record->kind));
    rows_literal(builder, "/");
    rows_text(builder, VIEW_CASH_WRITE_KEY_NAME, money_ledger_shared_category_name(record->category));
    view_cash_write_put_till(builder, record->till);
    rows_literal(builder, " | ");
    if (counterparty.len == 0u) rows_literal(builder, "(none)");
    rows_text(builder, VIEW_CASH_WRITE_KEY_TEXT, counterparty);
}

static void view_cash_write_put_imported_row(rows *builder, int32_t night, uint32_t import_key) {
    rows_literal(builder, "imported (row ");
    words_put_date(builder, VIEW_CASH_WRITE_KEY_DAY, night);
    rows_literal(builder, " #");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, import_key);
    rows_literal(builder, ")");
}

static void view_cash_write_put_entry_recorded(rows *builder, const view_cash_write_subject *subject,
                                               const money_ledger_shared_record *record) {
    rows_literal(builder, " | ");
    if ((record->flags & LEDGER_SHARED_FLAG_IMPORTED) == 0u) {
        rows_literal(builder, "by ");
        view_cash_write_put_person(builder, subject, record->recorded_by);
        rows_literal(builder, " ");
        words_put_time(builder, VIEW_CASH_WRITE_KEY_TIME, view_cash_write_clamped_utc(record->recorded_utc), VIEW_CASH_WRITE_UTC_OFFSET_S);
    } else if ((record->flags & LEDGER_SHARED_FLAG_FROM_COUNT) != 0u) {
        rows_literal(builder, "imported");
    } else if (record->kind == LEDGER_SHARED_KIND_OPENING) {
        rows_literal(builder, "imported (opening balance)");
    } else {
        view_cash_write_put_imported_row(builder, record->night, record->import_key);
    }
}

static void view_cash_write_put_voided(rows *builder, const view_cash_write_subject *subject, uint32_t entry) {
    const money_ledger_shared_void *voided = money_ledger_shared_void_of(subject->ledger, entry);
    if (voided == NULL) return;
    rows_literal(builder, " | voided by ");
    view_cash_write_put_person(builder, subject, voided->voided_by);
    rows_literal(builder, " ");
    words_put_time(builder, VIEW_CASH_WRITE_KEY_TIME, view_cash_write_clamped_utc(voided->voided_utc), VIEW_CASH_WRITE_UTC_OFFSET_S);
    rows_literal(builder, ": ");
    rows_text(builder, VIEW_CASH_WRITE_KEY_TEXT, money_ledger_shared_void_reason(subject->ledger, entry));
    view_cash_write_put_reference(builder, "; replaced by entry ", voided->replaced_by);
}

static void view_cash_write_put_note(rows *builder, bool missing, bool complete, core_str_t note) {
    if (missing) {
        rows_literal(builder, " | note incomplete");
    } else if (complete) {
        rows_literal(builder, " | note: ");
        rows_text(builder, VIEW_CASH_WRITE_KEY_TEXT, note);
    }
}

void view_cash_write_put_entry_line(rows *builder, const view_cash_write_subject *subject, uint32_t entry) {
    const money_ledger_shared_ledger *ledger = subject->ledger;
    const money_ledger_shared_record *record = money_ledger_shared_entry(ledger, entry);
    money_ledger_shared_view row = {0};
    if (record == NULL || !view_cash_write_entry_row(subject, entry, &row)) return;
    view_cash_write_put_head(builder, record->night, " entry ", entry);
    view_cash_write_put_movement(builder, subject, entry, record);
    rows_literal(builder, " | balance ");
    rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, row.balance_cents);
    view_cash_write_put_entry_recorded(builder, subject, record);
    if ((record->flags & LEDGER_SHARED_FLAG_PROVISIONAL) != 0u) rows_literal(builder, " | provisional");
    view_cash_write_put_reference(builder, " | replaces entry ", money_ledger_shared_replaced_entry(ledger, entry));
    view_cash_write_put_reference(builder, " | correction of count ", money_ledger_shared_corrected_count(ledger, entry));
    view_cash_write_put_voided(builder, subject, entry);
    view_cash_write_put_note(builder, money_ledger_shared_note_missing(ledger, entry),
                             money_ledger_shared_note_complete(ledger, entry), money_ledger_shared_note(ledger, entry));
    rows_literal(builder, "\n");
}

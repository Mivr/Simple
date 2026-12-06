#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_write/src/view_cash_write_glue.h"

static void view_cash_write_put_before_count(rows *builder, const view_cash_write_subject *subject) {
    int32_t night = subject->answered->night;
    uint32_t number = view_cash_write_first_count_after_night(subject, night);
    const money_ledger_shared_count *count = money_ledger_shared_count_of(subject->ledger, number);
    rows_literal(builder, "Refused: an entry for night ");
    words_put_date(builder, VIEW_CASH_WRITE_KEY_DAY, night);
    rows_literal(builder, " would come before count ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, number);
    rows_literal(builder, " of ");
    words_put_date(builder, VIEW_CASH_WRITE_KEY_DAY, count == NULL ? night : count->night);
    rows_literal(builder, " and change its difference; give before_count true if that is intended. Nothing changed.\n");
}

static void view_cash_write_put_replacement(rows *builder, const view_cash_write_subject *subject) {
    uint32_t replaces = subject->answered->replaces;
    const money_ledger_shared_void *voided = money_ledger_shared_void_of(subject->ledger, replaces);
    rows_literal(builder, "Refused: entry ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, replaces);
    if (subject->answered->reason == VIEW_CASH_WRITE_REASON_NOT_VOIDED) {
        rows_literal(builder, " is not voided; void it first with void_cash_entry. Nothing changed.\n");
        return;
    }
    rows_literal(builder, " was already replaced by entry ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, voided == NULL ? 0u : voided->replaced_by);
    rows_literal(builder, ". Nothing changed.\n");
}

static void view_cash_write_put_full(rows *builder) {
    rows_literal(builder, "Refused: the cash ledger is full (");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, LEDGER_SHARED_ENTRIES_CAP);
    rows_literal(builder, " entries); nothing changed.\n");
}

void view_cash_write_fill_refused_add(rows *builder, const void *subject) {
    const view_cash_write_subject *view_subject = subject;
    uint8_t reason = view_subject->answered->reason;
    rows_begin(builder, VIEW_CASH_WRITE_SHAPE_HEAD);
    if (reason == VIEW_CASH_WRITE_REASON_BEFORE_COUNT) {
        view_cash_write_put_before_count(builder, view_subject);
    } else if (reason == VIEW_CASH_WRITE_REASON_NOT_VOIDED || reason == VIEW_CASH_WRITE_REASON_ALREADY_REPLACED) {
        view_cash_write_put_replacement(builder, view_subject);
    } else if (reason == VIEW_CASH_WRITE_REASON_NOT_EMPTY) {
        rows_literal(builder, "Refused: an opening balance can only be the first line of an empty cash ledger. "
                              "Nothing changed.\n");
    } else if (reason == VIEW_CASH_WRITE_REASON_FULL) {
        view_cash_write_put_full(builder);
    } else if (reason == VIEW_CASH_WRITE_REASON_TEXTS_FULL) {
        view_cash_write_put_texts_full(builder, "give a shorter note or counterparty.");
    } else {
        view_cash_write_put_other(builder, "entry", reason);
    }
}

void view_cash_write_fill_added(rows *builder, const void *subject) {
    const view_cash_write_subject *view_subject = subject;
    const money_answered_cash_write *answered = view_subject->answered;
    rows_begin(builder, VIEW_CASH_WRITE_SHAPE_HEAD);
    rows_literal(builder, "Added entry ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, answered->subject);
    if (answered->replaces != 0u) {
        rows_literal(builder, "; it replaces voided entry ");
        rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, answered->replaces);
    }
    rows_literal(builder, ".\n");
    view_cash_write_put_entry_after(builder, view_subject, answered->subject);
}

static void view_cash_write_put_booked(rows *builder, const view_cash_write_subject *subject,
                                       const money_ledger_shared_record *record) {
    rows_literal(builder, "Booked entry ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, subject->answered->subject);
    rows_literal(builder, ": in ");
    rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, record->amount_cents);
    rows_literal(builder, " from the POS cash of night ");
    words_put_date(builder, VIEW_CASH_WRITE_KEY_DAY, record->night);
    rows_literal(builder, " (");
    view_cash_write_put_weekday(builder, record->night);
    rows_literal(builder, ").\n");
    if (money_sales_shared_night_final(subject->sales, record->night)) return;
    rows_literal(builder, "The night is not final yet: receipts taken in up to ");
    words_put_time(builder, VIEW_CASH_WRITE_KEY_TIME, view_cash_write_clamped_utc(money_sales_shared_taken_up_to(subject->sales)),
                   VIEW_CASH_WRITE_UTC_OFFSET_S);
    rows_literal(builder, "; later receipts are not included.\n");
}

void view_cash_write_fill_booked(rows *builder, const void *subject) {
    const view_cash_write_subject *view_subject = subject;
    uint32_t entry = view_subject->answered->subject;
    const money_ledger_shared_record *record = money_ledger_shared_entry(view_subject->ledger, entry);
    rows_begin(builder, VIEW_CASH_WRITE_SHAPE_HEAD);
    if (record == NULL) return;
    view_cash_write_put_booked(builder, view_subject, record);
    view_cash_write_put_entry_after(builder, view_subject, entry);
}

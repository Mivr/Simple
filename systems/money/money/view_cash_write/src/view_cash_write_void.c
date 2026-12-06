#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_write/src/view_cash_write_glue.h"

static void view_cash_write_put_already_voided(rows *builder, const view_cash_write_subject *subject) {
    uint32_t entry = subject->answered->subject;
    const money_ledger_shared_void *voided = money_ledger_shared_void_of(subject->ledger, entry);
    rows_literal(builder, "Refused: entry ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, entry);
    rows_literal(builder, " is already voided (by ");
    if (voided != NULL) {
        view_cash_write_put_person(builder, subject, voided->voided_by);
        rows_literal(builder, " ");
        words_put_time(builder, VIEW_CASH_WRITE_KEY_TIME, view_cash_write_clamped_utc(voided->voided_utc), VIEW_CASH_WRITE_UTC_OFFSET_S);
    }
    rows_literal(builder, ": ");
    rows_text(builder, VIEW_CASH_WRITE_KEY_TEXT, money_ledger_shared_void_reason(subject->ledger, entry));
    rows_literal(builder, "); nothing changed.\n");
}

static void view_cash_write_put_lies_before(rows *builder, const view_cash_write_subject *subject) {
    uint32_t entry = subject->answered->subject;
    uint32_t number = view_cash_write_first_count_after_entry(subject, entry);
    const money_ledger_shared_count *count = money_ledger_shared_count_of(subject->ledger, number);
    rows_literal(builder, "Refused: entry ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, entry);
    rows_literal(builder, " lies before count ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, number);
    rows_literal(builder, " of ");
    if (count != NULL) words_put_date(builder, VIEW_CASH_WRITE_KEY_DAY, count->night);
    rows_literal(builder, "; voiding it changes that count's difference. Give before_count true if that is intended. "
                          "Nothing changed.\n");
}

void view_cash_write_fill_refused_void(rows *builder, const void *subject) {
    const view_cash_write_subject *view_subject = subject;
    uint8_t reason = view_subject->answered->reason;
    rows_begin(builder, VIEW_CASH_WRITE_SHAPE_HEAD);
    if (reason == VIEW_CASH_WRITE_REASON_ALREADY_VOIDED) {
        view_cash_write_put_already_voided(builder, view_subject);
    } else if (reason == VIEW_CASH_WRITE_REASON_BEFORE_COUNT) {
        view_cash_write_put_lies_before(builder, view_subject);
    } else if (reason == VIEW_CASH_WRITE_REASON_FULL) {
        rows_literal(builder, "Refused: the list of voided entries is full (");
        rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, LEDGER_SHARED_VOIDS_CAP);
        rows_literal(builder, "); nothing changed.\n");
    } else if (reason == VIEW_CASH_WRITE_REASON_TEXTS_FULL) {
        view_cash_write_put_texts_full(builder, "give a shorter reason.");
    } else {
        view_cash_write_put_other(builder, "void", reason);
    }
}

static void view_cash_write_put_enter_again(rows *builder, const view_cash_write_subject *subject, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->ledger, entry);
    if (record != NULL && record->kind == LEDGER_SHARED_KIND_INCOME && record->till == LEDGER_SHARED_TILL_BOTH) {
        rows_literal(builder, "To book the till cash of that night again, call book_till_cash with date ");
        words_put_date(builder, VIEW_CASH_WRITE_KEY_DAY, record->night);
        rows_literal(builder, ".\n");
        return;
    }
    rows_literal(builder, "To enter it again with the right values, call add_cash_entry with replaces_entry_id ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, entry);
    rows_literal(builder, ".\n");
}

void view_cash_write_fill_voided(rows *builder, const void *subject) {
    const view_cash_write_subject *view_subject = subject;
    uint32_t entry = view_subject->answered->subject;
    rows_begin(builder, VIEW_CASH_WRITE_SHAPE_HEAD);
    rows_literal(builder, "Voided entry ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, entry);
    rows_literal(builder, ".\n");
    view_cash_write_put_entry_line(builder, view_subject, entry);
    if ((view_subject->answered->flags & LEDGER_SHARED_FLAG_BEFORE_COUNT) != 0u) {
        view_cash_write_put_changed_counts(builder, view_subject, entry, true);
    }
    view_cash_write_put_balance_now(builder, view_subject);
    view_cash_write_put_enter_again(builder, view_subject, entry);
    view_cash_write_put_nearly_full(builder, view_subject);
}

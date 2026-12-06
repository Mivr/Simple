#include <stdint.h>

#include "systems/money/books/view_status/src/view_status_glue.h"

static void view_status_put_counted(rows *builder, const monthcheck_item *item, const char *what, const char *last) {
    rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, item->count);
    rows_literal(builder, what);
    rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, item->subject);
    rows_literal(builder, last);
}

static void view_status_put_amounts(rows *builder, const monthcheck_item *item, const char *what, const char *middle) {
    rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, item->count);
    rows_literal(builder, what);
    words_put_euro(builder, VIEW_STATUS_KEY_AMOUNT, item->amount_cents);
    rows_literal(builder, middle);
    rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, item->subject);
}

bool view_status_money_gap_known(uint8_t code) {
    return code == MONTHCHECK_CODE_FILES_WAITING || code == MONTHCHECK_CODE_FIELDS_TO_CHECK ||
           code == MONTHCHECK_CODE_LINES_UNMATCHED || code == MONTHCHECK_CODE_MATCH_UNBALANCED ||
           code == MONTHCHECK_CODE_CASH_UNMATCHED;
}

static void view_status_put_unmatched(rows *builder, const monthcheck_item *item) {
    view_status_put_amounts(builder, item, " lines, ", " unmatched; first line ");
    rows_literal(builder, ". Use books.suggest.");
}

static void view_status_put_cash_unmatched(rows *builder, const monthcheck_item *item) {
    view_status_put_amounts(builder, item, " entries taken out, ", " not explained; first entry ");
    rows_literal(builder, ". Use books.suggest with source cash.");
}

void view_status_put_money_gap(rows *builder, const monthcheck_item *item) {
    switch (item->code) {
    case MONTHCHECK_CODE_FILES_WAITING:
        view_status_put_counted(builder, item, " files not read yet; first ", ". Use invoices.list_files.");
        return;
    case MONTHCHECK_CODE_FIELDS_TO_CHECK:
        view_status_put_counted(builder, item, " invoices with fields to check; first ", ". Use invoices.list_files.");
        return;
    case MONTHCHECK_CODE_LINES_UNMATCHED: view_status_put_unmatched(builder, item); return;
    case MONTHCHECK_CODE_MATCH_UNBALANCED:
        view_status_put_counted(builder, item, " unbalanced matches; first match ",
                                ". Dissolve it with books.unmatch or complete it with books.match.");
        return;
    default: view_status_put_cash_unmatched(builder, item); return;
    }
}

static void view_status_put_times_not_fixed(rows *builder, const monthcheck_item *item) {
    rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, item->count);
    rows_literal(builder, " shifts without fixed times; first on night ");
    words_put_date(builder, VIEW_STATUS_KEY_DATE, item->day);
    rows_literal(builder, ". Use shifts.list.");
}

static void view_status_put_outside_mirror(rows *builder, const view_status_subject *subject, const monthcheck_item *item) {
    rows_literal(builder, "A fiscal device outside the mirror was in use (");
    view_status_put_device(builder, subject->reads.fiscal, (uint8_t)item->subject);
    rows_literal(builder, "); check its nights, then waive with a note.");
}

void view_status_put_shift_gap(rows *builder, const view_status_subject *subject, const monthcheck_item *item) {
    switch (item->code) {
    case MONTHCHECK_CODE_NO_COUNT:
        rows_literal(builder, "No count on or after ");
        words_put_date(builder, VIEW_STATUS_KEY_DATE, item->day);
        rows_literal(builder, "; use cash.count.");
        return;
    case MONTHCHECK_CODE_NIGHT_UNSTAFFED:
        rows_literal(builder, "Night ");
        words_put_date(builder, VIEW_STATUS_KEY_DATE, item->day);
        rows_literal(builder, " has receipts and no shift with a person.");
        return;
    case MONTHCHECK_CODE_TIMES_NOT_FIXED: view_status_put_times_not_fixed(builder, item); return;
    default: view_status_put_outside_mirror(builder, subject, item); return;
    }
}

void view_status_put_not_set_up(rows *builder, const monthcheck_item *item) {
    static const char *const missing[] = {"No bank account is registered for ", "No fiscal device is registered for ",
                                          "No shift with a person is recorded for "};
    static const char *const remedy[] = {"; use books.set_account.", "; use monthend.set_device.", "; use shifts.assign."};
    size_t index = (size_t)(item->code - MONTHCHECK_CODE_NO_ACCOUNT);
    rows_literal(builder, missing[index]);
    words_put_month(builder, VIEW_STATUS_KEY_DATE, item->day);
    rows_literal(builder, remedy[index]);
}

#include <stdint.h>

#include "systems/money/books/view_status/src/view_status_glue.h"

enum { SOURCE_SPAN = 4, REGISTER_WORDS = 4 };

static const char *const view_status_registers[REGISTER_WORDS] = {"other", "door", "bar", "other"};

static void view_status_put_dated(rows *builder, const monthcheck_item *item, const char *before, const char *after) {
    rows_literal(builder, before);
    words_put_date(builder, VIEW_STATUS_KEY_DATE, item->day);
    rows_literal(builder, after);
}

static void view_status_put_statement_no_file(rows *builder, const monthcheck_item *item) {
    rows_literal(builder, "statement ");
    rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, item->count);
    rows_literal(builder, " has no file; use books.submit_statement with statement_id ");
    rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, item->count);
    rows_literal(builder, " and file_id.");
}

static void view_status_put_statement_incomplete(rows *builder, const monthcheck_item *item) {
    rows_literal(builder, "statement ");
    rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, item->count);
    rows_literal(builder, " incomplete; the reader submits its lines with books.submit_lines.");
}

static void view_status_put_closed_not_zero(rows *builder, const view_status_subject *subject, const monthcheck_item *item) {
    rows_literal(builder, "closed with ");
    words_put_money_blank_code(builder, VIEW_STATUS_KEY_AMOUNT, item->amount_cents, view_status_currency_of(subject->reads.bank, (uint8_t)item->subject));
    rows_literal(builder, ", not 0.00; see books.accounts.");
}

static void view_status_put_statement_gap(rows *builder, const view_status_subject *subject, const monthcheck_item *item) {
    view_status_put_account(builder, subject->reads.bank, (uint8_t)item->subject);
    rows_literal(builder, ": ");
    switch (item->code) {
    case MONTHCHECK_CODE_STATEMENT_GAP:
        view_status_put_dated(builder, item, "no statement from ", "; the reader submits it with books.submit_statement.");
        return;
    case MONTHCHECK_CODE_BALANCE_BREAK: view_status_put_dated(builder, item, "balance does not chain at ", "; see books.accounts."); return;
    case MONTHCHECK_CODE_STATEMENT_INCOMPLETE: view_status_put_statement_incomplete(builder, item); return;
    case MONTHCHECK_CODE_STATEMENT_NO_FILE: view_status_put_statement_no_file(builder, item); return;
    default: view_status_put_closed_not_zero(builder, subject, item); return;
    }
}

static void view_status_put_report_missing(rows *builder, const monthcheck_item *item) {
    rows_literal(builder, "no ");
    view_status_put_kind(builder, (uint8_t)(item->count / SOURCE_SPAN));
    rows_literal(builder, item->count % SOURCE_SPAN == BOOKS_REPORT_ZSUM ? " Z sum yet." : " printed report yet.");
}

static void view_status_put_report_scan(rows *builder, const monthcheck_item *item) {
    rows_literal(builder, "the ");
    view_status_put_kind(builder, (uint8_t)item->count);
    rows_literal(builder, " report has no scan; give file_id with submit_fiscal_report.");
}

static void view_status_put_z_gap(rows *builder, const monthcheck_item *item) {
    rows_literal(builder, "Z numbers do not continue from ");
    rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, item->count);
    rows_literal(builder, ".");
}

static void view_status_put_printed_differs(rows *builder, const monthcheck_item *item) {
    rows_literal(builder, "a printed report differs from the Z sum by ");
    words_put_euro(builder, VIEW_STATUS_KEY_AMOUNT, item->amount_cents);
    rows_literal(builder, ".");
}

static void view_status_put_device_gap(rows *builder, const view_status_subject *subject, const monthcheck_item *item) {
    view_status_put_device(builder, subject->reads.fiscal, (uint8_t)item->subject);
    rows_literal(builder, ": ");
    switch (item->code) {
    case MONTHCHECK_CODE_REPORT_MISSING: view_status_put_report_missing(builder, item); return;
    case MONTHCHECK_CODE_REPORT_NO_FILE: view_status_put_report_scan(builder, item); return;
    case MONTHCHECK_CODE_VAT_NOT_ADDING_UP: rows_literal(builder, "the groups' VAT does not add up to the total VAT."); return;
    case MONTHCHECK_CODE_Z_GAP: view_status_put_z_gap(builder, item); return;
    default: view_status_put_printed_differs(builder, item); return;
    }
}

static void view_status_put_receipts_differ(rows *builder, const monthcheck_item *item) {
    rows_literal(builder, item->subject < REGISTER_WORDS ? view_status_registers[item->subject] : "other");
    rows_literal(builder, ": the reports differ from the receipts by ");
    words_put_euro(builder, VIEW_STATUS_KEY_AMOUNT, item->amount_cents);
    rows_literal(builder, "; see fiscal.");
}

void view_status_put_gap(rows *builder, const view_status_subject *subject, const monthcheck_item *item) {
    uint8_t code = item->code;
    if (code == MONTHCHECK_CODE_NONE || code == MONTHCHECK_CODE_NOT_CONFIRMED) return;
    rows_literal(builder, " ");
    if (code >= MONTHCHECK_CODE_NO_ACCOUNT && code <= MONTHCHECK_CODE_NO_SHIFT) {
        view_status_put_not_set_up(builder, item);
    } else if (code <= MONTHCHECK_CODE_CLOSED_NOT_ZERO) {
        view_status_put_statement_gap(builder, subject, item);
    } else if (code <= MONTHCHECK_CODE_PRINTED_DIFFERS) {
        view_status_put_device_gap(builder, subject, item);
    } else if (code == MONTHCHECK_CODE_RECEIPTS_DIFFER) {
        view_status_put_receipts_differ(builder, item);
    } else if (view_status_money_gap_known(code)) {
        view_status_put_money_gap(builder, item);
    } else {
        view_status_put_shift_gap(builder, subject, item);
    }
}

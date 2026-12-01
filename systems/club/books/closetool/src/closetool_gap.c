#include "systems/club/books/closetool/src/closetool_internal.h"

enum { SOURCE_SPAN = 4 };

static uint16_t account_currency(const closetool_run_t *run, uint8_t account) {
    const bankbook_account_t *record = run->book == NULL ? NULL : bankbook_account(run->book, account);
    return record == NULL ? CLOSETOOL_EUR : record->currency;
}

static void put_account(core_buf_t *text, const closetool_run_t *run, const monthcheck_item_t *item) {
    closetool_put_account_label(text, run, (uint8_t)item->subject);
    closetool_put(text, ": ");
}

static void put_device(core_buf_t *text, const closetool_run_t *run, const monthcheck_item_t *item) {
    closetool_put_device_label(text, run, (uint8_t)item->subject);
    closetool_put(text, ": ");
}

static void put_statement_gap(core_buf_t *text, const closetool_run_t *run, const monthcheck_item_t *item) {
    put_account(text, run, item);
    switch (item->code) {
    case MONTHCHECK_CODE_STATEMENT_GAP:
        closetool_put(text, "no statement from ");
        closetool_put_date(text, item->day);
        closetool_put(text, "; the reader submits it with books.submit_statement.");
        return;
    case MONTHCHECK_CODE_BALANCE_BREAK:
        closetool_put(text, "balance does not chain at ");
        closetool_put_date(text, item->day);
        closetool_put(text, "; see books.accounts.");
        return;
    case MONTHCHECK_CODE_STATEMENT_INCOMPLETE:
        closetool_put(text, "statement ");
        core_buf_put_u64(text, item->count);
        closetool_put(text, " incomplete; the reader submits its lines with books.submit_lines.");
        return;
    case MONTHCHECK_CODE_STATEMENT_NO_FILE:
        closetool_put(text, "statement ");
        core_buf_put_u64(text, item->count);
        closetool_put(text, " has no file; use books.submit_statement with statement_id ");
        core_buf_put_u64(text, item->count);
        closetool_put(text, " and file_id.");
        return;
    default:
        closetool_put(text, "closed with ");
        closetool_put_money(text, item->amount_cents, account_currency(run, (uint8_t)item->subject));
        closetool_put(text, ", not 0.00; see books.accounts.");
        return;
    }
}

static void put_report_missing(core_buf_t *text, const monthcheck_item_t *item) {
    closetool_put(text, "no ");
    closetool_put(text, closetool_kind_word((uint8_t)(item->count / SOURCE_SPAN)));
    closetool_put(text, item->count % SOURCE_SPAN == FISCAL_SOURCE_ZSUM ? " Z sum yet." : " printed report yet.");
}

static void put_device_gap(core_buf_t *text, const closetool_run_t *run, const monthcheck_item_t *item) {
    put_device(text, run, item);
    switch (item->code) {
    case MONTHCHECK_CODE_REPORT_MISSING: put_report_missing(text, item); return;
    case MONTHCHECK_CODE_REPORT_NO_FILE:
        closetool_put(text, "the ");
        closetool_put(text, closetool_kind_word((uint8_t)item->count));
        closetool_put(text, " report has no scan; give file_id with submit_fiscal_report.");
        return;
    case MONTHCHECK_CODE_VAT_NOT_ADDING_UP: closetool_put(text, "the groups' VAT does not add up to the total VAT."); return;
    case MONTHCHECK_CODE_Z_GAP:
        closetool_put(text, "Z numbers do not continue from ");
        core_buf_put_u64(text, item->count);
        core_buf_put_char(text, '.');
        return;
    default:
        closetool_put(text, "a printed report differs from the Z sum by ");
        closetool_put_eur(text, item->amount_cents);
        core_buf_put_char(text, '.');
        return;
    }
}

static void put_receipts_differ(core_buf_t *text, const monthcheck_item_t *item) {
    closetool_put(text, closetool_register_word((uint8_t)item->subject));
    closetool_put(text, ": the reports differ from the receipts by ");
    closetool_put_eur(text, item->amount_cents);
    closetool_put(text, "; see fiscal.");
}

static void put_counted(core_buf_t *text, const monthcheck_item_t *item, const char *what, const char *first) {
    core_buf_put_u64(text, item->count);
    closetool_put(text, what);
    core_buf_put_u64(text, item->subject);
    closetool_put(text, first);
}

static void put_money_counted(core_buf_t *text, const monthcheck_item_t *item, const char *what, const char *middle,
                              const char *last) {
    core_buf_put_u64(text, item->count);
    closetool_put(text, what);
    closetool_put_eur(text, item->amount_cents);
    closetool_put(text, middle);
    core_buf_put_u64(text, item->subject);
    closetool_put(text, last);
}

static bool put_money_gap(core_buf_t *text, const monthcheck_item_t *item) {
    switch (item->code) {
    case MONTHCHECK_CODE_FILES_WAITING:
        put_counted(text, item, " files not read yet; first ", ". Use invoices.list_files.");
        return true;
    case MONTHCHECK_CODE_FIELDS_TO_CHECK:
        put_counted(text, item, " invoices with fields to check; first ", ". Use invoices.list_files.");
        return true;
    case MONTHCHECK_CODE_LINES_UNMATCHED:
        put_money_counted(text, item, " lines, ", " unmatched; first line ", ". Use books.suggest.");
        return true;
    case MONTHCHECK_CODE_MATCH_UNBALANCED:
        put_counted(text, item, " unbalanced matches; first match ",
                    ". Dissolve it with books.unmatch or complete it with books.match.");
        return true;
    case MONTHCHECK_CODE_CASH_UNMATCHED:
        put_money_counted(text, item, " entries taken out, ", " not explained; first entry ",
                          ". Use books.suggest with source cash.");
        return true;
    default: return false;
    }
}

static void put_shift_gap(core_buf_t *text, const closetool_run_t *run, const monthcheck_item_t *item) {
    switch (item->code) {
    case MONTHCHECK_CODE_NO_COUNT:
        closetool_put(text, "No count on or after ");
        closetool_put_date(text, item->day);
        closetool_put(text, "; use cash.count.");
        return;
    case MONTHCHECK_CODE_NIGHT_UNSTAFFED:
        closetool_put(text, "Night ");
        closetool_put_date(text, item->day);
        closetool_put(text, " has receipts and no shift with a person.");
        return;
    case MONTHCHECK_CODE_TIMES_NOT_FIXED:
        core_buf_put_u64(text, item->count);
        closetool_put(text, " shifts without fixed times; first on night ");
        closetool_put_date(text, item->day);
        closetool_put(text, ". Use shifts.list.");
        return;
    default:
        closetool_put(text, "A fiscal device outside the mirror was in use (");
        closetool_put_device_label(text, run, (uint8_t)item->subject);
        closetool_put(text, "); check its nights, then waive with a note.");
        return;
    }
}

static void put_not_set_up(core_buf_t *text, const monthcheck_item_t *item) {
    static const char *const missing[] = {"No bank account is registered for ", "No fiscal device is registered for ",
                                          "No shift with a person is recorded for "};
    static const char *const remedy[] = {"; use books.set_account.", "; use monthend.set_device.",
                                         "; use shifts.assign."};
    size_t index = (size_t)(item->code - MONTHCHECK_CODE_NO_ACCOUNT);
    closetool_put(text, missing[index]);
    closetool_put_month(text, item->day);
    closetool_put(text, remedy[index]);
}

void closetool_put_gap(core_buf_t *text, const closetool_run_t *run, const monthcheck_item_t *item) {
    uint8_t code = item->code;
    if (code == MONTHCHECK_CODE_NONE || code == MONTHCHECK_CODE_NOT_CONFIRMED) return;
    core_buf_put_char(text, ' ');
    if (code >= MONTHCHECK_CODE_NO_ACCOUNT && code <= MONTHCHECK_CODE_NO_SHIFT) {
        put_not_set_up(text, item);
    } else if (code <= MONTHCHECK_CODE_CLOSED_NOT_ZERO) {
        put_statement_gap(text, run, item);
    } else if (code <= MONTHCHECK_CODE_PRINTED_DIFFERS) {
        put_device_gap(text, run, item);
    } else if (code == MONTHCHECK_CODE_RECEIPTS_DIFFER) {
        put_receipts_differ(text, item);
    } else if (!put_money_gap(text, item)) {
        put_shift_gap(text, run, item);
    }
}

#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

typedef struct monthcheck_invoice_findings {
    uint32_t waiting;
    uint32_t first_waiting;
    uint32_t to_check;
    uint32_t first_to_check;
} monthcheck_invoice_findings;

int32_t monthcheck_invoice_month(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(slice, invoice);
    int32_t day;
    if (record == NULL) return 0;
    day = record->tax_day != 0 ? record->tax_day : money_invoices_date(slice, invoice);
    return day > 0 ? eutime_month_first(day) : 0;
}

int32_t monthcheck_invoice_month_issued(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(slice, invoice);
    if (record == NULL) return 0;
    return eutime_month_first(record->tax_day != 0 ? record->tax_day : record->issued_day);
}

bool monthcheck_invoice_counted(const money_invoices_slice *slice, uint32_t invoice, int32_t month) {
    const money_invoices_record *record = money_invoices_record_of(slice, invoice);
    if (record == NULL || money_invoices_state_of(slice, invoice) != INVOICES_READ) return false;
    return record->kind != INVOICES_KIND_PROFORMA && monthcheck_invoice_month_issued(slice, invoice) == month;
}

static void look_at_invoice(const monthcheck_scope *scope, uint32_t invoice, monthcheck_invoice_findings *found) {
    const money_invoices_slice *slice = scope->inputs->invoices;
    uint8_t state = money_invoices_state_of(slice, invoice);
    if (state == INVOICES_NEW || state == INVOICES_UNREADABLE) {
        if (money_invoices_found_day(slice, invoice) > scope->next_month + MONTHCHECK_INVOICES_FOUND_UNTIL - 1) return;
        if (found->waiting == 0) found->first_waiting = invoice;
        found->waiting++;
        return;
    }
    if (state != INVOICES_READ || monthcheck_invoice_month(slice, invoice) != scope->month) return;
    if (money_invoices_check_fields(slice, invoice) == 0) return;
    if (found->to_check == 0) found->first_to_check = invoice;
    found->to_check++;
}

bool monthcheck_item_invoices(const monthcheck_scope *scope, monthcheck_item *item) {
    monthcheck_invoice_findings found = {0, 0, 0, 0};
    if (scope->inputs->invoices == NULL) return false;
    for (uint32_t invoice = 1; money_invoices_record_of(scope->inputs->invoices, invoice) != NULL; invoice++) {
        look_at_invoice(scope, invoice, &found);
    }
    if (found.waiting != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_FILES_WAITING, found.first_waiting);
        item->count = found.waiting;
    } else if (found.to_check != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_FIELDS_TO_CHECK, found.first_to_check);
        item->count = found.to_check;
    }
    monthcheck_settle(scope, BOOKS_ITEM_INVOICES, false, item);
    return true;
}

bool monthcheck_open_money(const monthcheck_scope *scope, recon_open *result) {
    const monthcheck_inputs *inputs = scope->inputs;
    uint32_t used;
    if (inputs->recon == NULL || inputs->bank == NULL || inputs->ledger == NULL) return false;
    if (!recon_open_cash(inputs->recon, inputs->ledger, scope->month, result)) return false;
    used = monthcheck_lines_used(inputs->bank);
    for (uint32_t line = 1; line <= used; line++) {
        recon_line held = monthcheck_recon_line(inputs->bank, line);
        if (!recon_open_line(inputs->recon, &held, result)) return false;
    }
    return true;
}

static uint32_t first_unbalanced(const recon_matches *recon, int32_t month) {
    const recon_match *match;
    for (uint32_t number = 1; (match = recon_match_of(recon, number)) != NULL; number++) {
        if ((match->flags & (RECON_MATCH_DISSOLVED | RECON_MATCH_BALANCED)) != 0) continue;
        if (match->month_day == month) return number;
    }
    return 0;
}

bool monthcheck_item_matched(const monthcheck_scope *scope, monthcheck_item *item) {
    recon_open open;
    uint32_t unbalanced;
    if (!monthcheck_open_money(scope, &open)) return false;
    unbalanced = recon_month_unbalanced(scope->inputs->recon, scope->month);
    if (!monthcheck_any_account(scope)) {
        monthcheck_not_set_up(scope, MONTHCHECK_CODE_NO_ACCOUNT, item);
    } else if (open.lines != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_LINES_UNMATCHED, open.first_line);
        item->count = open.lines;
        item->amount_cents = open.lines_cents;
    } else if (unbalanced != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_MATCH_UNBALANCED, first_unbalanced(scope->inputs->recon, scope->month));
        item->count = unbalanced;
    }
    monthcheck_settle(scope, BOOKS_ITEM_BANK_MATCHED, false, item);
    return true;
}

static bool counted_after(const monthcheck_scope *scope) {
    money_ledger_shared_count_view row;
    money_ledger_shared_range range = {.from_night = scope->last_day, .to_night = LEDGER_SHARED_NIGHT_MAX};
    money_ledger_shared_page page = {.skip = 0, .cap = 1, .matched = 0};
    size_t written = money_ledger_shared_counts_between(scope->inputs->ledger, &range, &page, &row);
    return written != 0 || page.matched != 0;
}

bool monthcheck_item_cash(const monthcheck_scope *scope, monthcheck_item *item) {
    recon_open open;
    if (!monthcheck_open_money(scope, &open)) return false;
    if (!counted_after(scope)) {
        monthcheck_open(item, MONTHCHECK_CODE_NO_COUNT, 0);
        item->day = scope->last_day;
    } else if (open.entries != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_CASH_UNMATCHED, open.first_entry);
        item->count = open.entries;
        item->amount_cents = open.entries_cents;
    }
    monthcheck_settle(scope, BOOKS_ITEM_CASH, false, item);
    return true;
}

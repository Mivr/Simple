#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/monthcheck/src/monthcheck_internal.h"

typedef struct {
    uint32_t waiting;
    uint32_t first_waiting;
    uint32_t to_check;
    uint32_t first_to_check;
} invoice_findings_t;

int32_t monthcheck_invoice_month(const invoices_slice_t *slice, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(slice, invoice);
    int32_t day = record->tax_day != 0 ? record->tax_day : invoices_date(slice, invoice);
    return day > 0 ? eutime_month_first(day) : 0;
}

static void look_at_invoice(const monthcheck_scope_t *scope, uint32_t invoice, invoice_findings_t *found) {
    const invoices_slice_t *slice = scope->inputs->invoices;
    uint8_t state = invoices_state(slice, invoice);
    int32_t found_until = scope->next_month + MONTHCHECK_INVOICES_FOUND_UNTIL - 1;
    if (state == INVOICES_NEW || state == INVOICES_UNREADABLE) {
        if (invoices_found_day(slice, invoice) > found_until) return;
        if (found->waiting == 0) found->first_waiting = invoice;
        found->waiting++;
        return;
    }
    if (state != INVOICES_READ || monthcheck_invoice_month(slice, invoice) != scope->month) return;
    if (invoices_check_fields(slice, scope->inputs->invoice_texts, invoice) == 0) return;
    if (found->to_check == 0) found->first_to_check = invoice;
    found->to_check++;
}

bool monthcheck_item_invoices(const monthcheck_scope_t *scope, monthcheck_item_t *item) {
    invoice_findings_t found;
    uint32_t invoice;
    if (scope->inputs->invoices == NULL || scope->inputs->invoice_texts == NULL) return false;
    memset(&found, 0, sizeof found);
    for (invoice = 1; invoices_record(scope->inputs->invoices, invoice) != NULL; invoice++) {
        look_at_invoice(scope, invoice, &found);
    }
    if (found.waiting != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_FILES_WAITING, found.first_waiting);
        item->count = found.waiting;
    } else if (found.to_check != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_FIELDS_TO_CHECK, found.first_to_check);
        item->count = found.to_check;
    }
    monthcheck_settle(scope, MONTHEND_ITEM_INVOICES, false, item);
    return true;
}

static bool open_money(const monthcheck_scope_t *scope, recon_open_t *out) {
    const monthcheck_inputs_t *inputs = scope->inputs;
    if (inputs->recon == NULL || inputs->bankbook == NULL || inputs->ledger == NULL) return false;
    return recon_month_open_money(inputs->recon, inputs->bankbook, inputs->ledger, scope->month, out);
}

static uint32_t first_unbalanced(const recon_slice_t *recon, int32_t month) {
    const recon_match_t *match;
    uint32_t number;
    for (number = 1; (match = recon_match(recon, number)) != NULL; number++) {
        if ((match->flags & (RECON_MATCH_DISSOLVED | RECON_MATCH_BALANCED)) != 0) continue;
        if (match->month_day == month) return number;
    }
    return 0;
}

bool monthcheck_item_matched(const monthcheck_scope_t *scope, monthcheck_item_t *item) {
    recon_open_t open;
    uint32_t unbalanced;
    if (!open_money(scope, &open)) return false;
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
    monthcheck_settle(scope, MONTHEND_ITEM_BANK_MATCHED, false, item);
    return true;
}

static bool counted_after(const monthcheck_scope_t *scope) {
    ledger_count_view_t view;
    size_t matched = 0;
    size_t written =
        ledger_counts_between(scope->inputs->ledger, scope->last_day, LEDGER_NIGHT_MAX, 0, &view, 1, &matched);
    return written != 0 || matched != 0;
}

bool monthcheck_item_cash(const monthcheck_scope_t *scope, monthcheck_item_t *item) {
    recon_open_t open;
    if (!open_money(scope, &open)) return false;
    if (!counted_after(scope)) {
        monthcheck_open(item, MONTHCHECK_CODE_NO_COUNT, 0);
        item->day = scope->last_day;
    } else if (open.entries != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_CASH_UNMATCHED, open.first_entry);
        item->count = open.entries;
        item->amount_cents = open.entries_cents;
    }
    monthcheck_settle(scope, MONTHEND_ITEM_CASH, false, item);
    return true;
}

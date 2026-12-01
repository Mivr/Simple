#include "systems/club/books/recon/src/recon_internal.h"

bool recon_subject_exists(const recon_reads_t *reads, uint8_t kind, uint32_t ref) {
    switch (kind) {
    case RECON_LINE: return bankbook_line(reads->bankbook, ref) != NULL;
    case RECON_CASH: return ledger_entry(reads->ledger, ref) != NULL;
    case RECON_INVOICE: return invoices_exists(reads->invoices, ref);
    case RECON_REQUEST: return payreq_get(reads->payreq, ref) != NULL;
    default: return false;
    }
}

static int64_t magnitude(int64_t value) {
    return value < 0 ? -value : value;
}

static void bounded_by(recon_subject_t *view, int64_t signed_bound) {
    view->usable = true;
    view->bounded = true;
    view->sign = signed_bound > 0 ? RECON_SIGN_PLUS : RECON_SIGN_MINUS;
    view->bound = magnitude(signed_bound);
}

static void line_view(const recon_reads_t *reads, uint32_t ref, recon_subject_t *view) {
    const bankbook_line_t *line = bankbook_line(reads->bankbook, ref);
    int64_t euro = 0;
    if (line == NULL) return;
    view->day = line->booked_day;
    if (line->void_reason != 0 || !bankbook_line_euro(reads->bankbook, ref, &euro) || euro == 0) return;
    bounded_by(view, euro);
}

static void cash_view(const recon_reads_t *reads, uint32_t ref, recon_subject_t *view) {
    const ledger_record_t *entry = ledger_entry(reads->ledger, ref);
    if (entry == NULL) return;
    view->day = entry->night;
    view->correction = entry->kind == LEDGER_KIND_CORRECTION;
    if ((entry->flags & LEDGER_FLAG_VOIDED) != 0 || entry->amount_cents <= 0) return;
    if (entry->direction == LEDGER_IN) bounded_by(view, entry->amount_cents);
    if (entry->direction == LEDGER_OUT) bounded_by(view, -(int64_t)entry->amount_cents);
}

static void invoice_view(const recon_reads_t *reads, uint32_t ref, recon_subject_t *view) {
    const invoices_record_t *record = invoices_record(reads->invoices, ref);
    int64_t gross = invoices_gross_cents(reads->invoices, ref);
    if (record == NULL || invoices_state(reads->invoices, ref) != INVOICES_READ) return;
    if (record->kind == INVOICES_KIND_PROFORMA || gross == 0) return;
    bounded_by(view, gross);
}

static void request_view(const recon_reads_t *reads, uint32_t ref, recon_subject_t *view) {
    const payreq_record_t *record = payreq_get(reads->payreq, ref);
    payreq_status_t status = payreq_status(reads->payreq, ref, NULL);
    uint32_t invoice = 0;
    if (record == NULL || (status != PAYREQ_REQUESTED && status != PAYREQ_PAID)) return;
    view->usable = true;
    view->bounded = true;
    view->bound = record->amount_cents > 0 ? record->amount_cents : 0;
    view->sign = invoices_of_request(reads->invoices, ref, &invoice, 1) != 0 ? RECON_SIGN_ZERO : RECON_SIGN_PLUS;
}

static uint8_t reason_sign(uint8_t reason) {
    switch (reason) {
    case RECON_REASON_FEE:
    case RECON_REASON_SALARY:
    case RECON_REASON_CONTRIBUTIONS:
    case RECON_REASON_OTHER_TAX:
    case RECON_REASON_UNDOCUMENTED: return RECON_SIGN_PLUS;
    case RECON_REASON_CARD_INCOME: return RECON_SIGN_MINUS;
    default: return RECON_SIGN_EITHER;
    }
}

void recon_subject_view(const recon_reads_t *reads, const recon_member_t *member, recon_subject_t *view) {
    view->bound = 0;
    view->day = 0;
    view->sign = 0;
    view->usable = false;
    view->bounded = false;
    view->correction = false;
    switch (member->kind) {
    case RECON_LINE: line_view(reads, member->ref, view); break;
    case RECON_CASH: cash_view(reads, member->ref, view); break;
    case RECON_INVOICE: invoice_view(reads, member->ref, view); break;
    case RECON_REQUEST: request_view(reads, member->ref, view); break;
    default:
        view->usable = true;
        view->sign = reason_sign(member->reason);
        break;
    }
}

bool recon_money_is_correction(const recon_reads_t *reads, const recon_member_rec_t *member) {
    const ledger_record_t *entry;
    if (member->kind != RECON_CASH) return false;
    entry = ledger_entry(reads->ledger, member->ref);
    return entry != NULL && entry->kind == LEDGER_KIND_CORRECTION;
}

bool recon_match_touches_closed(const recon_reads_t *reads, uint32_t match) {
    const recon_match_t *record = recon_match(reads->recon, match);
    uint32_t index;
    if (record == NULL) return false;
    for (index = record->first; index != 0; index = recon_member_after(reads->recon, index)) {
        const recon_member_rec_t *member = &reads->recon->members[index - 1u];
        if (recon_is_money(member->kind) && monthend_month_closed(reads->monthend, member->night)) return true;
    }
    return false;
}

uint32_t recon_live_holders(const recon_slice_t *slice, uint8_t kind, uint32_t ref) {
    uint32_t used = recon_members_used(slice), position, holders = 0;
    for (position = 0; position < used; position++) {
        const recon_member_rec_t *member = &slice->members[position];
        if (member->kind != kind || member->ref != ref) continue;
        if (recon_live(recon_match(slice, member->match))) holders++;
    }
    return holders;
}

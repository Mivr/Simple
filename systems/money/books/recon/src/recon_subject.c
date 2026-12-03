#include <string.h>

#include "systems/money/books/recon/src/recon_part.h"

static bool line_known(const recon_candidate *candidate) {
    return candidate->line.known != 0 && candidate->line.line == candidate->member.ref;
}

bool recon_subject_exists(const recon_reads *reads, const recon_candidate *candidate) {
    uint32_t ref = candidate->member.ref;
    switch (candidate->member.kind) {
    case BOOKS_MEMBER_LINE: return line_known(candidate);
    case BOOKS_MEMBER_CASH: return money_ledger_shared_entry(reads->ledger, ref) != NULL;
    case BOOKS_MEMBER_INVOICE: return money_invoices_exists(reads->invoices, ref);
    case BOOKS_MEMBER_REQUEST: return money_bank_request_of(reads->bank, ref) != NULL;
    default: return false;
    }
}

static void bounded_by(recon_subject *seen, int64_t signed_bound) {
    if (signed_bound == INT64_MIN) return;
    seen->usable = true;
    seen->bounded = true;
    seen->sign = signed_bound > 0 ? RECON_SIGN_PLUS : RECON_SIGN_MINUS;
    seen->bound = signed_bound < 0 ? -signed_bound : signed_bound;
}

static void line_view(const recon_candidate *candidate, recon_subject *seen) {
    const recon_line *line = &candidate->line;
    if (!line_known(candidate)) return;
    seen->day = line->booked_day;
    if (line->voided != 0 || line->has_euro == 0 || line->euro_cents == 0) return;
    bounded_by(seen, line->euro_cents);
}

static void cash_view(const recon_reads *reads, uint32_t ref, recon_subject *seen) {
    const money_ledger_shared_record *entry = money_ledger_shared_entry(reads->ledger, ref);
    if (entry == NULL) return;
    seen->day = entry->night;
    seen->correction = entry->kind == LEDGER_SHARED_KIND_CORRECTION;
    if ((entry->flags & LEDGER_SHARED_FLAG_VOIDED) != 0 || entry->amount_cents <= 0) return;
    if (entry->direction == LEDGER_SHARED_IN) bounded_by(seen, entry->amount_cents);
    if (entry->direction == LEDGER_SHARED_OUT) bounded_by(seen, -(int64_t)entry->amount_cents);
}

static void invoice_view(const recon_reads *reads, uint32_t ref, recon_subject *seen) {
    const money_invoices_record *record = money_invoices_record_of(reads->invoices, ref);
    int64_t gross = money_invoices_gross_cents(reads->invoices, ref);
    if (record == NULL || money_invoices_state_of(reads->invoices, ref) != INVOICES_READ) return;
    if (record->kind == INVOICES_KIND_PROFORMA || gross == 0) return;
    bounded_by(seen, gross);
}

static void request_view(const recon_reads *reads, uint32_t ref, recon_subject *seen) {
    const money_bank_request *record = money_bank_request_of(reads->bank, ref);
    money_bank_request_status status = money_bank_request_state(reads->bank, ref, NULL);
    uint32_t invoice = 0;
    if (record == NULL || (status != MONEY_BANK_REQUESTED && status != MONEY_BANK_PAID)) return;
    seen->usable = true;
    seen->bounded = true;
    seen->bound = record->amount_cents > 0 ? record->amount_cents : 0;
    seen->sign = money_invoices_of_request(reads->invoices, ref, &invoice, 1) != 0 ? RECON_SIGN_ZERO : RECON_SIGN_PLUS;
}

static uint8_t reason_sign(uint8_t reason) {
    switch (reason) {
    case BOOKS_REASON_FEE:
    case BOOKS_REASON_SALARY:
    case BOOKS_REASON_CONTRIBUTIONS:
    case BOOKS_REASON_OTHER_TAX:
    case BOOKS_REASON_UNDOCUMENTED: return RECON_SIGN_PLUS;
    case BOOKS_REASON_CARD_INCOME: return RECON_SIGN_MINUS;
    default: return RECON_SIGN_EITHER;
    }
}

void recon_subject_view(const recon_reads *reads, const recon_candidate *candidate, recon_subject *seen) {
    uint32_t ref = candidate->member.ref;
    memset(seen, 0, sizeof *seen);
    switch (candidate->member.kind) {
    case BOOKS_MEMBER_LINE: line_view(candidate, seen); break;
    case BOOKS_MEMBER_CASH: cash_view(reads, ref, seen); break;
    case BOOKS_MEMBER_INVOICE: invoice_view(reads, ref, seen); break;
    case BOOKS_MEMBER_REQUEST: request_view(reads, ref, seen); break;
    default:
        seen->usable = true;
        seen->sign = reason_sign(candidate->member.reason);
        break;
    }
}

bool recon_money_is_correction(const recon_reads *reads, uint8_t kind, uint32_t ref) {
    const money_ledger_shared_record *entry;
    if (kind != BOOKS_MEMBER_CASH) return false;
    entry = money_ledger_shared_entry(reads->ledger, ref);
    return entry != NULL && entry->kind == LEDGER_SHARED_KIND_CORRECTION;
}

bool recon_match_touches_closed(const recon_reads *reads, uint32_t match) {
    const recon_match *record = recon_match_of(reads->book, match);
    if (record == NULL) return false;
    for (uint32_t index = record->first; index != 0; index = recon_member_after(reads->book, index)) {
        const recon_member *member;
        if (index > recon_members_used(reads->book)) return false;
        member = &reads->book->members[index - 1u];
        if (recon_is_money(member->kind) && recon_closed_has(reads->closed, member->night)) return true;
    }
    return false;
}

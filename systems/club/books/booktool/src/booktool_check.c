#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/booktool/src/booktool_match.h"

static booktool_failure_t failing(uint8_t kind, size_t member) {
    booktool_failure_t failure = {kind, (uint8_t)member, 0, 0};
    return failure;
}

static booktool_failure_t passing(void) {
    return failing(BOOKTOOL_FAIL_NONE, 0);
}

static bool closed_money(const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    if (!booktool_is_money(kind) || run->months == NULL) return false;
    return monthend_month_closed(run->months, booktool_money_day(run, kind, ref));
}

static int64_t base_amount(const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    const payreq_record_t *request;
    uint32_t invoice = 0;
    switch (kind) {
    case RECON_LINE: return booktool_line_euro(run, ref);
    case RECON_CASH: return booktool_cash_signed(run, ref);
    case RECON_INVOICE: return invoices_gross_cents(run->invoices, ref);
    case RECON_REQUEST:
        request = run->requests == NULL ? NULL : payreq_get(run->requests, ref);
        if (request == NULL || invoices_of_request(run->invoices, ref, &invoice, 1) != 0) return 0;
        return request->amount_cents;
    default: return 0;
    }
}

static bool nothing_open(const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    return base_amount(run, kind, ref) != 0 && booktool_open(run, kind, ref) == 0;
}

static bool invoice_usable(const booktool_run_t *run, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(run->invoices, invoice);
    if (record == NULL || invoices_state(run->invoices, invoice) != INVOICES_READ) return false;
    return record->kind != INVOICES_KIND_PROFORMA && invoices_gross_cents(run->invoices, invoice) != 0;
}

static bool request_usable(const booktool_run_t *run, uint32_t request) {
    payreq_status_t status = run->requests == NULL ? PAYREQ_UNKNOWN : payreq_status(run->requests, request, NULL);
    return status == PAYREQ_REQUESTED || status == PAYREQ_PAID;
}

static bool correction_money_only(const booktool_run_t *run, const booktool_plan_t *plan) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        uint8_t kind = booktool_member_kind(run, member);
        const ledger_record_t *entry = NULL;
        if (!booktool_is_money(kind)) continue;
        if (kind == RECON_CASH && run->ledger != NULL) entry = ledger_entry(run->ledger, booktool_member_ref(run, member));
        if (entry == NULL || entry->kind != LEDGER_KIND_CORRECTION) return false;
    }
    return true;
}

static uint8_t usability(const booktool_run_t *run, const booktool_plan_t *plan, size_t member) {
    uint8_t kind = booktool_member_kind(run, member);
    uint32_t ref = booktool_member_ref(run, member);
    switch (kind) {
    case RECON_LINE: return booktool_line_euro(run, ref) != 0 ? BOOKTOOL_FAIL_NONE : BOOKTOOL_FAIL_UNUSABLE;
    case RECON_CASH: return booktool_cash_signed(run, ref) != 0 ? BOOKTOOL_FAIL_NONE : BOOKTOOL_FAIL_UNUSABLE;
    case RECON_INVOICE: return invoice_usable(run, ref) ? BOOKTOOL_FAIL_NONE : BOOKTOOL_FAIL_UNUSABLE;
    case RECON_REQUEST: return request_usable(run, ref) ? BOOKTOOL_FAIL_NONE : BOOKTOOL_FAIL_CANCELLED;
    default:
        if (plan->why.reason != RECON_REASON_COUNT_DIFFERENCE || correction_money_only(run, plan)) {
            return BOOKTOOL_FAIL_NONE;
        }
        return BOOKTOOL_FAIL_UNUSABLE;
    }
}

static uint8_t bound(const booktool_run_t *run, const booktool_plan_t *plan, size_t member) {
    uint8_t kind = booktool_member_kind(run, member);
    uint32_t ref = booktool_member_ref(run, member);
    int64_t given = 0, allocation, sign;
    if (kind == RECON_REASON) {
        allocation = booktool_allocation(run, plan, member);
        sign = booktool_reason_sign(plan->why.reason);
        return sign * allocation < 0 ? BOOKTOOL_FAIL_SIGN : BOOKTOOL_FAIL_NONE;
    }
    if (!booktool_given(plan, kind, ref, &given)) return BOOKTOOL_FAIL_NONE;
    if (kind == RECON_REQUEST && booktool_open(run, kind, ref) == 0) return BOOKTOOL_FAIL_NONE;
    return given > booktool_magnitude(booktool_open(run, kind, ref)) ? BOOKTOOL_FAIL_OVER : BOOKTOOL_FAIL_NONE;
}

static uint8_t member_state(const booktool_run_t *run, const booktool_plan_t *plan, size_t member, uint8_t step) {
    uint8_t kind = booktool_member_kind(run, member);
    uint32_t ref = booktool_member_ref(run, member);
    switch (step) {
    case BOOKTOOL_FAIL_CLOSED: return closed_money(run, kind, ref) ? step : BOOKTOOL_FAIL_NONE;
    case BOOKTOOL_FAIL_HELD: return nothing_open(run, kind, ref) ? step : BOOKTOOL_FAIL_NONE;
    case BOOKTOOL_FAIL_VOIDED: return booktool_voided(run, kind, ref) ? step : BOOKTOOL_FAIL_NONE;
    case BOOKTOOL_FAIL_UNUSABLE: return usability(run, plan, member);
    default: return bound(run, plan, member);
    }
}

static booktool_failure_t first_member_failing(const booktool_run_t *run, const booktool_plan_t *plan) {
    static const uint8_t steps[] = {BOOKTOOL_FAIL_CLOSED, BOOKTOOL_FAIL_HELD, BOOKTOOL_FAIL_VOIDED,
                                    BOOKTOOL_FAIL_UNUSABLE, BOOKTOOL_FAIL_OVER};
    size_t step, member;
    for (step = 0; step < sizeof steps; step++) {
        for (member = 0; member < plan->n_members; member++) {
            uint8_t found = member_state(run, plan, member, steps[step]);
            if (found != BOOKTOOL_FAIL_NONE) return failing(found, member);
        }
    }
    return passing();
}

static int32_t match_month(const booktool_run_t *run, const booktool_plan_t *plan) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        uint8_t kind = booktool_member_kind(run, member);
        if (!booktool_is_money(kind)) continue;
        return eutime_month_first(booktool_money_day(run, kind, booktool_member_ref(run, member)));
    }
    return 0;
}

static booktool_failure_t span(const booktool_run_t *run, const booktool_plan_t *plan) {
    int32_t month = match_month(run, plan);
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        uint8_t kind = booktool_member_kind(run, member);
        int32_t own;
        if (!booktool_is_money(kind)) continue;
        own = eutime_month_first(booktool_money_day(run, kind, booktool_member_ref(run, member)));
        if (own != month && own != eutime_month_next(month)) return failing(BOOKTOOL_FAIL_SPAN, member);
    }
    return passing();
}

static booktool_failure_t balance(const booktool_run_t *run, const booktool_plan_t *plan) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        if (booktool_member_kind(run, member) != RECON_REASON) continue;
        if (booktool_allocation(run, plan, member) == 0) return failing(BOOKTOOL_FAIL_NOTHING_TO_BALANCE, member);
    }
    if (booktool_money_sum(run, plan) + booktool_explained_sum(run, plan) != 0) {
        return failing(BOOKTOOL_FAIL_UNBALANCED, 0);
    }
    return passing();
}

static booktool_failure_t needs(const booktool_plan_t *plan) {
    const booktool_why_t *why = &plan->why;
    bool shift_pay = why->reason == RECON_REASON_UNDOCUMENTED && why->undocumented == RECON_UNDOCUMENTED_SHIFT_PAY;
    if ((why->reason == RECON_REASON_CARD_INCOME || shift_pay) && why->night == 0) {
        return failing(BOOKTOOL_FAIL_NIGHT, 0);
    }
    if (shift_pay && why->payee == 0) return failing(BOOKTOOL_FAIL_PAYEE, 0);
    if (why->reason == RECON_REASON_OTHER && why->note.len == 0) return failing(BOOKTOOL_FAIL_NOTE, 0);
    return passing();
}

booktool_failure_t booktool_check(const booktool_run_t *run, const booktool_plan_t *plan) {
    booktool_failure_t failure = first_member_failing(run, plan);
    if (failure.kind == BOOKTOOL_FAIL_NONE) failure = span(run, plan);
    if (failure.kind == BOOKTOOL_FAIL_NONE) failure = balance(run, plan);
    if (failure.kind == BOOKTOOL_FAIL_NONE) failure = needs(plan);
    return failure;
}

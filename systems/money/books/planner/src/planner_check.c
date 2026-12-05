#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/planner/src/planner_glue.h"

static bool planner_closed_money(const planner_run *run, uint8_t kind, uint32_t ref) {
    if (!rules_is_money(kind)) return false;
    return monthend_month_closed(run->months, rules_money_day(&run->rules, kind, ref));
}

static int64_t planner_request_base(const planner_run *run, uint32_t request) {
    const money_bank_request *record = money_bank_request_of(run->rules.bank, request);
    uint32_t invoice = 0;
    if (record == NULL || money_invoices_of_request(run->rules.invoices, request, &invoice, 1) != 0) return 0;
    return record->amount_cents;
}

static int64_t planner_base(const planner_run *run, uint8_t kind, uint32_t ref) {
    switch (kind) {
    case BOOKS_MEMBER_LINE: return rules_line_euro(&run->rules, ref);
    case BOOKS_MEMBER_CASH: return rules_cash_signed(&run->rules, ref);
    case BOOKS_MEMBER_INVOICE: return money_invoices_gross_cents(run->rules.invoices, ref);
    case BOOKS_MEMBER_REQUEST: return planner_request_base(run, ref);
    default: return 0;
    }
}

static bool planner_nothing_open(const planner_run *run, uint8_t kind, uint32_t ref) {
    return planner_base(run, kind, ref) != 0 && rules_open(&run->rules, kind, ref) == 0;
}

static bool planner_invoice_usable(const planner_run *run, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(run->rules.invoices, invoice);
    if (record == NULL || money_invoices_state_of(run->rules.invoices, invoice) != INVOICES_READ) return false;
    return record->kind != INVOICES_KIND_PROFORMA && money_invoices_gross_cents(run->rules.invoices, invoice) != 0;
}

static bool planner_request_usable(const planner_run *run, uint32_t request) {
    int32_t paid_day = 0;
    money_bank_request_status status = money_bank_request_state(run->rules.bank, request, &paid_day);
    return status == MONEY_BANK_REQUESTED || status == MONEY_BANK_PAID;
}

static bool planner_corrections_only(const planner_run *run, const rules_plan *plan) {
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        const books_match_member *held = &plan->members[member];
        const money_ledger_shared_record *entry = NULL;
        if (!rules_is_money(held->kind)) continue;
        if (held->kind == BOOKS_MEMBER_CASH) entry = money_ledger_shared_entry(run->rules.ledger, held->ref);
        if (entry == NULL || entry->kind != LEDGER_SHARED_KIND_CORRECTION) return false;
    }
    return true;
}

static uint8_t planner_paper_usability(const planner_run *run, uint8_t kind, uint32_t ref) {
    if (kind == BOOKS_MEMBER_INVOICE) return planner_invoice_usable(run, ref) ? PLANNER_FAIL_NONE : PLANNER_FAIL_UNUSABLE;
    return planner_request_usable(run, ref) ? PLANNER_FAIL_NONE : PLANNER_FAIL_CANCELLED;
}

static uint8_t planner_usability(const planner_run *run, const rules_plan *plan, uint32_t member) {
    uint8_t kind = plan->members[member].kind;
    uint32_t ref = plan->members[member].ref;
    if (kind == BOOKS_MEMBER_LINE || kind == BOOKS_MEMBER_CASH) {
        return planner_base(run, kind, ref) != 0 ? PLANNER_FAIL_NONE : PLANNER_FAIL_UNUSABLE;
    }
    if (kind == BOOKS_MEMBER_INVOICE || kind == BOOKS_MEMBER_REQUEST) return planner_paper_usability(run, kind, ref);
    if (plan->reason != BOOKS_REASON_COUNT_DIFFERENCE || planner_corrections_only(run, plan)) return PLANNER_FAIL_NONE;
    return PLANNER_FAIL_UNUSABLE;
}

static uint8_t planner_reason_bound(const planner_run *run, const rules_plan *plan, uint32_t member) {
    int64_t allocation = 0, sign = rules_reason_sign(plan->reason);
    if (!rules_allocation(&run->rules, plan, member, &allocation)) return PLANNER_FAIL_NONE;
    if ((sign > 0 && allocation < 0) || (sign < 0 && allocation > 0)) return PLANNER_FAIL_SIGN;
    return PLANNER_FAIL_NONE;
}

static uint8_t planner_bound(const planner_run *run, const rules_plan *plan, uint32_t member) {
    uint8_t kind = plan->members[member].kind;
    uint32_t ref = plan->members[member].ref;
    int64_t given = 0, open;
    if (kind == BOOKS_MEMBER_REASON) return planner_reason_bound(run, plan, member);
    if (!rules_given(plan, member, &given)) return PLANNER_FAIL_NONE;
    open = rules_open(&run->rules, kind, ref);
    if (kind == BOOKS_MEMBER_REQUEST && open == 0) return PLANNER_FAIL_NONE;
    return given > planner_magnitude(open) ? PLANNER_FAIL_OVER : PLANNER_FAIL_NONE;
}

static uint8_t planner_member_state(const planner_run *run, const rules_plan *plan, uint32_t member, uint8_t step) {
    uint8_t kind = plan->members[member].kind;
    uint32_t ref = plan->members[member].ref;
    switch (step) {
    case PLANNER_FAIL_CLOSED: return planner_closed_money(run, kind, ref) ? step : PLANNER_FAIL_NONE;
    case PLANNER_FAIL_HELD: return planner_nothing_open(run, kind, ref) ? step : PLANNER_FAIL_NONE;
    case PLANNER_FAIL_VOIDED: return rules_voided(&run->rules, kind, ref) ? step : PLANNER_FAIL_NONE;
    case PLANNER_FAIL_UNUSABLE: return planner_usability(run, plan, member);
    default: return planner_bound(run, plan, member);
    }
}

static planner_failure planner_first_failing(const planner_run *run, const rules_plan *plan) {
    static const uint8_t steps[] = {PLANNER_FAIL_CLOSED, PLANNER_FAIL_HELD, PLANNER_FAIL_VOIDED, PLANNER_FAIL_UNUSABLE,
                                    PLANNER_FAIL_OVER};
    for (uint32_t step = 0; step < sizeof steps; step++) {
        for (uint32_t member = 0; member < planner_members_used(plan); member++) {
            uint8_t found = planner_member_state(run, plan, member, steps[step]);
            if (found != PLANNER_FAIL_NONE) return planner_failing(found, member, 0, 0);
        }
    }
    return planner_failing(PLANNER_FAIL_NONE, 0, 0, 0);
}

int32_t planner_match_month(const planner_run *run, const rules_plan *plan) {
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        const books_match_member *held = &plan->members[member];
        if (rules_is_money(held->kind)) return eutime_month_first(rules_money_day(&run->rules, held->kind, held->ref));
    }
    return 0;
}

static planner_failure planner_span(const planner_run *run, const rules_plan *plan) {
    int32_t month = planner_match_month(run, plan);
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        const books_match_member *held = &plan->members[member];
        int32_t own;
        if (!rules_is_money(held->kind)) continue;
        own = eutime_month_first(rules_money_day(&run->rules, held->kind, held->ref));
        if (own != month && own != eutime_month_next(month)) return planner_failing(PLANNER_FAIL_SPAN, member, 0, 0);
    }
    return planner_failing(PLANNER_FAIL_NONE, 0, 0, 0);
}

bool planner_sums_of(const planner_run *run, const rules_plan *plan, int64_t *money, int64_t *explained) {
    return rules_money_sum(&run->rules, plan, money) && rules_explained_sum(&run->rules, plan, explained);
}

static planner_failure planner_balance(const planner_run *run, const rules_plan *plan) {
    int64_t money = 0, explained = 0, total = 0, allocation = 0;
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        if (plan->members[member].kind != BOOKS_MEMBER_REASON) continue;
        if (!rules_allocation(&run->rules, plan, member, &allocation)) return planner_failing(PLANNER_FAIL_UNBALANCED, 0, 0, 0);
        if (allocation == 0) return planner_failing(PLANNER_FAIL_NOTHING_TO_BALANCE, member, 0, 0);
    }
    if (!planner_sums_of(run, plan, &money, &explained) || !planner_add_checked(money, explained, &total) || total != 0) {
        return planner_failing(PLANNER_FAIL_UNBALANCED, 0, 0, 0);
    }
    return planner_failing(PLANNER_FAIL_NONE, 0, 0, 0);
}

static planner_failure planner_needs(const planner_run *run, const rules_plan *plan) {
    bool shift_pay = plan->reason == BOOKS_REASON_UNDOCUMENTED && plan->undocumented == BOOKS_UNDOCUMENTED_SHIFT_PAY;
    if ((plan->reason == BOOKS_REASON_CARD_INCOME || shift_pay) && plan->night == 0) {
        return planner_failing(PLANNER_FAIL_NIGHT, 0, 0, 0);
    }
    if (shift_pay && plan->payee == 0u) return planner_failing(PLANNER_FAIL_PAYEE, 0, 0, 0);
    if (plan->reason == BOOKS_REASON_OTHER && run->why.note.len == 0u) return planner_failing(PLANNER_FAIL_NOTE, 0, 0, 0);
    return planner_failing(PLANNER_FAIL_NONE, 0, 0, 0);
}

planner_failure planner_check(const planner_run *run, const rules_plan *plan) {
    planner_failure failure = planner_first_failing(run, plan);
    if (failure.kind == PLANNER_FAIL_NONE) failure = planner_span(run, plan);
    if (failure.kind == PLANNER_FAIL_NONE) failure = planner_balance(run, plan);
    if (failure.kind == PLANNER_FAIL_NONE) failure = planner_needs(run, plan);
    return failure;
}

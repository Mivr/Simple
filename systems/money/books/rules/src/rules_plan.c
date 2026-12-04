#include <string.h>

#include "systems/money/books/rules/src/rules_part.h"

void rules_plan_clear(rules_plan *plan) {
    if (plan != NULL) memset(plan, 0, sizeof *plan);
}

bool rules_plan_add(rules_plan *plan, uint8_t kind, uint32_t ref) {
    books_match_member *member;
    if (plan == NULL || plan->count >= RULES_PLAN_MAX) return false;
    member = &plan->members[plan->count++];
    memset(member, 0, sizeof *member);
    member->kind = kind;
    member->ref = ref;
    return true;
}

static uint32_t rules_members_used(const rules_plan *plan) {
    return plan->count < RULES_PLAN_MAX ? plan->count : RULES_PLAN_MAX;
}

bool rules_given(const rules_plan *plan, uint32_t member, int64_t *cents) {
    const books_match_member *held;
    if (plan == NULL || cents == NULL || member >= rules_members_used(plan)) return false;
    held = &plan->members[member];
    if (held->amount_given == 0 || held->amount_cents < 0 || held->amount_cents > BOOKS_AMOUNT_MAX_CENTS) return false;
    *cents = held->amount_cents;
    return true;
}

static int64_t rules_signed_like(int64_t open, int64_t given) {
    return open < 0 ? -given : given;
}

static int64_t rules_member_allocation(const rules_inputs *reads, const rules_plan *plan, uint32_t member) {
    uint8_t kind = plan->members[member].kind;
    uint32_t ref = plan->members[member].ref;
    int64_t given = 0, open;
    if (kind == BOOKS_MEMBER_REASON) return 0;
    open = rules_open(reads, kind, ref);
    if (kind == BOOKS_MEMBER_REQUEST && open == 0) return 0;
    if (!rules_given(plan, member, &given)) return open;
    if (kind == BOOKS_MEMBER_INVOICE) return rules_signed_like(money_invoices_gross_cents(reads->invoices, ref), given);
    if (kind == BOOKS_MEMBER_LINE) return rules_signed_like(rules_line_euro(reads, ref), given);
    if (kind == BOOKS_MEMBER_CASH) return rules_signed_like(rules_cash_signed(reads, ref), given);
    return given;
}

static bool rules_others_sum(const rules_inputs *reads, const rules_plan *plan, int64_t *sum) {
    uint32_t used = rules_members_used(plan);
    *sum = 0;
    for (uint32_t member = 0; member < used; member++) {
        if (!rules_add_checked(*sum, rules_member_allocation(reads, plan, member), sum)) return false;
    }
    return true;
}

static bool rules_reason_allocation(const rules_inputs *reads, const rules_plan *plan, uint32_t member, int64_t *cents) {
    int64_t given = 0, others = 0, sign = rules_reason_sign(plan->reason);
    if (!rules_others_sum(reads, plan, &others) || others == INT64_MIN) return false;
    if (!rules_given(plan, member, &given)) {
        *cents = -others;
        return true;
    }
    if (sign == 0) sign = -others < 0 ? -1 : 1;
    *cents = sign * given;
    return true;
}

bool rules_allocation(const rules_inputs *reads, const rules_plan *plan, uint32_t member, int64_t *cents) {
    if (reads == NULL || plan == NULL || cents == NULL || member >= rules_members_used(plan)) return false;
    if (plan->members[member].kind == BOOKS_MEMBER_REASON) return rules_reason_allocation(reads, plan, member, cents);
    *cents = rules_member_allocation(reads, plan, member);
    return true;
}

static bool rules_sum_where(const rules_inputs *reads, const rules_plan *plan, bool money, int64_t *sum) {
    int64_t allocation = 0;
    if (reads == NULL || plan == NULL || sum == NULL) return false;
    *sum = 0;
    for (uint32_t member = 0; member < rules_members_used(plan); member++) {
        if (rules_is_money(plan->members[member].kind) != money) continue;
        if (!rules_allocation(reads, plan, member, &allocation)) return false;
        if (!rules_add_checked(*sum, allocation, sum)) return false;
    }
    return true;
}

bool rules_money_sum(const rules_inputs *reads, const rules_plan *plan, int64_t *sum) {
    return rules_sum_where(reads, plan, true, sum);
}

bool rules_explained_sum(const rules_inputs *reads, const rules_plan *plan, int64_t *sum) {
    return rules_sum_where(reads, plan, false, sum);
}

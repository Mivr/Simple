#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/planner/src/planner_glue.h"

int32_t planner_day_or_zero(int32_t day) {
    return day >= 0 && day <= BOOKS_DAY_MAX ? day : 0;
}

static int32_t planner_first_money_day(const planner_run *run, const rules_plan *plan) {
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        const books_match_member *held = &plan->members[member];
        if (rules_is_money(held->kind)) return rules_money_day(&run->rules, held->kind, held->ref);
    }
    return 0;
}

static int32_t planner_failure_day(const planner_run *run, const rules_plan *plan, const planner_failure *failure) {
    const recon_match *match = failure->match == 0u ? NULL : recon_match_of(run->rules.matches, failure->match);
    const books_match_member *held = failure->member < planner_members_used(plan) ? &plan->members[failure->member] : NULL;
    if (held != NULL && rules_is_money(held->kind)) return rules_money_day(&run->rules, held->kind, held->ref);
    if (match != NULL) return match->month_day;
    return planner_first_money_day(run, plan);
}

static void planner_failure_sums(const planner_run *run, const rules_plan *plan, books_answered *answered) {
    int64_t money = 0, explained = 0;
    if (!planner_sums_of(run, plan, &money, &explained)) return;
    answered->money_cents = money;
    answered->explained_cents = explained;
}

static void planner_failure_member(const planner_run *run, const rules_plan *plan, const planner_failure *failure,
                                   books_answered *answered) {
    const books_match_member *held;
    if (failure->member >= planner_members_used(plan)) return;
    held = &plan->members[failure->member];
    answered->item_kind = held->kind <= BOOKS_MEMBER_REASON ? held->kind : 0u;
    answered->subject = held->ref;
    if (failure->kind == PLANNER_FAIL_OVER) answered->amount_cents = planner_magnitude(rules_open(&run->rules, held->kind, held->ref));
    if (failure->kind == PLANNER_FAIL_HELD) answered->match = rules_first_match_of(&run->rules, held->kind, held->ref);
}

void planner_refuse_plan(planner_run *run, const rules_plan *plan, const planner_failure *failure,
                         books_answered *answered) {
    if (answered->count == 0u) answered->count = planner_members_used(plan);
    answered->reason = plan->reason;
    planner_failure_member(run, plan, failure, answered);
    if (failure->kind == PLANNER_FAIL_UNBALANCED) planner_failure_sums(run, plan, answered);
    if (failure->kind == PLANNER_FAIL_CLOSED || failure->kind == PLANNER_FAIL_SPAN ||
        (failure->kind == PLANNER_FAIL_REJECTED && failure->reason == BOOKS_RECON_REJECT_CLOSED)) {
        answered->month_day = planner_day_or_zero(planner_failure_day(run, plan, failure));
    }
    if (failure->kind == PLANNER_FAIL_SPAN) {
        answered->from_day = planner_day_or_zero(planner_match_month(run, plan));
    }
    if (failure->kind == PLANNER_FAIL_NOT_RECORDED) {
        answered->outcome = BOOKS_OUTCOME_BROKEN;
        planner_answer(run, answered, 0);
        return;
    }
    planner_refuse(run, answered, failure);
}

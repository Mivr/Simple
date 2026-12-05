#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

static int32_t view_match_first_money_day(const view_match_subject *subject, const rules_plan *plan) {
    for (uint32_t member = 0; member < view_match_members_in(plan); member++) {
        if (rules_is_money(plan->members[member].kind)) {
            return rules_money_day(&subject->rules, plan->members[member].kind, plan->members[member].ref);
        }
    }
    return 0;
}

static int32_t view_match_member_day(const view_match_subject *subject, const view_match_pick *pick) {
    const planner_outcome *outcome = &pick->outcome;
    const recon_match *match = outcome->match == 0u ? NULL : recon_match_of(subject->reads.matches, outcome->match);
    const books_match_member *member = outcome->member < view_match_members_in(&pick->plan)
                                           ? &pick->plan.members[outcome->member] : NULL;
    if (member != NULL && rules_is_money(member->kind)) return rules_money_day(&subject->rules, member->kind, member->ref);
    if (match != NULL) return match->month_day;
    return view_match_first_money_day(subject, &pick->plan);
}

static void view_match_pick_sums(const view_match_subject *subject, const view_match_pick *pick, view_match_failure *failure) {
    int64_t money = 0;
    int64_t explained = 0;
    (void)rules_money_sum(&subject->rules, &pick->plan, &money);
    (void)rules_explained_sum(&subject->rules, &pick->plan, &explained);
    failure->money = money;
    failure->explained = explained;
}

static void view_match_pick_member(const view_match_subject *subject, const view_match_pick *pick, view_match_failure *failure) {
    const books_match_member *member;
    if (pick->outcome.member >= view_match_members_in(&pick->plan)) return;
    member = &pick->plan.members[pick->outcome.member];
    failure->member_kind = member->kind;
    failure->member_ref = member->ref;
    if (failure->kind == PLANNER_FAIL_HELD) failure->match = rules_first_match_of(&subject->rules, member->kind, member->ref);
    if (failure->kind == PLANNER_FAIL_OVER) {
        failure->open = view_match_magnitude(rules_open(&subject->rules, member->kind, member->ref));
    }
}

static view_match_failure view_match_pick_failure(const view_match_subject *subject, const view_match_pick *pick) {
    const planner_outcome *outcome = &pick->outcome;
    const recon_match *held = outcome->match == 0u ? NULL : recon_match_of(subject->reads.matches, outcome->match);
    view_match_failure failure = {.kind = outcome->failure, .plan_reason = pick->plan.reason, .match = outcome->match,
                                  .members = view_match_members_in(&pick->plan)};
    if (outcome->failure == PLANNER_FAIL_REJECTED) failure.reject = (uint8_t)outcome->aux;
    if (held != NULL) failure.held = held->n_members;
    view_match_pick_member(subject, pick, &failure);
    view_match_pick_sums(subject, pick, &failure);
    failure.day = view_match_member_day(subject, pick);
    failure.match_day = held != NULL ? held->month_day : view_match_first_money_day(subject, &pick->plan);
    return failure;
}

void view_match_put_apply_failure(rows *builder, const view_match_subject *subject, const view_match_pick *pick) {
    view_match_failure failure = view_match_pick_failure(subject, pick);
    view_match_put_failure(builder, &failure);
}

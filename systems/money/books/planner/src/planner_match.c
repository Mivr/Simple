#include <string.h>

#include "systems/money/books/planner/src/planner_glue.h"

enum { PLANNER_EACH_MODE = 1 };

static bool planner_match_holds(const books_match *event, uint32_t tail_bytes) {
    uint32_t members = (uint32_t)event->member_count + (event->reason != 0u ? 1u : 0u);
    if (!planner_call_holds(&event->call) || event->reserved[0] != 0u || event->reserved[1] != 0u) return false;
    if (event->member_count == 0u || members > BOOKS_MATCH_MEMBERS_MAX) return false;
    if (event->note_len > BOOKS_NOTE_MAX || event->each > 1u || event->reason_cents_given > 1u) return false;
    return tail_bytes == (uint32_t)event->member_count * sizeof(books_match_member);
}

static void planner_plan_of(planner_run *run, const books_match *event, const unsigned char *tail) {
    rules_plan *plan = &run->scratch->plan;
    books_match_member *reason;
    rules_plan_clear(plan);
    plan->reason = event->reason;
    plan->undocumented = event->undocumented;
    plan->night = event->night;
    plan->payee = event->payee;
    for (uint32_t member = 0; member < event->member_count && plan->count < RULES_PLAN_MAX; member++) {
        memcpy(&plan->members[plan->count++], tail + (size_t)member * sizeof(books_match_member),
               sizeof(books_match_member));
    }
    if (event->reason == 0u || plan->count >= RULES_PLAN_MAX) return;
    reason = &plan->members[plan->count++];
    memset(reason, 0, sizeof *reason);
    reason->kind = BOOKS_MEMBER_REASON;
    reason->amount_cents = event->reason_cents_given != 0u ? event->reason_cents : 0;
    reason->amount_given = event->reason_cents_given;
}

static void planner_match_one(planner_run *run, books_answered *answered) {
    const rules_plan *plan = &run->scratch->plan;
    planner_failure failure = planner_check(run, plan);
    if (failure.kind == PLANNER_FAIL_NONE) failure = planner_commit(run, plan);
    if (failure.kind != PLANNER_FAIL_NONE) {
        planner_refuse_plan(run, plan, &failure, answered);
        return;
    }
    planner_notes_clear(run);
    planner_link(run, plan, failure.match);
    answered->match = failure.match;
    answered->count = planner_members_used(plan);
    answered->reason = plan->reason;
    planner_answer(run, answered, planner_put_notes(run, planner_members_used(plan)));
}

static uint32_t planner_each_count(const rules_plan *plan) {
    uint32_t count = 0;
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        if (rules_is_money(plan->members[member].kind)) count++;
    }
    return count;
}

static void planner_each_plan(const rules_plan *whole, uint32_t position, rules_plan *plan) {
    uint32_t seen = 0;
    *plan = *whole;
    plan->count = 0;
    for (uint32_t member = 0; member < planner_members_used(whole); member++) {
        if (!rules_is_money(whole->members[member].kind) || seen++ != position) continue;
        plan->members[plan->count++] = whole->members[member];
    }
    for (uint32_t member = 0; member < planner_members_used(whole); member++) {
        if (whole->members[member].kind != BOOKS_MEMBER_REASON || plan->count >= 2u) continue;
        plan->members[plan->count++] = whole->members[member];
    }
}

static bool planner_each_checked(planner_run *run, uint32_t count, books_answered *answered) {
    for (uint32_t position = 0; position < count; position++) {
        planner_failure failure;
        planner_each_plan(&run->scratch->plan, position, &run->scratch->each);
        failure = planner_check(run, &run->scratch->each);
        if (failure.kind == PLANNER_FAIL_NONE) continue;
        planner_refuse_plan(run, &run->scratch->each, &failure, answered);
        return false;
    }
    return true;
}

static bool planner_each_committed(planner_run *run, uint32_t count, books_answered *answered, uint32_t *first) {
    for (uint32_t position = 0; position < count; position++) {
        planner_failure failure;
        planner_each_plan(&run->scratch->plan, position, &run->scratch->each);
        failure = planner_commit(run, &run->scratch->each);
        if (failure.kind != PLANNER_FAIL_NONE) {
            answered->offset = position;
            planner_refuse_plan(run, &run->scratch->each, &failure, answered);
            return false;
        }
        if (position == 0u) *first = failure.match;
    }
    return true;
}

static void planner_match_each(planner_run *run, books_answered *answered) {
    uint32_t count = planner_each_count(&run->scratch->plan), first = 0;
    answered->status = PLANNER_EACH_MODE;
    answered->count = count;
    if (!planner_each_checked(run, count, answered)) return;
    answered->added = 1;
    if (!planner_each_committed(run, count, answered, &first)) return;
    answered->match = first;
    answered->offset = count;
    answered->reason = run->scratch->plan.reason;
    planner_answer(run, answered, 0);
}

void planner_on_match(const ev_view *view, const ev_head *head, const books_match *event, ev_out *out) {
    books_answered answered = planner_answer_of(&event->call, BOOKS_OUTCOME_DONE);
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    planner_run run;
    if (!planner_match_holds(event, tail_bytes) || tail == NULL) return;
    if (!planner_run_open(&run, view, head, out)) {
        planner_broken(out, &event->call);
        return;
    }
    run.person = event->call.ticket.person;
    run.why.note = (core_str_t){event->note, event->note_len};
    planner_plan_of(&run, event, tail);
    if (event->each != 0u) {
        planner_match_each(&run, &answered);
        return;
    }
    planner_match_one(&run, &answered);
}

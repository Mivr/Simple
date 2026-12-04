#include <string.h>

#include "systems/money/books/planner/src/planner_glue.h"

static bool planner_unmatch_holds(const books_unmatch *event, uint32_t tail_bytes) {
    if (!planner_call_holds(&event->call) || event->reserved != 0u) return false;
    if (event->match == 0u || event->match > BOOKS_MATCHES_MAX) return false;
    return event->why_len <= BOOKS_NOTE_MAX && tail_bytes == event->why_len;
}

static void planner_members_plan(planner_scratch *scratch, const recon_matches *book, uint32_t match) {
    const recon_member **listed = scratch->listed;
    rules_plan *plan = &scratch->plan;
    size_t count = recon_members_of(book, match, listed, RECON_MATCH_MEMBERS_MAX);
    rules_plan_clear(plan);
    for (size_t position = 0; position < count && position < RECON_MATCH_MEMBERS_MAX; position++) {
        (void)rules_plan_add(plan, listed[position]->kind, listed[position]->ref);
        if (listed[position]->kind == BOOKS_MEMBER_REASON) plan->reason = listed[position]->reason;
    }
}

static int32_t planner_closed_money_day(const planner_run *run, const rules_plan *plan) {
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        const books_match_member *held = &plan->members[member];
        int32_t day;
        if (!rules_is_money(held->kind)) continue;
        day = rules_money_day(&run->rules, held->kind, held->ref);
        if (monthend_month_closed(run->months, day)) return day;
    }
    return 0;
}

static bool planner_unmatch_refused(planner_run *run, uint32_t match, books_answered *answered) {
    const recon_match *record = recon_match_of(run->rules.matches, match);
    int32_t closed = planner_closed_money_day(run, &run->scratch->plan);
    planner_failure failure = planner_failing(PLANNER_FAIL_DISSOLVED, 0, 0, match);
    if (record != NULL && (record->flags & RECON_MATCH_DISSOLVED) != 0u) {
        planner_refuse(run, answered, &failure);
        return true;
    }
    if (closed == 0) return false;
    failure.kind = PLANNER_FAIL_CLOSED;
    answered->month_day = planner_day_or_zero(closed);
    planner_refuse(run, answered, &failure);
    return true;
}

static bool planner_dissolve_refused(planner_run *run, const recon_dissolving *dissolving, books_answered *answered) {
    uint32_t match = dissolving->dissolved.match;
    uint8_t problem = recon_dissolve_check(&run->recon, dissolving);
    books_recon_rejected rejected = recon_rejected_dissolve(match, problem);
    planner_failure failure = planner_failing(PLANNER_FAIL_REJECTED, answered->count, problem, match);
    if (problem == RECON_VALID) return false;
    if (problem == RECON_UNCHECKED || !planner_emit_recon_rejected(run->out, &rejected)) {
        answered->outcome = BOOKS_OUTCOME_BROKEN;
        planner_answer(run, answered, 0);
        return true;
    }
    planner_refuse(run, answered, &failure);
    return true;
}

static recon_dissolving planner_dissolving_of(const planner_run *run, const books_unmatch *event, const unsigned char *tail) {
    recon_dissolving dissolving;
    memset(&dissolving, 0, sizeof dissolving);
    dissolving.dissolved.match = event->match;
    dissolving.dissolved.person = run->person;
    dissolving.dissolved.reason_len = (uint8_t)event->why_len;
    dissolving.reason = (core_str_t){(const char *)tail, event->why_len};
    dissolving.seconds = run->seconds;
    return dissolving;
}

static void planner_unmatch_run(planner_run *run, const books_unmatch *event, const unsigned char *tail,
                                books_answered *answered) {
    recon_dissolving dissolving = planner_dissolving_of(run, event, tail);
    const rules_plan *plan = &run->scratch->plan;
    planner_members_plan(run->scratch, run->rules.matches, event->match);
    answered->match = event->match;
    answered->count = planner_members_used(plan);
    answered->reason = plan->reason;
    if (planner_unmatch_refused(run, event->match, answered)) return;
    if (planner_dissolve_refused(run, &dissolving, answered)) return;
    if (!planner_emit_dissolved(run->out, &dissolving.dissolved, dissolving.reason)) return;
    planner_notes_clear(run);
    planner_unlink(run, plan, event->match);
    planner_answer(run, answered, planner_put_notes(run, planner_members_used(plan)));
}

void planner_on_unmatch(const ev_view *view, const ev_head *head, const books_unmatch *event, ev_out *out) {
    books_answered answered = planner_answer_of(&event->call, BOOKS_OUTCOME_DONE);
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    planner_run run;
    if (!planner_unmatch_holds(event, tail_bytes) || (tail == NULL && tail_bytes != 0u)) return;
    if (!planner_run_open(&run, view, head, out)) {
        planner_broken(out, &event->call);
        return;
    }
    run.person = event->call.ticket.person;
    planner_unmatch_run(&run, event, tail, &answered);
}

#include <string.h>

#include "systems/money/books/planner/src/planner_glue.h"

static bool planner_allocate(planner_run *run, const rules_plan *plan) {
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        if (!rules_allocation(&run->rules, plan, member, &run->scratch->allocations[member])) return false;
    }
    return true;
}

static books_recon_member_added planner_fact_of(const planner_run *run, const rules_plan *plan, uint32_t member,
                                                uint32_t match) {
    books_recon_member_added fact;
    memset(&fact, 0, sizeof fact);
    fact.match = match;
    fact.kind = plan->members[member].kind;
    fact.person = run->person;
    fact.amount_cents = run->scratch->allocations[member];
    if (fact.kind != BOOKS_MEMBER_REASON) {
        fact.ref = plan->members[member].ref;
        return fact;
    }
    fact.reason = plan->reason;
    fact.undocumented = plan->undocumented;
    fact.night = plan->night;
    fact.payee = plan->payee;
    return fact;
}

static recon_candidate planner_candidate_of(const planner_run *run, const rules_plan *plan, uint32_t member,
                                            uint32_t match) {
    recon_candidate candidate;
    memset(&candidate, 0, sizeof candidate);
    candidate.member = planner_fact_of(run, plan, member, match);
    candidate.seconds = run->seconds;
    if (candidate.member.kind == BOOKS_MEMBER_LINE) candidate.line = rules_line_facts(&run->rules, candidate.member.ref);
    if (candidate.member.kind != BOOKS_MEMBER_REASON || run->why.note.len == 0u) return candidate;
    candidate.member.note_len = (uint8_t)run->why.note.len;
    candidate.note = run->why.note;
    return candidate;
}

static bool planner_rejection_answered(planner_run *run, const books_recon_rejected *rejected) {
    if (run->scratch->rejected >= PLANNER_DRAFTED_MOST) return true;
    if (!planner_emit_recon_rejected(run->out, rejected)) return false;
    run->scratch->rejected++;
    return true;
}

static planner_failure planner_member_refused(planner_run *run, const recon_candidate *candidate, uint32_t member,
                                              uint8_t problem) {
    books_recon_rejected rejected = recon_rejected_member(&candidate->member, problem);
    if (problem == RECON_UNCHECKED) return planner_failing(PLANNER_FAIL_NOT_RECORDED, 0, 0, 0);
    if (!planner_rejection_answered(run, &rejected)) return planner_failing(PLANNER_FAIL_NOT_RECORDED, 0, 0, 0);
    if (member == 0u) return planner_failing(PLANNER_FAIL_REJECTED, 0, problem, 0);
    return planner_failing(PLANNER_FAIL_INCOMPLETE, member, 0, candidate->member.match);
}

static bool planner_record_member(planner_run *run, const books_recon_member_added *fact, core_str_t note) {
    if (!recon_draft_add(&run->scratch->draft, run->rules.matches, fact)) return false;
    return planner_put_member_added(run->out, fact, note);
}

planner_failure planner_commit(planner_run *run, const rules_plan *plan) {
    uint32_t match = 0;
    books_recon_member_added fact;
    if (!planner_allocate(run, plan)) return planner_failing(PLANNER_FAIL_NOT_RECORDED, 0, 0, 0);
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        recon_candidate candidate = planner_candidate_of(run, plan, member, match);
        uint8_t problem = recon_member_check(&run->recon, &run->scratch->draft, &candidate, &fact);
        if (problem != RECON_VALID) return planner_member_refused(run, &candidate, member, problem);
        if (!planner_record_member(run, &fact, candidate.note)) return planner_failing(PLANNER_FAIL_NOT_RECORDED, 0, 0, 0);
        if (member == 0u) match = fact.match;
    }
    return planner_failing(PLANNER_FAIL_NONE, 0, 0, match);
}

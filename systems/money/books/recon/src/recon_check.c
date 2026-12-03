#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/recon/src/recon_part.h"

static uint8_t note_problem(const recon_plan *plan, const books_recon_member_added *member) {
    if (member->note_len == 0 || !recon_plan_known(plan, member->match)) return RECON_VALID;
    return recon_plan_note_taken(plan, member->match) ? BOOKS_RECON_REJECT_BAD_FIELD : RECON_VALID;
}

static uint8_t known_problem(const recon_plan *plan, const recon_candidate *candidate) {
    const books_recon_member_added *member = &candidate->member;
    if (member->match == 0 && !recon_is_money(member->kind)) return BOOKS_RECON_REJECT_NO_MONEY;
    if (member->match != 0 && !recon_plan_known(plan, member->match)) return BOOKS_RECON_REJECT_UNKNOWN;
    if (recon_is_subject(member->kind) && !recon_subject_exists(plan->reads, candidate)) {
        return BOOKS_RECON_REJECT_UNKNOWN;
    }
    return RECON_VALID;
}

static uint8_t held_problem(const recon_plan *plan, const recon_candidate *candidate) {
    const books_recon_member_added *member = &candidate->member;
    uint8_t problem = known_problem(plan, candidate);
    if (problem != RECON_VALID || member->match == 0) return problem;
    if (!recon_plan_live(plan, member->match)) return BOOKS_RECON_REJECT_DISSOLVED;
    if (recon_plan_members(plan, member->match) >= RECON_MATCH_MEMBERS_MAX) return BOOKS_RECON_REJECT_MATCH_FULL;
    return recon_plan_holds(plan, member) ? BOOKS_RECON_REJECT_TWICE : RECON_VALID;
}

static bool count_difference_ok(const recon_plan *plan, const books_recon_member_added *member,
                                const recon_subject *seen) {
    if (member->match == 0) return true;
    if (member->kind == BOOKS_MEMBER_REASON && member->reason == BOOKS_REASON_COUNT_DIFFERENCE) {
        return recon_plan_money_all_corrections(plan, member->match);
    }
    if (!recon_is_money(member->kind) || !recon_plan_holds_count_difference(plan, member->match)) return true;
    return member->kind == BOOKS_MEMBER_CASH && seen->correction;
}

static bool sign_ok(uint8_t sign, int64_t amount) {
    switch (sign) {
    case RECON_SIGN_PLUS: return amount > 0;
    case RECON_SIGN_MINUS: return amount < 0;
    case RECON_SIGN_ZERO: return amount == 0;
    default: return amount != 0;
    }
}

static bool within_bound(const recon_plan *plan, const books_recon_member_added *member, const recon_subject *seen) {
    int64_t allocated = 0, total = 0;
    if (!seen->bounded) return true;
    if (!recon_plan_allocated(plan, member->kind, member->ref, &allocated)) return false;
    if (!recon_add_checked(allocated, member->amount_cents, &total)) return false;
    return total <= seen->bound && total >= -seen->bound;
}

static uint8_t value_problem(const recon_plan *plan, const books_recon_member_added *member,
                             const recon_subject *seen) {
    if (!seen->usable || !count_difference_ok(plan, member, seen)) return BOOKS_RECON_REJECT_NOT_USABLE;
    if (recon_is_money(member->kind) && !recon_day_ok(seen->day)) return BOOKS_RECON_REJECT_NOT_USABLE;
    if (!sign_ok(seen->sign, member->amount_cents)) return BOOKS_RECON_REJECT_SIGN;
    return within_bound(plan, member, seen) ? RECON_VALID : BOOKS_RECON_REJECT_OVER;
}

static bool in_span(const recon_plan *plan, uint32_t match, int32_t day) {
    int32_t month = eutime_month_first(day), opened = recon_plan_month(plan, match);
    if (match == 0) return true;
    return month == opened || month == eutime_month_next(opened);
}

static uint8_t month_problem(const recon_plan *plan, const books_recon_member_added *member,
                             const recon_subject *seen) {
    bool money = recon_is_money(member->kind);
    if (money && !in_span(plan, member->match, seen->day)) return BOOKS_RECON_REJECT_SPAN;
    if (money && recon_closed_has(plan->reads->closed, seen->day)) return BOOKS_RECON_REJECT_CLOSED;
    return recon_match_touches_closed(plan->reads, member->match) ? BOOKS_RECON_REJECT_CLOSED : RECON_VALID;
}

static uint8_t room_problem(const recon_plan *plan, const books_recon_member_added *member) {
    if (recon_plan_draft_count(plan) >= RECON_DRAFT_MAX) return BOOKS_RECON_REJECT_FULL;
    if (member->match == 0 && recon_plan_matches_used(plan) >= RECON_MATCHES_CAP) return BOOKS_RECON_REJECT_FULL;
    if (recon_members_used(plan->reads->book) + recon_plan_draft_count(plan) >= RECON_MEMBERS_CAP) {
        return BOOKS_RECON_REJECT_FULL;
    }
    if (recon_is_subject(member->kind) &&
        recon_plan_holders(plan, member->kind, member->ref) >= RECON_SUBJECT_MATCHES_MAX) {
        return BOOKS_RECON_REJECT_FULL;
    }
    return recon_plan_pool_free(plan) < member->note_len ? BOOKS_RECON_REJECT_TEXTS_FULL : RECON_VALID;
}

static uint8_t member_problem(const recon_plan *plan, const recon_candidate *candidate, recon_subject *seen) {
    const books_recon_member_added *member = &candidate->member;
    uint8_t problem = recon_member_fields(candidate);
    if (problem == RECON_VALID) problem = note_problem(plan, member);
    if (problem == RECON_VALID) problem = held_problem(plan, candidate);
    if (problem != RECON_VALID) return problem;
    recon_subject_view(plan->reads, candidate, seen);
    problem = value_problem(plan, member, seen);
    if (problem == RECON_VALID) problem = month_problem(plan, member, seen);
    if (problem == RECON_VALID) problem = room_problem(plan, member);
    return problem;
}

uint8_t recon_member_check(const recon_reads *reads, const recon_draft *draft, const recon_candidate *candidate,
                           books_recon_member_added *fact) {
    recon_plan plan = {.reads = reads, .draft = draft};
    recon_subject seen;
    uint8_t problem;
    if (!recon_reads_ready(reads) || draft == NULL || candidate == NULL || fact == NULL) return RECON_UNCHECKED;
    problem = member_problem(&plan, candidate, &seen);
    if (problem != RECON_VALID) return problem;
    *fact = candidate->member;
    if (fact->match == 0) fact->match = recon_plan_matches_used(&plan) + 1u;
    if (recon_is_money(fact->kind)) fact->night = seen.day;
    return RECON_VALID;
}

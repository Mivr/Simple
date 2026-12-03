#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/recon/src/recon_part.h"

uint32_t recon_plan_draft_count(const recon_plan *plan) {
    return plan->draft->count < RECON_DRAFT_MAX ? plan->draft->count : RECON_DRAFT_MAX;
}

static uint32_t opened(const recon_plan *plan) {
    return plan->draft->opened < RECON_MATCHES_CAP ? plan->draft->opened : RECON_MATCHES_CAP;
}

uint32_t recon_plan_matches_used(const recon_plan *plan) {
    return recon_matches_used(plan->reads->book) + opened(plan);
}

static bool drafted(const recon_plan *plan, uint32_t match) {
    uint32_t used = recon_matches_used(plan->reads->book);
    return match > used && match <= used + opened(plan);
}

bool recon_plan_known(const recon_plan *plan, uint32_t match) {
    return recon_match_of(plan->reads->book, match) != NULL || drafted(plan, match);
}

bool recon_plan_live(const recon_plan *plan, uint32_t match) {
    return recon_live(recon_match_of(plan->reads->book, match)) || drafted(plan, match);
}

uint32_t recon_plan_members(const recon_plan *plan, uint32_t match) {
    const recon_match *record = recon_match_of(plan->reads->book, match);
    uint32_t count = record == NULL ? 0 : record->n_members;
    for (uint32_t position = 0; position < recon_plan_draft_count(plan); position++) {
        if (plan->draft->member[position].match == match) count++;
    }
    return count;
}

int32_t recon_plan_month(const recon_plan *plan, uint32_t match) {
    const recon_match *record = recon_match_of(plan->reads->book, match);
    if (record != NULL) return record->month_day;
    for (uint32_t position = 0; position < recon_plan_draft_count(plan); position++) {
        const books_recon_member_added *member = &plan->draft->member[position];
        if (member->match == match) return eutime_month_first(member->night);
    }
    return 0;
}

static bool same_member(const books_recon_member_added *held, const books_recon_member_added *member) {
    if (held->kind != member->kind) return false;
    if (member->kind != BOOKS_MEMBER_REASON) return held->ref == member->ref;
    return held->reason == member->reason && held->night == member->night && held->payee == member->payee;
}

bool recon_plan_holds(const recon_plan *plan, const books_recon_member_added *member) {
    if (recon_holds(plan->reads->book, member->match, member)) return true;
    for (uint32_t position = 0; position < recon_plan_draft_count(plan); position++) {
        const books_recon_member_added *held = &plan->draft->member[position];
        if (held->match == member->match && same_member(held, member)) return true;
    }
    return false;
}

bool recon_plan_note_taken(const recon_plan *plan, uint32_t match) {
    const recon_text_ref *ref = recon_text_ref_of(plan->reads->book, match, BOOKS_RECON_TEXT_NOTE);
    if (ref != NULL && ref->state != RECON_TEXT_EMPTY) return true;
    for (uint32_t position = 0; position < recon_plan_draft_count(plan); position++) {
        const books_recon_member_added *held = &plan->draft->member[position];
        if (held->match == match && held->note_len > 0) return true;
    }
    return false;
}

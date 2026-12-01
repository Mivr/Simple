#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/recon/src/recon_internal.h"

void recon_count_rejected(recon_slice_t *slice) {
    if (slice->n_rejected < UINT32_MAX) slice->n_rejected++;
}

static bool opens_ok(const recon_member_t *member) {
    return recon_is_money(member->kind) && eutime_month_first(member->night) != 0;
}

static bool placeable(const recon_slice_t *slice, const recon_member_t *member) {
    uint32_t used = recon_matches_used(slice);
    const recon_match_t *match = recon_match(slice, member->match);
    if (member->kind < RECON_LINE || member->kind > RECON_REASON) return false;
    if (recon_is_subject(member->kind) && (member->ref == 0 || member->ref > recon_subject_cap(member->kind))) {
        return false;
    }
    if (recon_members_used(slice) >= RECON_MEMBERS_CAP) return false;
    if (member->match == used + 1u) return used < RECON_MATCHES_CAP && opens_ok(member);
    return recon_live(match) && match->n_members < RECON_MATCH_MEMBERS_MAX;
}

static void open_match(recon_slice_t *slice, const recon_member_t *member) {
    recon_match_t *match = &slice->matches[member->match - 1u];
    memset(match, 0, sizeof *match);
    match->month_day = eutime_month_first(member->night);
    match->opened_by = member->person;
    slice->n_matches = member->match;
}

static void allocate(recon_slice_t *slice, uint8_t kind, uint32_t ref, int64_t amount) {
    if (ref == 0 || ref > recon_subject_cap(kind)) return;
    switch (kind) {
    case RECON_LINE: slice->line_allocated[ref - 1u] += amount; break;
    case RECON_CASH: slice->cash_allocated[ref - 1u] += amount; break;
    case RECON_INVOICE: slice->invoice_allocated[ref - 1u] += amount; break;
    case RECON_REQUEST: slice->request_allocated[ref - 1u] += amount; break;
    default: break;
    }
}

static void append_member(recon_slice_t *slice, const recon_member_t *member) {
    uint32_t index = recon_members_used(slice);
    recon_member_rec_t *record = &slice->members[index];
    recon_match_t *match = &slice->matches[member->match - 1u];
    memset(record, 0, sizeof *record);
    record->match = member->match;
    record->ref = member->ref;
    record->night = member->night;
    record->payee = member->payee;
    record->decided_by = member->person;
    record->amount_cents = member->amount_cents;
    record->kind = member->kind;
    record->reason = member->reason;
    record->undocumented = member->undocumented;
    if (match->last != 0) slice->members[match->last - 1u].next = index + 1u;
    if (match->first == 0) match->first = index + 1u;
    match->last = index + 1u;
    match->n_members++;
    slice->n_members = index + 1u;
}

static void add_member(recon_slice_t *slice, const recon_member_t *member) {
    recon_match_t *match = &slice->matches[member->match - 1u];
    bool counted = match->n_members > 0 && (match->flags & RECON_MATCH_BALANCED) == 0;
    if (counted) recon_mark(slice, member->match, false);
    append_member(slice, member);
    match->sum_cents += member->amount_cents;
    allocate(slice, member->kind, member->ref, member->amount_cents);
    if (match->sum_cents == 0) {
        match->flags = (uint16_t)(match->flags | RECON_MATCH_BALANCED);
    } else {
        match->flags = (uint16_t)(match->flags & ~RECON_MATCH_BALANCED);
        recon_mark(slice, member->match, true);
    }
    recon_declare(slice, member->match, RECON_TEXT_NOTE, member->note_len);
}

void recon_fold_member(recon_slice_t *slice, const ev_t *event) {
    recon_member_t member;
    if (!ev_get(event, recon_row(RECON_MEMBER_ADDED), &member, sizeof member)) return;
    if (recon_holds(slice, member.match, &member)) return;
    if (!placeable(slice, &member)) {
        recon_count_rejected(slice);
        return;
    }
    if (member.match == recon_matches_used(slice) + 1u) open_match(slice, &member);
    add_member(slice, &member);
}

void recon_fold_dissolved(recon_slice_t *slice, const ev_t *event) {
    recon_dissolve_t decision;
    recon_match_t *match;
    uint32_t index;
    if (!ev_get(event, recon_row(RECON_DISSOLVED), &decision, sizeof decision)) return;
    if (recon_match(slice, decision.match) == NULL) {
        recon_count_rejected(slice);
        return;
    }
    match = &slice->matches[decision.match - 1u];
    if ((match->flags & RECON_MATCH_DISSOLVED) != 0) return;
    if ((match->flags & RECON_MATCH_BALANCED) == 0) recon_mark(slice, decision.match, false);
    match->flags = (uint16_t)(match->flags | RECON_MATCH_DISSOLVED);
    match->dissolved_by = decision.person;
    for (index = match->first; index != 0; index = recon_member_after(slice, index)) {
        const recon_member_rec_t *member = &slice->members[index - 1u];
        allocate(slice, member->kind, member->ref, -member->amount_cents);
    }
    recon_declare(slice, decision.match, RECON_TEXT_DISSOLVE, decision.reason_len);
}

void recon_fold(void *slice, const ev_t *event) {
    if (slice == NULL || event == NULL) return;
    switch (event->h.type) {
    case RECON_MEMBER_ADDED: recon_fold_member(slice, event); break;
    case RECON_DISSOLVED: recon_fold_dissolved(slice, event); break;
    case RECON_TEXT_SET: recon_fold_text(slice, event); break;
    case RECON_REJECTED: recon_count_rejected(slice); break;
    default: break;
    }
}

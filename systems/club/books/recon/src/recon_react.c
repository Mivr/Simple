#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/recon/src/recon_internal.h"

enum { READ_RECON, READ_BANKBOOK, READ_LEDGER, READ_INVOICES, READ_PAYREQ, READ_MONTHEND, READS };

static uint8_t note_problem(const recon_slice_t *slice, const recon_member_t *member) {
    if (member->note_len == 0 || recon_match(slice, member->match) == NULL) return RECON_VALID;
    return slice->refs[member->match - 1u][0].declared != 0 ? RECON_REJECT_BAD_FIELD : RECON_VALID;
}

static uint8_t held_problem(const recon_reads_t *reads, const recon_member_t *member) {
    const recon_match_t *match = recon_match(reads->recon, member->match);
    if (member->match == 0 && !recon_is_money(member->kind)) return RECON_REJECT_NO_MONEY;
    if (member->match != 0 && match == NULL) return RECON_REJECT_UNKNOWN;
    if (recon_is_subject(member->kind) && !recon_subject_exists(reads, member->kind, member->ref)) {
        return RECON_REJECT_UNKNOWN;
    }
    if (match == NULL) return RECON_VALID;
    if (!recon_live(match)) return RECON_REJECT_DISSOLVED;
    if (match->n_members >= RECON_MATCH_MEMBERS_MAX) return RECON_REJECT_MATCH_FULL;
    return recon_holds(reads->recon, member->match, member) ? RECON_REJECT_TWICE : RECON_VALID;
}

static bool money_all_corrections(const recon_reads_t *reads, uint32_t match) {
    const recon_match_t *record = recon_match(reads->recon, match);
    uint32_t index;
    for (index = record->first; index != 0; index = recon_member_after(reads->recon, index)) {
        const recon_member_rec_t *member = &reads->recon->members[index - 1u];
        if (recon_is_money(member->kind) && !recon_money_is_correction(reads, member)) return false;
    }
    return true;
}

static bool holds_count_difference(const recon_slice_t *slice, uint32_t match) {
    const recon_match_t *record = recon_match(slice, match);
    uint32_t index;
    for (index = record->first; index != 0; index = recon_member_after(slice, index)) {
        const recon_member_rec_t *member = &slice->members[index - 1u];
        if (member->kind == RECON_REASON && member->reason == RECON_REASON_COUNT_DIFFERENCE) return true;
    }
    return false;
}

static bool count_difference_ok(const recon_reads_t *reads, const recon_member_t *member,
                                const recon_subject_t *view) {
    if (member->match == 0) return true;
    if (member->kind == RECON_REASON && member->reason == RECON_REASON_COUNT_DIFFERENCE) {
        return money_all_corrections(reads, member->match);
    }
    if (!recon_is_money(member->kind) || !holds_count_difference(reads->recon, member->match)) return true;
    return member->kind == RECON_CASH && view->correction;
}

static bool sign_ok(uint8_t sign, int64_t amount) {
    switch (sign) {
    case RECON_SIGN_PLUS: return amount > 0;
    case RECON_SIGN_MINUS: return amount < 0;
    case RECON_SIGN_ZERO: return amount == 0;
    default: return amount != 0;
    }
}

static bool within_bound(const recon_reads_t *reads, const recon_member_t *member, const recon_subject_t *view) {
    int64_t total;
    if (!view->bounded) return true;
    total = recon_allocated_of(reads->recon, member->kind, member->ref) + member->amount_cents;
    return total <= view->bound && total >= -view->bound;
}

static uint8_t value_problem(const recon_reads_t *reads, const recon_member_t *member, const recon_subject_t *view) {
    if (!view->usable || !count_difference_ok(reads, member, view)) return RECON_REJECT_NOT_USABLE;
    if (!sign_ok(view->sign, member->amount_cents)) return RECON_REJECT_SIGN;
    return within_bound(reads, member, view) ? RECON_VALID : RECON_REJECT_OVER;
}

static bool in_span(const recon_slice_t *slice, uint32_t match, int32_t day) {
    const recon_match_t *record = recon_match(slice, match);
    int32_t month = eutime_month_first(day);
    if (record == NULL) return true;
    return month == record->month_day || month == eutime_month_next(record->month_day);
}

static uint8_t month_problem(const recon_reads_t *reads, const recon_member_t *member, const recon_subject_t *view) {
    bool money = recon_is_money(member->kind);
    if (money && !in_span(reads->recon, member->match, view->day)) return RECON_REJECT_SPAN;
    if (money && monthend_month_closed(reads->monthend, view->day)) return RECON_REJECT_CLOSED;
    return recon_match_touches_closed(reads, member->match) ? RECON_REJECT_CLOSED : RECON_VALID;
}

static uint8_t room_problem(const recon_slice_t *slice, const recon_member_t *member) {
    if (member->match == 0 && recon_matches_used(slice) >= RECON_MATCHES_CAP) return RECON_REJECT_FULL;
    if (recon_members_used(slice) >= RECON_MEMBERS_CAP) return RECON_REJECT_FULL;
    if (recon_is_subject(member->kind) &&
        recon_live_holders(slice, member->kind, member->ref) >= RECON_SUBJECT_MATCHES_MAX) {
        return RECON_REJECT_FULL;
    }
    return RECON_POOL_BYTES - recon_pool_used(slice) < member->note_len ? RECON_REJECT_TEXTS_FULL : RECON_VALID;
}

static uint8_t member_problem(const recon_reads_t *reads, const recon_member_t *member, recon_subject_t *view) {
    uint8_t problem = recon_member_problem(member);
    if (problem == RECON_VALID) problem = note_problem(reads->recon, member);
    if (problem == RECON_VALID) problem = held_problem(reads, member);
    if (problem != RECON_VALID) return problem;
    recon_subject_view(reads, member, view);
    problem = value_problem(reads, member, view);
    if (problem == RECON_VALID) problem = month_problem(reads, member, view);
    if (problem == RECON_VALID) problem = room_problem(reads->recon, member);
    return problem;
}

void recon_react_member(const recon_reads_t *reads, const ev_t *command, rx_emit_t *out) {
    recon_member_t member;
    recon_subject_t view;
    recon_rejected_t rejected;
    uint8_t problem;
    if (!ev_get(command, recon_row(RECON_ADD_MEMBER), &member, sizeof member)) return;
    problem = member_problem(reads, &member, &view);
    if (problem == RECON_VALID) {
        if (member.match == 0) member.match = recon_matches_used(reads->recon) + 1u;
        if (recon_is_money(member.kind)) member.night = view.day;
        recon_emit(out, command, RECON_MEMBER_ADDED, &member, sizeof member);
        return;
    }
    memset(&rejected, 0, sizeof rejected);
    rejected.match = member.match;
    rejected.ref = member.ref;
    rejected.reason = problem;
    rejected.kind = member.kind;
    recon_refuse(out, command, &rejected);
}

void recon_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    recon_reads_t reads;
    size_t position;
    if (slices == NULL || event == NULL || out == NULL) return;
    for (position = 0; position < READS; position++) {
        if (slices[position] == NULL) return;
    }
    reads.recon = slices[READ_RECON];
    reads.bankbook = slices[READ_BANKBOOK];
    reads.ledger = slices[READ_LEDGER];
    reads.invoices = slices[READ_INVOICES];
    reads.payreq = slices[READ_PAYREQ];
    reads.monthend = slices[READ_MONTHEND];
    switch (event->h.type) {
    case RECON_ADD_MEMBER: recon_react_member(&reads, event, out); break;
    case RECON_DISSOLVE: recon_react_dissolve(&reads, event, out); break;
    case RECON_PUT_TEXT: recon_react_text(reads.recon, event, out); break;
    default: break;
    }
}

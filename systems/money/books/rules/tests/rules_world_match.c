#include <string.h>

#include "systems/money/books/rules/tests/rules_world.h"

enum { WORLD_FOLD_BYTES = 64 };

static const int64_t WORLD_DECIDED_SECONDS = 1790000000;

static const ev_fold *world_fold_of(uint16_t kind) {
    const ev_selector *selector = &recon_module.selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

static bool world_fold_member(const books_recon_member_added *fact) {
    static _Alignas(8) unsigned char bytes[WORLD_FOLD_BYTES];
    const ev_fold *fold = world_fold_of(BOOKS_RECON_MEMBER_ADDED);
    ev_head head = {.len = sizeof *fact, .kind = BOOKS_RECON_MEMBER_ADDED, .seq = 1, .time_us = 0};
    if (fold == NULL || sizeof *fact > sizeof bytes) return false;
    memcpy(bytes, fact, sizeof *fact);
    fold->fold(world_matches(), &head, bytes);
    return true;
}

static recon_reads world_recon_reads(void) {
    recon_reads reads = {.book = world_matches(), .ledger = world_ledger(), .invoices = world_invoices(),
                         .bank = world_bank(), .closed = rules_world_closed()};
    return reads;
}

uint8_t world_add_member(const books_recon_member_added *member) {
    static recon_draft empty;
    recon_reads reads = world_recon_reads();
    recon_candidate candidate;
    books_recon_member_added fact;
    uint8_t problem;
    memset(&candidate, 0, sizeof candidate);
    candidate.member = *member;
    candidate.seconds = WORLD_DECIDED_SECONDS;
    if (member->kind == BOOKS_MEMBER_LINE) candidate.line = rules_line_facts(world_inputs(), member->ref);
    problem = recon_member_check(&reads, &empty, &candidate, &fact);
    if (problem != RECON_VALID) return problem;
    return world_fold_member(&fact) ? WORLD_ACCEPTED : RECON_UNCHECKED;
}

static books_recon_member_added world_member_of(uint32_t match, uint8_t kind, uint32_t ref, int64_t cents) {
    books_recon_member_added member;
    memset(&member, 0, sizeof member);
    member.match = match;
    member.kind = kind;
    member.ref = ref;
    member.person = WORLD_PERSON;
    member.amount_cents = cents;
    return member;
}

uint8_t rules_world_add(uint32_t match, uint8_t kind, uint32_t ref, int64_t cents) {
    books_recon_member_added member = world_member_of(match, kind, ref, cents);
    return world_add_member(&member);
}

uint8_t world_add_reason(uint32_t match, uint8_t reason, int64_t cents) {
    books_recon_member_added member = world_member_of(match, BOOKS_MEMBER_REASON, 0, cents);
    member.reason = reason;
    return world_add_member(&member);
}

bool world_draft_member(uint8_t kind, uint32_t ref, int64_t cents) {
    recon_draft *held = world_draft();
    if (held->count >= RECON_DRAFT_MAX) return false;
    held->member[held->count++] = world_member_of(0, kind, ref, cents);
    return true;
}

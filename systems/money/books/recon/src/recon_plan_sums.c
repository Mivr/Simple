#include "systems/money/books/recon/src/recon_part.h"

bool recon_plan_allocated(const recon_plan *plan, uint8_t kind, uint32_t ref, int64_t *sum) {
    int64_t total = recon_allocated_of(plan->reads->book, kind, ref);
    for (uint32_t position = 0; position < recon_plan_draft_count(plan); position++) {
        const books_recon_member_added *held = &plan->draft->member[position];
        if (!recon_same_subject(kind, ref, held)) continue;
        if (!recon_add_checked(total, held->amount_cents, &total)) return false;
    }
    *sum = total;
    return true;
}

uint32_t recon_plan_holders(const recon_plan *plan, uint8_t kind, uint32_t ref) {
    uint32_t holders = recon_live_holders(plan->reads->book, kind, ref);
    for (uint32_t position = 0; position < recon_plan_draft_count(plan); position++) {
        if (recon_same_subject(kind, ref, &plan->draft->member[position]) && holders < UINT32_MAX) holders++;
    }
    return holders;
}

uint32_t recon_plan_pool_free(const recon_plan *plan) {
    uint32_t free_bytes = RECON_POOL_BYTES - recon_pool_used(plan->reads->book);
    for (uint32_t position = 0; position < recon_plan_draft_count(plan); position++) {
        uint8_t length = plan->draft->member[position].note_len;
        free_bytes = free_bytes > length ? free_bytes - length : 0;
    }
    return free_bytes;
}

static bool count_difference(uint8_t kind, uint8_t reason) {
    return kind == BOOKS_MEMBER_REASON && reason == BOOKS_REASON_COUNT_DIFFERENCE;
}

bool recon_plan_holds_count_difference(const recon_plan *plan, uint32_t match) {
    const recon_matches *book = plan->reads->book;
    const recon_match *record = recon_match_of(book, match);
    for (uint32_t index = record == NULL ? 0 : record->first; index != 0; index = recon_member_after(book, index)) {
        if (index > recon_members_used(book)) break;
        if (count_difference(book->members[index - 1u].kind, book->members[index - 1u].reason)) return true;
    }
    for (uint32_t position = 0; position < recon_plan_draft_count(plan); position++) {
        const books_recon_member_added *held = &plan->draft->member[position];
        if (held->match == match && count_difference(held->kind, held->reason)) return true;
    }
    return false;
}

static bool money_correction(const recon_plan *plan, uint8_t kind, uint32_t ref) {
    return !recon_is_money(kind) || recon_money_is_correction(plan->reads, kind, ref);
}

bool recon_plan_money_all_corrections(const recon_plan *plan, uint32_t match) {
    const recon_matches *book = plan->reads->book;
    const recon_match *record = recon_match_of(book, match);
    for (uint32_t index = record == NULL ? 0 : record->first; index != 0; index = recon_member_after(book, index)) {
        if (index > recon_members_used(book)) break;
        if (!money_correction(plan, book->members[index - 1u].kind, book->members[index - 1u].ref)) return false;
    }
    for (uint32_t position = 0; position < recon_plan_draft_count(plan); position++) {
        const books_recon_member_added *held = &plan->draft->member[position];
        if (held->match == match && !money_correction(plan, held->kind, held->ref)) return false;
    }
    return true;
}

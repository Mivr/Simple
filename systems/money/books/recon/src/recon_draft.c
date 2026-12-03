#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/recon/src/recon_part.h"

void recon_closed_clear(recon_closed *closed) {
    if (closed != NULL) memset(closed, 0, sizeof *closed);
}

bool recon_closed_has(const recon_closed *closed, int32_t day) {
    int32_t month = eutime_month_first(day);
    uint32_t count;
    if (closed == NULL || month == 0) return false;
    count = closed->count < RECON_CLOSED_CAP ? closed->count : RECON_CLOSED_CAP;
    for (uint32_t position = 0; position < count; position++) {
        if (closed->month_day[position] == month) return true;
    }
    return false;
}

bool recon_closed_add(recon_closed *closed, int32_t day) {
    int32_t month = eutime_month_first(day);
    if (closed == NULL || month == 0) return false;
    if (recon_closed_has(closed, month)) return true;
    if (closed->count >= RECON_CLOSED_CAP) return false;
    closed->month_day[closed->count++] = month;
    return true;
}

void recon_draft_clear(recon_draft *draft) {
    if (draft == NULL) return;
    draft->count = 0;
    draft->opened = 0;
}

bool recon_draft_add(recon_draft *draft, const recon_matches *book, const books_recon_member_added *fact) {
    uint32_t used;
    if (draft == NULL || book == NULL || fact == NULL || draft->count >= RECON_DRAFT_MAX) return false;
    used = recon_matches_used(book);
    if (draft->opened < RECON_MATCHES_CAP && fact->match > used + draft->opened) draft->opened++;
    draft->member[draft->count++] = *fact;
    return true;
}

static uint8_t dissolve_problem(const recon_reads *reads, const recon_dissolving *dissolving) {
    uint32_t match = dissolving->dissolved.match;
    uint8_t problem = recon_dissolve_fields(dissolving);
    if (problem != RECON_VALID) return problem;
    if (recon_match_of(reads->book, match) == NULL) return BOOKS_RECON_REJECT_UNKNOWN;
    if (!recon_live(recon_match_of(reads->book, match))) return BOOKS_RECON_REJECT_DISSOLVED;
    if (recon_match_touches_closed(reads, match)) return BOOKS_RECON_REJECT_CLOSED;
    if (RECON_POOL_BYTES - recon_pool_used(reads->book) < dissolving->dissolved.reason_len) {
        return BOOKS_RECON_REJECT_TEXTS_FULL;
    }
    return RECON_VALID;
}

uint8_t recon_dissolve_check(const recon_reads *reads, const recon_dissolving *dissolving) {
    if (reads == NULL || reads->book == NULL || dissolving == NULL) return RECON_UNCHECKED;
    return dissolve_problem(reads, dissolving);
}

books_recon_rejected recon_rejected_member(const books_recon_member_added *member, uint8_t reason) {
    books_recon_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.request = BOOKS_REQUEST_MATCH;
    rejected.reason = reason;
    if (member == NULL) return rejected;
    rejected.match = member->match;
    rejected.ref = member->ref;
    rejected.kind = member->kind;
    return rejected;
}

books_recon_rejected recon_rejected_dissolve(uint32_t match, uint8_t reason) {
    books_recon_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.match = match;
    rejected.request = BOOKS_REQUEST_UNMATCH;
    rejected.reason = reason;
    return rejected;
}

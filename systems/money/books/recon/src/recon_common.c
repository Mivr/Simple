#include "systems/money/books/recon/src/recon_part.h"

bool recon_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    for (size_t position = 0; position < count; position++) {
        if (byte[position] != 0) return false;
    }
    return true;
}

bool recon_printable(core_str_t text) {
    if (text.len > 0 && text.ptr == NULL) return false;
    for (size_t position = 0; position < text.len; position++) {
        unsigned char byte = (unsigned char)text.ptr[position];
        if (byte < RECON_PRINTABLE_FIRST || byte == RECON_DELETE) return false;
    }
    return true;
}

bool recon_day_ok(int32_t day) {
    return day >= BOOKS_DAY_MIN && day <= BOOKS_DAY_MAX;
}

bool recon_is_money(uint8_t kind) {
    return kind == BOOKS_MEMBER_LINE || kind == BOOKS_MEMBER_CASH;
}

bool recon_is_subject(uint8_t kind) {
    return kind >= BOOKS_MEMBER_LINE && kind <= BOOKS_MEMBER_REQUEST;
}

uint32_t recon_subject_cap(uint8_t kind) {
    switch (kind) {
    case BOOKS_MEMBER_LINE: return RECON_LINES_CAP;
    case BOOKS_MEMBER_CASH: return RECON_ENTRIES_CAP;
    case BOOKS_MEMBER_INVOICE: return RECON_INVOICES_CAP;
    case BOOKS_MEMBER_REQUEST: return RECON_REQUESTS_CAP;
    default: return 0;
    }
}

static uint32_t clamp(uint32_t count, uint32_t capacity) {
    return count < capacity ? count : capacity;
}

uint32_t recon_matches_used(const recon_matches *book) {
    return clamp(book->n_matches, RECON_MATCHES_CAP);
}

uint32_t recon_members_used(const recon_matches *book) {
    return clamp(book->n_members, RECON_MEMBERS_CAP);
}

uint32_t recon_pool_used(const recon_matches *book) {
    return clamp(book->pool_used, RECON_POOL_BYTES);
}

uint32_t recon_months_used(const recon_matches *book) {
    return clamp(book->n_months, RECON_MONTHS_CAP);
}

bool recon_live(const recon_match *match) {
    return match != NULL && (match->flags & RECON_MATCH_DISSOLVED) == 0;
}

uint32_t recon_member_after(const recon_matches *book, uint32_t index) {
    uint32_t used = recon_members_used(book), next;
    if (index == 0 || index > used) return 0;
    next = book->members[index - 1u].next;
    return next > index && next <= used ? next : 0;
}

bool recon_same_reason(const recon_member *held, const books_recon_member_added *member) {
    return held->reason == member->reason && held->night == member->night && held->payee == member->payee;
}

bool recon_same_subject(uint8_t kind, uint32_t ref, const books_recon_member_added *member) {
    return kind == member->kind && member->kind != BOOKS_MEMBER_REASON && ref == member->ref;
}

bool recon_holds(const recon_matches *book, uint32_t match, const books_recon_member_added *member) {
    const recon_match *record = recon_match_of(book, match);
    if (record == NULL) return false;
    for (uint32_t index = record->first; index != 0; index = recon_member_after(book, index)) {
        const recon_member *held;
        if (index > recon_members_used(book)) return false;
        held = &book->members[index - 1u];
        if (recon_same_subject(held->kind, held->ref, member)) return true;
        if (held->kind == member->kind && member->kind == BOOKS_MEMBER_REASON && recon_same_reason(held, member)) {
            return true;
        }
    }
    return false;
}

bool recon_reads_ready(const recon_reads *reads) {
    if (reads == NULL || reads->book == NULL || reads->ledger == NULL) return false;
    return reads->invoices != NULL && reads->bank != NULL && reads->closed != NULL;
}

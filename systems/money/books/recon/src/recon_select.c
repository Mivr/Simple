#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/recon/src/recon_part.h"

const recon_match *recon_match_of(const recon_matches *book, uint32_t match) {
    if (book == NULL || match == 0 || match > recon_matches_used(book)) return NULL;
    return &book->matches[match - 1u];
}

size_t recon_members_of(const recon_matches *book, uint32_t match, const recon_member **listed, size_t cap) {
    const recon_match *record = recon_match_of(book, match);
    size_t written = 0;
    if (record == NULL || listed == NULL) return 0;
    for (uint32_t index = record->first; index != 0 && written < cap; index = recon_member_after(book, index)) {
        if (index > recon_members_used(book)) break;
        listed[written++] = &book->members[index - 1u];
    }
    return written;
}

int64_t recon_allocated_of(const recon_matches *book, uint8_t kind, uint32_t ref) {
    if (book == NULL || ref == 0 || ref > recon_subject_cap(kind)) return 0;
    switch (kind) {
    case BOOKS_MEMBER_LINE: return book->line_allocated[ref - 1u];
    case BOOKS_MEMBER_CASH: return book->cash_allocated[ref - 1u];
    case BOOKS_MEMBER_INVOICE: return book->invoice_allocated[ref - 1u];
    default: return book->request_allocated[ref - 1u];
    }
}

int64_t recon_line_allocated(const recon_matches *book, uint32_t line) {
    return recon_allocated_of(book, BOOKS_MEMBER_LINE, line);
}

int64_t recon_cash_allocated(const recon_matches *book, uint32_t entry) {
    return recon_allocated_of(book, BOOKS_MEMBER_CASH, entry);
}

int64_t recon_invoice_allocated(const recon_matches *book, uint32_t invoice) {
    return recon_allocated_of(book, BOOKS_MEMBER_INVOICE, invoice);
}

int64_t recon_request_allocated(const recon_matches *book, uint32_t request) {
    return recon_allocated_of(book, BOOKS_MEMBER_REQUEST, request);
}

uint8_t recon_unbalanced_of(const recon_matches *book, uint8_t kind, uint32_t ref) {
    if (book == NULL || ref == 0 || ref > recon_subject_cap(kind)) return 0;
    switch (kind) {
    case BOOKS_MEMBER_LINE: return book->line_unbalanced[ref - 1u];
    case BOOKS_MEMBER_CASH: return book->cash_unbalanced[ref - 1u];
    case BOOKS_MEMBER_INVOICE: return book->invoice_unbalanced[ref - 1u];
    default: return book->request_unbalanced[ref - 1u];
    }
}

static size_t insert_sorted(uint32_t *listed, size_t count, size_t cap, uint32_t match) {
    size_t position = count;
    if (count == cap && match >= listed[count - 1u]) return count;
    if (count == cap) position = count - 1u;
    while (position > 0 && match < listed[position - 1u]) {
        listed[position] = listed[position - 1u];
        position--;
    }
    listed[position] = match;
    return count < cap ? count + 1u : count;
}

static bool ref_ok(recon_ref subject) {
    return recon_is_subject(subject.kind) && subject.ref != 0 && subject.ref <= recon_subject_cap(subject.kind);
}

static bool live_holder(const recon_matches *book, const recon_member *member, recon_ref subject) {
    return member->kind == subject.kind && member->ref == subject.ref && recon_live(recon_match_of(book, member->match));
}

size_t recon_matches_of(const recon_matches *book, recon_ref subject, uint32_t *listed, size_t cap) {
    uint32_t used;
    size_t count = 0;
    if (book == NULL || listed == NULL || cap == 0 || !ref_ok(subject)) return 0;
    used = recon_members_used(book);
    for (uint32_t position = 0; position < used; position++) {
        if (live_holder(book, &book->members[position], subject)) {
            count = insert_sorted(listed, count, cap, book->members[position].match);
        }
    }
    return count;
}

uint32_t recon_month_unbalanced(const recon_matches *book, int32_t month_day) {
    int32_t first = eutime_month_first(month_day);
    uint32_t used;
    if (book == NULL || first == 0) return 0;
    used = recon_months_used(book);
    for (uint32_t position = 0; position < used; position++) {
        if (book->months[position].month_day == first) return book->months[position].unbalanced;
    }
    return 0;
}

core_str_t recon_text(const recon_matches *book, uint32_t match, uint8_t field) {
    const recon_text_ref *ref = recon_text_ref_of(book, match, field);
    core_str_t text = {NULL, 0};
    if (ref == NULL || ref->state != RECON_TEXT_STORED || ref->length > RECON_NOTE_MAX) return text;
    if (ref->start > (uint32_t)RECON_POOL_BYTES - ref->length) return text;
    text.ptr = (const char *)(book->pool + ref->start);
    text.len = ref->length;
    return text;
}

bool recon_text_missing(const recon_matches *book, uint32_t match, uint8_t field) {
    const recon_text_ref *ref = recon_text_ref_of(book, match, field);
    return ref != NULL && ref->state == RECON_TEXT_MISSING;
}

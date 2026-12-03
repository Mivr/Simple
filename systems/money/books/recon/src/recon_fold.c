#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/recon/src/recon_glue.h"
#include "systems/money/books/recon/src/recon_part.h"

static bool opens_ok(const books_recon_member_added *member) {
    return recon_is_money(member->kind) && eutime_month_first(member->night) != 0;
}

static bool subject_ok(const books_recon_member_added *member) {
    if (member->kind < BOOKS_MEMBER_LINE || member->kind > BOOKS_MEMBER_REASON) return false;
    if (member->amount_cents > RECON_AMOUNT_MAX_CENTS || member->amount_cents < -RECON_AMOUNT_MAX_CENTS) return false;
    if (!recon_is_subject(member->kind)) return true;
    return member->ref != 0 && member->ref <= recon_subject_cap(member->kind);
}

static bool list_ok(const recon_matches *book, const recon_match *match) {
    uint32_t used = recon_members_used(book);
    if (match->first == 0 || match->last == 0) return match->first == match->last;
    return match->first <= used && match->last <= used;
}

static bool sums_ok(const recon_matches *book, const books_recon_member_added *member, const recon_match *match) {
    int64_t sum = 0;
    if (match != NULL && !recon_add_checked(match->sum_cents, member->amount_cents, &sum)) return false;
    return recon_add_checked(recon_allocated_of(book, member->kind, member->ref), member->amount_cents, &sum);
}

static bool placeable(const recon_matches *book, const books_recon_member_added *member) {
    uint32_t used = recon_matches_used(book);
    const recon_match *match = recon_match_of(book, member->match);
    if (!subject_ok(member) || recon_members_used(book) >= RECON_MEMBERS_CAP) return false;
    if (member->match == used + 1u) {
        return used < RECON_MATCHES_CAP && opens_ok(member) && sums_ok(book, member, NULL);
    }
    if (!recon_live(match) || match->n_members >= RECON_MATCH_MEMBERS_MAX) return false;
    return list_ok(book, match) && sums_ok(book, member, match);
}

static void open_match(recon_matches *book, const books_recon_member_added *member) {
    recon_match *match = &book->matches[member->match - 1u];
    memset(match, 0, sizeof *match);
    memset(book->texts[member->match - 1u], 0, sizeof book->texts[member->match - 1u]);
    match->month_day = eutime_month_first(member->night);
    match->opened_by = member->person;
    book->n_matches = member->match;
}

static void allocate(recon_matches *book, uint8_t kind, uint32_t ref, int64_t amount) {
    int64_t *slot = NULL;
    if (ref == 0 || ref > recon_subject_cap(kind)) return;
    if (kind == BOOKS_MEMBER_LINE) slot = &book->line_allocated[ref - 1u];
    if (kind == BOOKS_MEMBER_CASH) slot = &book->cash_allocated[ref - 1u];
    if (kind == BOOKS_MEMBER_INVOICE) slot = &book->invoice_allocated[ref - 1u];
    if (kind == BOOKS_MEMBER_REQUEST) slot = &book->request_allocated[ref - 1u];
    if (slot != NULL) *slot = recon_add_saturated(*slot, amount);
}

static void append_member(recon_matches *book, const books_recon_member_added *member) {
    uint32_t index = recon_members_used(book);
    recon_member *record = &book->members[index];
    recon_match *match = &book->matches[member->match - 1u];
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
    if (match->last != 0) book->members[match->last - 1u].next = index + 1u;
    if (match->first == 0) match->first = index + 1u;
    match->last = index + 1u;
    match->n_members++;
    book->n_members = index + 1u;
}

static void add_member(recon_matches *book, const books_recon_member_added *member) {
    recon_match *match = &book->matches[member->match - 1u];
    bool counted = match->n_members > 0 && (match->flags & RECON_MATCH_BALANCED) == 0;
    if (counted) recon_mark(book, member->match, false);
    append_member(book, member);
    match->sum_cents = recon_add_saturated(match->sum_cents, member->amount_cents);
    allocate(book, member->kind, member->ref, member->amount_cents);
    if (match->sum_cents == 0) {
        match->flags = (uint16_t)(match->flags | RECON_MATCH_BALANCED);
        return;
    }
    match->flags = (uint16_t)(match->flags & ~RECON_MATCH_BALANCED);
    recon_mark(book, member->match, true);
}

static void keep_note(recon_matches *book, const books_recon_member_added *member, ev_bytes tail) {
    recon_told told = {.match = member->match, .length = member->note_len, .field = BOOKS_RECON_TEXT_NOTE,
                       .missing = member->text_missing};
    recon_keep_told(book, &told, tail);
}

void recon_matches_on_member_added(recon_matches *book, const ev_head *head, const books_recon_member_added *event,
                                   ev_bytes tail) {
    (void)head;
    if (recon_holds(book, event->match, event)) return;
    if (!placeable(book, event)) {
        recon_count_rejected(book);
        return;
    }
    if (event->match == recon_matches_used(book) + 1u) open_match(book, event);
    add_member(book, event);
    keep_note(book, event, tail);
}

static void release(recon_matches *book, const recon_match *match) {
    for (uint32_t index = match->first; index != 0; index = recon_member_after(book, index)) {
        const recon_member *member;
        if (index > recon_members_used(book)) return;
        member = &book->members[index - 1u];
        if (member->amount_cents == INT64_MIN) continue;
        allocate(book, member->kind, member->ref, -member->amount_cents);
    }
}

void recon_matches_on_dissolved(recon_matches *book, const ev_head *head, const books_recon_dissolved *event,
                                ev_bytes tail) {
    recon_told told = {.match = event->match, .length = event->reason_len, .field = BOOKS_RECON_TEXT_DISSOLVE,
                       .missing = event->text_missing};
    recon_match *match;
    (void)head;
    if (recon_match_of(book, event->match) == NULL) {
        recon_count_rejected(book);
        return;
    }
    match = &book->matches[event->match - 1u];
    if ((match->flags & RECON_MATCH_DISSOLVED) != 0) return;
    if ((match->flags & RECON_MATCH_BALANCED) == 0) recon_mark(book, event->match, false);
    match->flags = (uint16_t)(match->flags | RECON_MATCH_DISSOLVED);
    match->dissolved_by = event->person;
    release(book, match);
    recon_keep_told(book, &told, tail);
}

void recon_matches_on_rejected(recon_matches *book, const ev_head *head, const books_recon_rejected *event) {
    (void)head;
    (void)event;
    recon_count_rejected(book);
}

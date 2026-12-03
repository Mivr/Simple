#include <string.h>

#include "systems/money/books/recon/src/recon_glue.h"
#include "systems/money/books/recon/src/recon_part.h"

static uint8_t *unbalanced_slot(recon_matches *book, uint8_t kind, uint32_t ref) {
    if (ref == 0 || ref > recon_subject_cap(kind)) return NULL;
    switch (kind) {
    case BOOKS_MEMBER_LINE: return &book->line_unbalanced[ref - 1u];
    case BOOKS_MEMBER_CASH: return &book->cash_unbalanced[ref - 1u];
    case BOOKS_MEMBER_INVOICE: return &book->invoice_unbalanced[ref - 1u];
    case BOOKS_MEMBER_REQUEST: return &book->request_unbalanced[ref - 1u];
    default: return NULL;
    }
}

static void step(uint8_t *counter, bool rising) {
    if (counter == NULL) return;
    if (rising && *counter < RECON_UNBALANCED_MAX) *counter = (uint8_t)(*counter + 1u);
    if (!rising && *counter > 0) *counter = (uint8_t)(*counter - 1u);
}

static recon_month *insert_month(recon_matches *book, int32_t month_day) {
    uint32_t used = recon_months_used(book), position = used;
    if (used >= RECON_MONTHS_CAP) return NULL;
    while (position > 0 && book->months[position - 1u].month_day > month_day) {
        book->months[position] = book->months[position - 1u];
        position--;
    }
    book->months[position].month_day = month_day;
    book->months[position].unbalanced = 0;
    book->n_months = used + 1u;
    return &book->months[position];
}

static recon_month *month_of(recon_matches *book, int32_t month_day, bool create) {
    uint32_t used = recon_months_used(book);
    for (uint32_t position = 0; position < used; position++) {
        if (book->months[position].month_day == month_day) return &book->months[position];
    }
    return create ? insert_month(book, month_day) : NULL;
}

static void step_month(recon_matches *book, int32_t month_day, bool rising) {
    recon_month *month = month_of(book, month_day, rising);
    if (month == NULL) return;
    if (rising && month->unbalanced < UINT32_MAX) month->unbalanced++;
    if (!rising && month->unbalanced > 0) month->unbalanced--;
}

void recon_mark(recon_matches *book, uint32_t match, bool unbalanced) {
    const recon_match *record = recon_match_of(book, match);
    if (record == NULL) return;
    step_month(book, record->month_day, unbalanced);
    for (uint32_t index = record->first; index != 0; index = recon_member_after(book, index)) {
        const recon_member *member;
        if (index > recon_members_used(book)) return;
        member = &book->members[index - 1u];
        step(unbalanced_slot(book, member->kind, member->ref), unbalanced);
    }
}

static void store(recon_matches *book, recon_text_ref *ref, ev_bytes text) {
    uint32_t used = recon_pool_used(book);
    if (RECON_POOL_BYTES - used < text.len) {
        recon_count_refused(book);
        return;
    }
    memcpy(book->pool + used, text.bytes, text.len);
    ref->start = used;
    ref->length = (uint8_t)text.len;
    ref->state = RECON_TEXT_STORED;
    book->pool_used = used + text.len;
}

static recon_text_ref *text_slot(recon_matches *book, uint32_t match, uint8_t field) {
    if (recon_text_ref_of(book, match, field) == NULL) return NULL;
    return &book->texts[match - 1u][field - 1u];
}

void recon_keep_told(recon_matches *book, const recon_told *told, ev_bytes tail) {
    recon_text_ref *ref = text_slot(book, told->match, told->field);
    ev_bytes text = {.bytes = tail.bytes, .len = told->length};
    if (ref == NULL || ref->state == RECON_TEXT_STORED) return;
    if (told->length == 0) {
        if (told->missing != 0) ref->state = RECON_TEXT_MISSING;
        return;
    }
    if (told->length > RECON_NOTE_MAX || tail.len < told->length) {
        recon_count_refused(book);
        return;
    }
    store(book, ref, text);
}

void recon_matches_on_text_set(recon_matches *book, const ev_head *head, const books_recon_text_set *event,
                               ev_bytes tail) {
    recon_told told = {.match = event->match, .length = event->text_bytes, .field = event->field, .missing = 0};
    (void)head;
    if (recon_text_ref_of(book, event->match, event->field) == NULL || event->text_bytes == 0) {
        recon_count_refused(book);
        return;
    }
    recon_keep_told(book, &told, tail);
}

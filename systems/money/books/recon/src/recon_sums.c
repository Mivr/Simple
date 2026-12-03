#include "systems/money/books/recon/src/recon_part.h"

bool recon_add_checked(int64_t base, int64_t amount, int64_t *sum) {
    if (amount > 0 && base > INT64_MAX - amount) return false;
    if (amount < 0 && base < INT64_MIN - amount) return false;
    *sum = base + amount;
    return true;
}

int64_t recon_add_saturated(int64_t base, int64_t amount) {
    int64_t sum = 0;
    if (recon_add_checked(base, amount, &sum)) return sum;
    return amount > 0 ? INT64_MAX : INT64_MIN;
}

uint32_t recon_live_holders(const recon_matches *book, uint8_t kind, uint32_t ref) {
    uint32_t used = recon_members_used(book), holders = 0;
    for (uint32_t position = 0; position < used; position++) {
        const recon_member *member = &book->members[position];
        if (member->kind != kind || member->ref != ref) continue;
        if (recon_live(recon_match_of(book, member->match)) && holders < UINT32_MAX) holders++;
    }
    return holders;
}

const recon_text_ref *recon_text_ref_of(const recon_matches *book, uint32_t match, uint8_t field) {
    if (recon_match_of(book, match) == NULL) return NULL;
    if (field < BOOKS_RECON_TEXT_NOTE || field > BOOKS_RECON_TEXT_DISSOLVE) return NULL;
    return &book->texts[match - 1u][field - 1u];
}

void recon_count_rejected(recon_matches *book) {
    if (book->n_rejected < UINT32_MAX) book->n_rejected++;
}

void recon_count_refused(recon_matches *book) {
    if (book->n_refused < UINT32_MAX) book->n_refused++;
}

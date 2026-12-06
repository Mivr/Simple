#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

enum { STATUS_BITS = 16 };

typedef struct list_key {
    int64_t changed;
    uint32_t request;
} list_key;

static bool matches(const requests_entry *entry, const requests_filter *filter) {
    if (filter == NULL) return true;
    if (filter->author != 0 && entry->author != filter->author) return false;
    if (filter->kind != 0 && entry->kind != filter->kind) return false;
    if (filter->statuses == 0) return true;
    return entry->status < STATUS_BITS && ((filter->statuses >> entry->status) & 1u) != 0;
}

static bool comes_before(list_key left, list_key right) {
    return left.changed > right.changed || (left.changed == right.changed && left.request > right.request);
}

static size_t count_matches(const requests_book *book, const requests_filter *filter) {
    uint32_t known = requests_known(book);
    size_t total = 0;
    for (uint32_t place = 0; place < known; place++) {
        if (matches(&book->request[place], filter)) total++;
    }
    return total;
}

static bool next_match(const requests_book *book, const requests_filter *filter, bool first, list_key *key) {
    uint32_t known = requests_known(book);
    list_key best = {0, 0};
    bool found = false;
    for (uint32_t place = 0; place < known; place++) {
        list_key candidate = {book->request[place].changed_utc, place + 1u};
        if (!matches(&book->request[place], filter) || (!first && !comes_before(*key, candidate))) continue;
        if (!found || comes_before(candidate, best)) best = candidate;
        found = true;
    }
    if (found) *key = best;
    return found;
}

static bool page_fits(const void *book, const void *out, requests_page *page) {
    page->total = 0;
    return book != NULL && (out != NULL || page->room == 0);
}

size_t requests_list(const requests_book *book, const requests_filter *filter, uint32_t *out, requests_page *page) {
    list_key key = {0, 0};
    size_t all, place, written = 0;
    if (page == NULL || !page_fits(book, out, page)) return 0;
    all = count_matches(book, filter);
    page->total = all;
    for (place = 0; place < all && written < page->room; place++) {
        if (!next_match(book, filter, place == 0, &key)) break;
        if (place >= page->skip) out[written++] = key.request;
    }
    return written;
}

size_t requests_changes(const requests_book *book, uint32_t request, const requests_change **out, requests_page *page) {
    size_t written = 0;
    uint32_t known;
    if (page == NULL || !page_fits(book, out, page)) return 0;
    known = book->n_changes < FEEDBACK_CHANGES_CAP ? book->n_changes : FEEDBACK_CHANGES_CAP;
    for (uint32_t place = 0; place < known; place++) {
        if (book->change[place].request != request) continue;
        if (page->total >= page->skip && written < page->room) out[written++] = &book->change[place];
        page->total++;
    }
    return written;
}

size_t requests_comments_of(const requests_book *book, uint32_t request, const requests_comment_entry **out,
                            requests_page *page) {
    size_t written = 0;
    uint32_t known;
    if (page == NULL || !page_fits(book, out, page)) return 0;
    known = book->n_comments < FEEDBACK_COMMENTS_CAP ? book->n_comments : FEEDBACK_COMMENTS_CAP;
    for (uint32_t place = 0; place < known; place++) {
        if (book->comment[place].request != request) continue;
        if (page->total >= page->skip && written < page->room) out[written++] = &book->comment[place];
        page->total++;
    }
    return written;
}

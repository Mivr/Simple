#include "systems/club/feedback/requests/src/requests_internal.h"

enum { STATUS_BITS = 16 };

typedef struct {
    int64_t changed;
    uint32_t id;
} list_key_t;

static bool matches(const requests_entry_t *x, const requests_filter_t *f) {
    if (f == NULL) return true;
    if (f->author != 0 && x->author != f->author) return false;
    if (f->kind != 0 && x->kind != f->kind) return false;
    if (f->statuses == 0) return true;
    return x->status < STATUS_BITS && ((f->statuses >> x->status) & 1u) != 0;
}

static bool comes_before(list_key_t a, list_key_t b) {
    return a.changed > b.changed || (a.changed == b.changed && a.id > b.id);
}

static size_t count_matches(const requests_slice_t *s, const requests_filter_t *f) {
    uint32_t n = requests_known_count(s), i;
    size_t total = 0;
    for (i = 0; i < n; i++) {
        if (matches(&s->req[i], f)) total++;
    }
    return total;
}

static bool next_match(const requests_slice_t *s, const requests_filter_t *f, bool first, list_key_t *key) {
    uint32_t n = requests_known_count(s), i;
    list_key_t best = {0, 0};
    bool found = false;
    for (i = 0; i < n; i++) {
        list_key_t k = {s->req[i].changed_utc, i + 1u};
        if (!matches(&s->req[i], f) || (!first && !comes_before(*key, k))) continue;
        if (!found || comes_before(k, best)) best = k;
        found = true;
    }
    if (found) *key = best;
    return found;
}

size_t requests_list(const requests_slice_t *s, const requests_filter_t *f, size_t skip, uint32_t *out, size_t cap,
                     size_t *total) {
    list_key_t key = {0, 0};
    size_t all, at, written = 0;
    if (total != NULL) *total = 0;
    if (s == NULL || (out == NULL && cap > 0)) return 0;
    all = count_matches(s, f);
    if (total != NULL) *total = all;
    for (at = 0; at < all && written < cap; at++) {
        if (!next_match(s, f, at == 0, &key)) break;
        if (at >= skip) out[written++] = key.id;
    }
    return written;
}

size_t requests_changes(const requests_history_t *h, uint32_t request, size_t skip, const requests_change_t **out,
                        size_t cap, size_t *total) {
    size_t n, i, seen = 0, written = 0;
    if (total != NULL) *total = 0;
    if (h == NULL || (out == NULL && cap > 0)) return 0;
    n = requests_room(h->n_changes, REQUESTS_CHANGES_CAP);
    for (i = 0; i < n; i++) {
        if (h->change[i].request != request) continue;
        if (seen >= skip && written < cap) out[written++] = &h->change[i];
        seen++;
    }
    if (total != NULL) *total = seen;
    return written;
}

size_t requests_comments_of(const requests_comments_t *c, uint32_t request, size_t skip,
                            const requests_comment_entry_t **out, size_t cap, size_t *total) {
    size_t n, i, seen = 0, written = 0;
    if (total != NULL) *total = 0;
    if (c == NULL || (out == NULL && cap > 0)) return 0;
    n = requests_room(c->n_comments, REQUESTS_COMMENTS_CAP);
    for (i = 0; i < n; i++) {
        if (c->comment[i].request != request) continue;
        if (seen >= skip && written < cap) out[written++] = &c->comment[i];
        seen++;
    }
    if (total != NULL) *total = seen;
    return written;
}

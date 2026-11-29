/* ring: fixed-capacity FIFO over caller storage. See ring.h. */
#include "lib/ds/ring/ring.h"

#include <string.h>

static bool live(const ring_t *r) {
    return r != NULL && r->buf_ != NULL;
}

static unsigned char *slot(const ring_t *r, uint32_t counter) {
    return r->buf_ + (size_t)(counter & r->mask_) * r->elem_;
}

bool ring_init_at(ring_t *r, void *storage, uint32_t cap_pow2, uint32_t elem, uint32_t origin) {
    if (r == NULL || storage == NULL || cap_pow2 == 0 || cap_pow2 > RING_MAX_CAP || (cap_pow2 & (cap_pow2 - 1)) != 0 ||
        elem == 0 || (uint64_t)cap_pow2 * elem > RING_MAX_BYTES) {
        return false;
    }
    r->buf_ = (unsigned char *)storage;
    r->mask_ = cap_pow2 - 1;
    r->elem_ = elem;
    r->head_ = origin;
    r->tail_ = origin;
    return true;
}

bool ring_init(ring_t *r, void *storage, uint32_t cap_pow2, uint32_t elem) {
    return ring_init_at(r, storage, cap_pow2, elem, 0);
}

uint32_t ring_len(const ring_t *r) {
    return live(r) ? r->head_ - r->tail_ : 0;
}

uint32_t ring_cap(const ring_t *r) {
    return live(r) ? r->mask_ + 1 : 0;
}

bool ring_push(ring_t *r, const void *e) {
    if (e == NULL || ring_len(r) == ring_cap(r)) {
        return false; /* also covers uninitialised: 0 == 0 */
    }
    memcpy(slot(r, r->head_), e, r->elem_);
    r->head_++;
    return true;
}

bool ring_push_evict(ring_t *r, const void *e, void *evicted) {
    if (!live(r) || e == NULL) {
        return false;
    }
    bool full = ring_len(r) == ring_cap(r);
    if (full) {
        if (evicted != NULL) {
            memcpy(evicted, slot(r, r->tail_), r->elem_);
        }
        r->tail_++;
    }
    memcpy(slot(r, r->head_), e, r->elem_);
    r->head_++;
    return full;
}

bool ring_pop(ring_t *r, void *out) {
    if (ring_len(r) == 0) {
        return false;
    }
    if (out != NULL) {
        memcpy(out, slot(r, r->tail_), r->elem_);
    }
    r->tail_++;
    return true;
}

const void *ring_at(const ring_t *r, uint32_t i) {
    if (i >= ring_len(r)) {
        return NULL;
    }
    return slot(r, r->tail_ + i);
}

void ring_clear(ring_t *r) {
    if (r != NULL) {
        r->tail_ = r->head_;
    }
}

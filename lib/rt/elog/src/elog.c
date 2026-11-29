/* elog: the in-RAM event log over a //lib/ds/ring of ev_t records. See elog.h for the contract. */
#include "lib/rt/elog/elog.h"

#define FNV_BASIS UINT64_C(0xCBF29CE484222325)
#define FNV_PRIME UINT64_C(0x100000001B3)

static bool live(const elog_t *l) {
    return l != NULL && ring_cap(&l->r_) != 0;
}

static uint64_t oldest_of(const elog_t *l) {
    return l->next_seq_ - ring_len(&l->r_);
}

bool elog_init(elog_t *l, ev_t *storage, uint32_t cap_pow2, uint64_t first_seq) {
    if (l == NULL || storage == NULL || cap_pow2 > ELOG_MAX_CAP || first_seq == 0 || first_seq == UINT64_MAX) {
        return false;
    }
    ring_t r;
    if (!ring_init(&r, storage, cap_pow2, (uint32_t)sizeof(ev_t))) {
        return false;
    }
    *l = (elog_t){.r_ = r, .next_seq_ = first_seq};
    return true;
}

uint64_t elog_append(elog_t *l, ev_t *e, const ev_type_t *t) {
    if (!live(l) || e == NULL || t == NULL || l->next_seq_ == UINT64_MAX) {
        return 0;
    }
    if (t->cls != EV_DURABLE && t->cls != EV_SESSION) {
        return 0;
    }
    uint64_t seq = l->next_seq_;
    e->h.seq = seq;
    if (ring_push_evict(&l->r_, e, NULL)) {
        l->dropped_[t->cls]++;
    }
    l->next_seq_ = seq + 1;
    return seq;
}

bool elog_since(const elog_t *l, uint64_t seq, elog_it_t *it) {
    if (!live(l) || it == NULL || seq < oldest_of(l) || seq > l->next_seq_) {
        return false;
    }
    it->l_ = l;
    it->seq_ = seq;
    it->end_ = l->next_seq_;
    return true;
}

const ev_t *elog_next(elog_it_t *it) {
    if (it == NULL || it->l_ == NULL) {
        return NULL;
    }
    const ev_t *r = ring_at(&it->l_->r_, (uint32_t)(it->seq_ - oldest_of(it->l_)));
    it->seq_++;
    return r;
}

uint64_t elog_hash(const elog_t *l, uint64_t from, uint64_t to) {
    if (!live(l)) {
        return 0;
    }
    uint64_t h = FNV_BASIS;
    if (from >= to) {
        return h;
    }
    uint64_t oldest = oldest_of(l);
    if (from < oldest || to > l->next_seq_) {
        return 0;
    }
    for (uint64_t s = from; s < to; s++) {
        const unsigned char *p = ring_at(&l->r_, (uint32_t)(s - oldest));
        for (size_t i = 0; i < sizeof(ev_t); i++) {
            h = (h ^ p[i]) * FNV_PRIME;
        }
    }
    return h;
}

uint64_t elog_dropped(const elog_t *l, uint8_t cls) {
    return live(l) && cls < 4 ? l->dropped_[cls] : 0;
}

uint32_t elog_len(const elog_t *l) {
    return live(l) ? ring_len(&l->r_) : 0;
}

uint32_t elog_cap(const elog_t *l) {
    return live(l) ? ring_cap(&l->r_) : 0;
}

uint64_t elog_oldest(const elog_t *l) {
    return live(l) ? oldest_of(l) : 0;
}

uint64_t elog_end(const elog_t *l) {
    return live(l) ? l->next_seq_ : 0;
}

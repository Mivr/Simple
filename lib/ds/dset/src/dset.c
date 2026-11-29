/* dset: deadline set, an indexed binary min-heap ordered by (deadline, id). See dset.h.
 * pos_[id] holds heap index + 1 for an armed id and 0 otherwise. */
#include "lib/ds/dset/dset.h"

static bool usable(const dset_t *d) { return d != NULL && d->h_ != NULL; }

static bool before(dset_slot_t a, dset_slot_t b) {
    return a.at < b.at || (a.at == b.at && a.id < b.id);
}

static void place(dset_t *d, uint16_t i, dset_slot_t s) {
    d->h_[i] = s;
    d->pos_[s.id] = (uint16_t)(i + 1);
}

/* Moves the hole at `i` towards the root while `s` sorts before its parent; returns the hole's new index. */
static uint16_t rise(dset_t *d, uint16_t i, dset_slot_t s) {
    while (i > 0) {
        uint16_t p = (uint16_t)((i - 1) / 2);
        if (!before(s, d->h_[p])) {
            break;
        }
        place(d, i, d->h_[p]);
        i = p;
    }
    return i;
}

/* Moves the hole at `i` towards the leaves while a child sorts before `s`, then places `s`. */
static void sift_down(dset_t *d, uint16_t i, dset_slot_t s) {
    for (;;) {
        uint32_t c = 2u * i + 1u;
        if (c >= d->len_) {
            break;
        }
        if (c + 1u < d->len_ && before(d->h_[c + 1u], d->h_[c])) {
            c++;
        }
        if (!before(d->h_[c], s)) {
            break;
        }
        place(d, i, d->h_[c]);
        i = (uint16_t)c;
    }
    place(d, i, s);
}

static void remove_at(dset_t *d, uint16_t i) {
    d->pos_[d->h_[i].id] = 0;
    d->len_--;
    if (i < d->len_) {
        sift_down(d, rise(d, i, d->h_[d->len_]), d->h_[d->len_]);
    }
}

bool dset_init(dset_t *d, dset_slot_t *heap, uint16_t *pos, uint16_t cap) {
    if (d == NULL || heap == NULL || pos == NULL || cap == 0 || cap > DSET_MAX_CAP) {
        return false;
    }
    for (uint16_t i = 0; i < cap; i++) {
        pos[i] = 0;
    }
    d->h_ = heap;
    d->pos_ = pos;
    d->cap_ = cap;
    d->len_ = 0;
    return true;
}

bool dset_arm(dset_t *d, uint16_t id, uint64_t deadline_ms) {
    if (!usable(d) || id >= d->cap_) {
        return false;
    }
    dset_slot_t s = {deadline_ms, id};
    uint16_t at = d->pos_[id];
    if (at == 0) {
        at = (uint16_t)(d->len_ + 1);
        d->len_++;
    }
    sift_down(d, rise(d, (uint16_t)(at - 1), s), s);
    return true;
}

bool dset_cancel(dset_t *d, uint16_t id) {
    if (!usable(d) || id >= d->cap_ || d->pos_[id] == 0) {
        return false;
    }
    remove_at(d, (uint16_t)(d->pos_[id] - 1));
    return true;
}

bool dset_armed(const dset_t *d, uint16_t id, uint64_t *at) {
    if (!usable(d) || id >= d->cap_ || d->pos_[id] == 0) {
        return false;
    }
    if (at != NULL) {
        *at = d->h_[d->pos_[id] - 1].at;
    }
    return true;
}

bool dset_next(const dset_t *d, uint16_t *id, uint64_t *at) {
    if (!usable(d) || d->len_ == 0) {
        return false;
    }
    if (id != NULL) {
        *id = d->h_[0].id;
    }
    if (at != NULL) {
        *at = d->h_[0].at;
    }
    return true;
}

bool dset_pop_due(dset_t *d, uint64_t now, uint16_t *id) {
    if (!usable(d) || d->len_ == 0 || d->h_[0].at > now) {
        return false;
    }
    if (id != NULL) {
        *id = d->h_[0].id;
    }
    remove_at(d, 0);
    return true;
}

uint16_t dset_len(const dset_t *d) {
    return usable(d) ? d->len_ : 0;
}

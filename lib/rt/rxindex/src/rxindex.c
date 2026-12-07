/* lib/rt/rxindex/src/rxindex.c: the per-type dispatch index of a wiring. See rxindex.h for the contract. */
#include "lib/rt/rxindex/rxindex.h"

#include <string.h>

/* ---- dispatch index -------------------------------------------------------------------------------------------
 * Storage layout: a 16-byte header (uint16_t n_types, n fold entries, n reactor entries, the rest unused), then uint16_t arrays:
 * ids[T] (sorted), fstart[T], rstart[T], fcnt[T], rcnt[T], fent[FE], rent[RE]. FE and RE are the sums of the `in`
 * list lengths (an upper bound; duplicates are stored once). Total bytes are rounded up to a multiple of 8. */

typedef struct ix_hdr_t {
    uint16_t n_types;
    uint16_t n_fent;
    uint16_t n_rent;
    uint16_t unused_[5]; /* never written: the header is 16 bytes, the index is never smaller */
} ix_hdr_t;

typedef struct ix_off_t {
    size_t rstart, fcnt, rcnt, fent, rent, words;
} ix_off_t;

/* Word offsets of the arrays after ids[] and fstart[] (which start at 0 and T). */
static ix_off_t ix_offsets(size_t t, size_t fe, size_t re) {
    ix_off_t o;
    o.rstart = 2 * t;
    o.fcnt = 3 * t;
    o.rcnt = 4 * t;
    o.fent = 5 * t;
    o.rent = o.fent + fe;
    o.words = o.rent + re;
    return o;
}

static size_t bytes_for(const ix_off_t *o) {
    return (sizeof(ix_hdr_t) + 2 * o->words + 7u) & ~(size_t)7u;
}

static void entry_totals(const rx_wiring_t *w, size_t *fe, size_t *re) {
    *fe = 0;
    *re = 0;
    for (uint8_t f = 0; f < w->n_folds; f++) {
        *fe += w->folds[f].n_in;
    }
    for (uint8_t c = 0; c < w->n_reactors; c++) {
        *re += w->reactors[c].n_in;
    }
}

size_t rxwire_index_bytes(const rx_wiring_t *w) {
    size_t fe, re;
    if (!rxwire_well_formed(w)) {
        return 0;
    }
    entry_totals(w, &fe, &re);
    ix_off_t o = ix_offsets(w->n_types, fe, re);
    return bytes_for(&o);
}

/* Position of id in the sorted ids[0..n), or RXW_NONE. */
static uint16_t ids_find(const uint16_t *ids, uint16_t n, uint16_t id) {
    uint16_t lo = 0;
    uint16_t hi = n;
    while (lo < hi) {
        uint16_t mid = (uint16_t)(lo + (hi - lo) / 2);
        if (ids[mid] < id) {
            lo = (uint16_t)(mid + 1);
        } else {
            hi = mid;
        }
    }
    return (lo < n && ids[lo] == id) ? lo : RXW_NONE;
}

/* ids[] gets the row ids in ascending order: each id goes to the slot that counts the smaller ids. */
static void sort_ids(const rx_wiring_t *w, uint16_t *ids) {
    for (uint16_t i = 0; i < w->n_types; i++) {
        uint16_t slot = 0;
        for (uint16_t j = 0; j < w->n_types; j++) {
            if (w->types[j].id < w->types[i].id) {
                slot++;
            }
        }
        ids[slot] = w->types[i].id;
    }
}

/* One side of the index (folds or reactors): the sorted ids, and its start/count/entry arrays. */
typedef struct ix_side_t {
    const uint16_t *ids;
    uint16_t n;
    uint16_t *start;
    uint16_t *cnt;
    uint16_t *ent;
} ix_side_t;

/* Counts, per row, the list entries that name it (in start[]); ids that are not rows are skipped. */
static void side_count(const ix_side_t *s, const uint16_t *l, uint8_t n) {
    for (uint8_t i = 0; i < n; i++) {
        uint16_t p = ids_find(s->ids, s->n, l[i]);
        if (p != RXW_NONE) {
            s->start[p]++;
        }
    }
}

/* Appends consumer idx to the row of each id of its list, once per row (consumers arrive in ascending order). */
static void side_fill(const ix_side_t *s, const uint16_t *l, uint8_t n, uint16_t idx) {
    for (uint8_t i = 0; i < n; i++) {
        uint16_t p = ids_find(s->ids, s->n, l[i]);
        if (p != RXW_NONE && !(s->cnt[p] > 0 && s->ent[s->start[p] + s->cnt[p] - 1] == idx)) {
            s->ent[s->start[p] + s->cnt[p]] = idx;
            s->cnt[p]++;
        }
    }
}

static void side_zero(const ix_side_t *s) {
    for (uint16_t i = 0; i < s->n; i++) {
        s->start[i] = 0;
    }
}

/* Turns the per-row counts in start[] into start offsets, and clears the fill counters. */
static void side_offsets(const ix_side_t *s) {
    uint16_t run = 0;
    for (uint16_t i = 0; i < s->n; i++) {
        uint16_t c = s->start[i];
        s->start[i] = run;
        s->cnt[i] = 0;
        run = (uint16_t)(run + c);
    }
}

static void build(const rx_wiring_t *w, uint16_t *a, const ix_off_t *o) {
    ix_side_t fs = {a, w->n_types, a + w->n_types, a + o->fcnt, a + o->fent};
    ix_side_t rs = {a, w->n_types, a + o->rstart, a + o->rcnt, a + o->rent};
    sort_ids(w, a);
    side_zero(&fs);
    side_zero(&rs);
    for (uint8_t f = 0; f < w->n_folds; f++) {
        side_count(&fs, w->folds[f].in, w->folds[f].n_in);
    }
    for (uint8_t c = 0; c < w->n_reactors; c++) {
        side_count(&rs, w->reactors[c].in, w->reactors[c].n_in);
    }
    side_offsets(&fs);
    side_offsets(&rs);
    for (uint8_t f = 0; f < w->n_folds; f++) {
        side_fill(&fs, w->folds[f].in, w->folds[f].n_in, f);
    }
    for (uint8_t c = 0; c < w->n_reactors; c++) {
        side_fill(&rs, w->reactors[c].in, w->reactors[c].n_in, c);
    }
}

bool rxwire_index(const rx_wiring_t *w, void *storage, size_t cap, rx_index_t *out) {
    size_t fe, re;
    if (out == NULL || storage == NULL || ((uintptr_t)storage & 7u) != 0 || !rxwire_well_formed(w)) {
        return false;
    }
    entry_totals(w, &fe, &re);
    ix_off_t o = ix_offsets(w->n_types, fe, re);
    if (cap < bytes_for(&o)) {
        return false;
    }
    ix_hdr_t header = {0};
    uint16_t *words = storage;
    header.n_types = w->n_types;
    header.n_fent = (uint16_t)fe;
    header.n_rent = (uint16_t)re;
    memcpy(storage, &header, sizeof header);
    build(w, words + sizeof header / sizeof *words, &o);
    out->base_ = storage;
    return true;
}

static const uint16_t *ix_words(const void *base, ix_hdr_t *header) {
    const uint16_t *words = base;
    memcpy(header, base, sizeof *header);
    return words + sizeof *header / sizeof *words;
}

bool rxwire_lookup(const rx_index_t *ix, uint16_t type, rx_consumers_t *out) {
    if (out == NULL) {
        return false;
    }
    *out = (rx_consumers_t){NULL, 0, NULL, 0};
    if (ix == NULL || ix->base_ == NULL) {
        return false;
    }
    ix_hdr_t h;
    const uint16_t *a = ix_words(ix->base_, &h);
    uint16_t p = ids_find(a, h.n_types, type);
    if (p == RXW_NONE) {
        return false;
    }
    ix_off_t o = ix_offsets(h.n_types, h.n_fent, h.n_rent);
    out->folds = a + o.fent + a[h.n_types + p];
    out->n_folds = a[o.fcnt + p];
    out->reactors = a + o.rent + a[o.rstart + p];
    out->n_reactors = a[o.rcnt + p];
    return true;
}

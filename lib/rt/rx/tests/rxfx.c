/* Scripted fixture shared by the rx tests (single-threaded, one fixture per test process).
 *
 * Types: ids 1-8 EV_SESSION, 9-12 EV_DURABLE, 13-16 EV_EPHEMERAL, every payload one uint64 tag. fx_ev builds an
 * event of a type (any id, also unknown ones) with header fields derived from the tag and seq 0x5EC0DE.
 * fx_build(folds, reactors, ...) fills the wiring `fx_cfg.wiring` and the rest of `fx_cfg` (queue of 64 events,
 * a log of up to 1024, index and scratch storage, `nsl` slices of type fx_slice_t = fx_sl[0..nsl)) from specs that
 * the caller keeps alive (versions by content). It does NOT call rx_init. Slices start as {id = index, mode 0,
 * count 0, sum 0}.
 * Fold (one function for all, identified by its slice id): appends a trace record ('F', id) and then, by slice mode
 * 0: count++ and sum += tag; mode 1: changes nothing; mode 2: count++ only when the tag is even.
 * Reactor k (the k-th reactor of the table): appends ('R', k) with seen = count of its first read slice (or
 * 0xFFFF without reads), cap and n0 as received, the first three slice pointers it got; then, if the event type is
 * `trig` (0 = any) and the tag parity matches `par` (0 any, 1 even, 2 odd), it rx_emit()s one event per out[j], in
 * order, of type out[j] and tag = tag * 100 + k * 10 + j + 1. */
#include <stdint.h>
#include <string.h>

#include "lib/rt/rx/rx.h"

#define FX_MAXTR 4096u
typedef struct fx_slice_t {
    uint32_t id, mode;
    uint64_t count, sum;
} fx_slice_t;
typedef struct fx_fold_t {
    uint8_t slice;
    uint16_t in[6];
    uint8_t n_in;
} fx_fold_t;
typedef struct fx_react_t {
    uint16_t in[6];
    uint8_t n_in;
    uint8_t reads[18];
    uint8_t n_reads;
    uint16_t emits[4];
    uint8_t n_emits;
    uint8_t max_emit, rank;
    uint16_t trig;
    uint8_t par;
    uint16_t out[10];
    uint8_t n_out;
} fx_react_t;
typedef struct fx_tr_t {
    char kind;
    uint8_t id, cap, n0;
    uint16_t type;
    uint32_t seq;
    uint64_t tag, seen;
    uintptr_t p[3];
} fx_tr_t;

static fx_tr_t g_tr[FX_MAXTR];
static uint32_t g_ntr;
static rx_config_t g_cfg;
static fx_slice_t g_sl[8];
static ev_type_t g_types[16];

static const fx_react_t *g_rs;
static rx_wiring_t g_w;
static rx_fold_desc_t g_fd[8];
static rx_reactor_desc_t g_rd[8];
static rx_slice_t g_slices[8];
static ev_t g_q[64];
static ev_t g_log[1024];
static uint64_t g_ix[2048];
static uint64_t g_scr[64];
static const char *const g_names[16] = {"t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8",
                                        "t9", "t10", "t11", "t12", "t13", "t14", "t15", "t16"};

/* Accessors: the fixture objects are private; the tests reach them as fx_tr, fx_ntr, fx_cfg, fx_sl, fx_types. */
fx_tr_t *fx_tr_buf(void) {
    return g_tr;
}

uint32_t *fx_ntr_ptr(void) {
    return &g_ntr;
}

rx_config_t *fx_cfg_ptr(void) {
    return &g_cfg;
}

fx_slice_t *fx_sl_buf(void) {
    return g_sl;
}

ev_type_t *fx_types_buf(void) {
    return g_types;
}

uint64_t fx_tag(const ev_t *e) {
    uint64_t t;
    memcpy(&t, e->p.b, sizeof t);
    return t;
}

void fx_ev(ev_t *e, uint16_t type, uint64_t tag) {
    memset(e, 0, sizeof *e);
    e->h.type = type;
    e->h.ver = 1;
    memcpy(e->p.b, &tag, sizeof tag);
    e->h.flags = (uint8_t)tag;
    e->h.corr = (uint32_t)(tag * 7u + 1u);
    e->h.seq = 0x5EC0DEu;
    e->h.mono_ms = tag + 1000u;
}

static fx_tr_t *tr_add(char kind, uint8_t id, const ev_t *e) {
    fx_tr_t *t;
    if (g_ntr >= FX_MAXTR) {
        static fx_tr_t sink;
        return &sink;
    }
    t = &g_tr[g_ntr++];
    memset(t, 0, sizeof *t);
    t->kind = kind;
    t->id = id;
    t->type = e->h.type;
    t->seq = (uint32_t)e->h.seq;
    t->tag = fx_tag(e);
    return t;
}

static void fx_fold(void *s, const ev_t *e) {
    fx_slice_t *sl = s;
    fx_tr_t *t = tr_add('F', (uint8_t)sl->id, e);
    t->seen = sl->count;
    t->p[0] = (uintptr_t)s;
    if (sl->mode == 0) {
        sl->count++;
        sl->sum += t->tag;
    } else if (sl->mode == 2 && (t->tag & 1u) == 0) {
        sl->count++;
    }
}

static void fx_react(unsigned k, const void *const *sl, const ev_t *e, rx_emit_t *out) {
    const fx_react_t *r = &g_rs[k];
    fx_tr_t *t = tr_add('R', (uint8_t)k, e);
    unsigned j;
    t->cap = out->cap;
    t->n0 = out->n;
    t->seen = r->n_reads ? ((const fx_slice_t *)sl[0])->count : 0xFFFFu;
    for (j = 0; j < 3 && j < r->n_reads; j++) t->p[j] = (uintptr_t)sl[j];
    if (r->trig != 0 && r->trig != e->h.type) return;
    if (r->par == 1 && (t->tag & 1u) != 0) return;
    if (r->par == 2 && (t->tag & 1u) == 0) return;
    for (j = 0; j < r->n_out; j++) {
        ev_t x;
        fx_ev(&x, r->out[j], t->tag * 100u + k * 10u + j + 1u);
        (void)rx_emit(out, &x);
    }
}

#define FXR(K)                                                                    \
    static void fx_r##K(const void *const *sl, const ev_t *e, rx_emit_t *out) { \
        fx_react(K, sl, e, out);                                                  \
    }
FXR(0) FXR(1) FXR(2) FXR(3) FXR(4) FXR(5) FXR(6) FXR(7)
static const rx_react_fn g_rfn[8] = {fx_r0, fx_r1, fx_r2, fx_r3, fx_r4, fx_r5, fx_r6, fx_r7};

void fx_build(const fx_fold_t *f, unsigned nf, const fx_react_t *r, unsigned nr, uint8_t nsl, uint32_t qcap,
              uint32_t logcap) {
    unsigned i;
    memset(g_sl, 0, sizeof g_sl);
    memset(&g_cfg, 0, sizeof g_cfg);
    memset(&g_w, 0, sizeof g_w);
    g_ntr = 0;
    g_rs = r;
    for (i = 0; i < 16; i++) {
        g_types[i] = (ev_type_t){(uint16_t)(i + 1), 1, (uint8_t)(i < 8 ? EV_SESSION : i < 12 ? EV_DURABLE : EV_EPHEMERAL), 0, 8,
                                  g_names[i]};
    }
    for (i = 0; i < nf; i++) {
        g_fd[i] = (rx_fold_desc_t){f[i].slice, f[i].in, f[i].n_in, fx_fold, "fold"};
    }
    for (i = 0; i < nr; i++) {
        g_rd[i] = (rx_reactor_desc_t){r[i].in,    r[i].n_in,     r[i].reads, r[i].n_reads, r[i].emits,
                                      r[i].n_emits, r[i].max_emit, r[i].rank,  g_rfn[i],     "react"};
    }
    for (i = 0; i < 8; i++) {
        g_sl[i].id = i;
        g_slices[i] = (rx_slice_t){&g_sl[i], sizeof g_sl[i]};
    }
    g_w = (rx_wiring_t){g_types, 16, g_fd, (uint8_t)nf, g_rd, (uint8_t)nr, nsl};
    g_cfg = (rx_config_t){&g_w,  g_slices,    nsl,   g_q,          qcap, g_log, logcap,
                          g_ix, sizeof g_ix, g_scr, sizeof g_scr, RX_VERSIONS_BY_CONTENT};
}

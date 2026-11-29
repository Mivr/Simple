/* Tests for rxwire.h: every table and list of these wirings is a separate file-scope array of exactly the length
 * the wiring declares, with no slot behind it. Under san a read of element n of any of them is an ASan global
 * redzone hit; in release the tests check the verdicts, the reports and the index. Public header only. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/rxindex/rxindex.h"
#include "lib/rt/rxwire/rxwire.h"
#include "ctest/ctest.h"

#define NO RXW_NONE

static void fn_fold(void *slice, const ev_t *e) {
    (void)slice;
    (void)e;
    abort();
}

static void fn_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    (void)e;
    (void)out;
    abort();
}

#define L16(name, ...) static const uint16_t name[] = {__VA_ARGS__}
#define L8(name, ...) static const uint8_t name[] = {__VA_ARGS__}
#define NN(a) ((uint8_t)(sizeof(a) / sizeof((a)[0])))
#define TY(id, cls) {id, 1, cls, 0, 0, "t"}
#define FD(sl, in) {sl, in, NN(in), fn_fold, "f"}
#define RX(in, rd, em, mx, rk) {in, NN(in), rd, NN(rd), em, NN(em), mx, rk, fn_react, "r"}
#define RX0(in, rk) {in, NN(in), NULL, 0, NULL, 0, 0, rk, fn_react, "r"}
#define WIRE(T, F, R, ns) {T, (uint16_t)(sizeof(T) / sizeof((T)[0])), F, NN(F), R, NN(R), ns}

/* A1: one reactor */
static const ev_type_t A1_T[] = {TY(1, EV_SESSION), TY(2, EV_DURABLE)};
L16(A1_fi, 2);
static const rx_fold_desc_t A1_F[] = {FD(0, A1_fi)};
L16(A1_in, 1);
L16(A1_em, 2);
L8(A1_rd, 0);
static const rx_reactor_desc_t A1_R[] = {RX(A1_in, A1_rd, A1_em, 1, 4)};
static const rx_wiring_t A1 = WIRE(A1_T, A1_F, A1_R, 1);

/* A2: two reactors of equal rank */
static const ev_type_t A2_T[] = {TY(1, EV_SESSION), TY(2, EV_DURABLE), TY(3, EV_DURABLE)};
L16(A2_fi, 2, 3);
static const rx_fold_desc_t A2_F[] = {FD(0, A2_fi)};
L16(A2_in, 1);
L16(A2_em0, 2);
L16(A2_em1, 3);
L8(A2_rd, 0);
static const rx_reactor_desc_t A2_R[] = {RX(A2_in, A2_rd, A2_em0, 1, 4), RX(A2_in, A2_rd, A2_em1, 1, 4)};
static const rx_wiring_t A2 = WIRE(A2_T, A2_F, A2_R, 1);

/* A5: five reactors of equal rank */
static const ev_type_t A5_T[] = {TY(1, EV_SESSION), TY(2, EV_DURABLE), TY(3, EV_DURABLE),
                                 TY(4, EV_DURABLE), TY(5, EV_DURABLE), TY(6, EV_DURABLE)};
L16(A5_fi, 2, 3, 4, 5, 6);
static const rx_fold_desc_t A5_F[] = {FD(0, A5_fi)};
L16(A5_in, 1);
L16(A5_e0, 2);
L16(A5_e1, 3);
L16(A5_e2, 4);
L16(A5_e3, 5);
L16(A5_e4, 6);
L8(A5_rd, 0);
static const rx_reactor_desc_t A5_R[] = {RX(A5_in, A5_rd, A5_e0, 1, 7), RX(A5_in, A5_rd, A5_e1, 1, 7),
                                         RX(A5_in, A5_rd, A5_e2, 1, 7), RX(A5_in, A5_rd, A5_e3, 1, 7),
                                         RX(A5_in, A5_rd, A5_e4, 1, 7)};
static const rx_wiring_t A5 = WIRE(A5_T, A5_F, A5_R, 1);

/* C2: a chain of two reactors, ranks 1 and 2 */
static const ev_type_t C2_T[] = {TY(1, EV_SESSION), TY(2, EV_DURABLE), TY(3, EV_DURABLE)};
L16(C2_fi, 3);
static const rx_fold_desc_t C2_F[] = {FD(0, C2_fi)};
L16(C2_i0, 1);
L16(C2_i1, 2);
L16(C2_e0, 2);
L16(C2_e1, 3);
L8(C2_rd, 0);
static const rx_reactor_desc_t C2_R[] = {RX(C2_i0, C2_rd, C2_e0, 1, 1), RX(C2_i1, C2_rd, C2_e1, 1, 2)};
static const rx_wiring_t C2 = WIRE(C2_T, C2_F, C2_R, 1);

/* C5: a chain of five reactors, ranks 1..5 */
static const ev_type_t C5_T[] = {TY(1, EV_SESSION), TY(2, EV_DURABLE), TY(3, EV_DURABLE),
                                 TY(4, EV_DURABLE), TY(5, EV_DURABLE), TY(6, EV_DURABLE)};
L16(C5_fi, 6);
static const rx_fold_desc_t C5_F[] = {FD(0, C5_fi)};
L16(C5_i0, 1);
L16(C5_i1, 2);
L16(C5_i2, 3);
L16(C5_i3, 4);
L16(C5_i4, 5);
L16(C5_e0, 2);
L16(C5_e1, 3);
L16(C5_e2, 4);
L16(C5_e3, 5);
L16(C5_e4, 6);
L8(C5_rd, 0);
static const rx_reactor_desc_t C5_R[] = {RX(C5_i0, C5_rd, C5_e0, 1, 1), RX(C5_i1, C5_rd, C5_e1, 1, 2),
                                         RX(C5_i2, C5_rd, C5_e2, 1, 3), RX(C5_i3, C5_rd, C5_e3, 1, 4),
                                         RX(C5_i4, C5_rd, C5_e4, 1, 5)};
static const rx_wiring_t C5 = WIRE(C5_T, C5_F, C5_R, 1);

/* E2: two reactors of equal rank, the second eats what the first emits: a rank cycle */
static const ev_type_t E2_T[] = {TY(1, EV_SESSION), TY(2, EV_DURABLE)};
L16(E2_fi, 2);
static const rx_fold_desc_t E2_F[] = {FD(0, E2_fi)};
L16(E2_i0, 1);
L16(E2_i1, 2);
L16(E2_e0, 2);
static const rx_reactor_desc_t E2_R[] = {RX(E2_i0, A1_rd, E2_e0, 1, 3), RX0(E2_i1, 3)};
static const rx_wiring_t E2 = WIRE(E2_T, E2_F, E2_R, 1);

/* E5: five reactors of equal rank; the last one eats the type the first emits */
static const ev_type_t E5_T[] = {TY(1, EV_SESSION), TY(2, EV_DURABLE), TY(3, EV_DURABLE)};
L16(E5_fi, 3);
static const rx_fold_desc_t E5_F[] = {FD(0, E5_fi)};
L16(E5_i, 1);
L16(E5_ilast, 3, 1);
L16(E5_em, 3);
static const rx_reactor_desc_t E5_R[] = {RX(E5_i, A1_rd, E5_em, 1, 2), RX0(E5_i, 2), RX0(E5_i, 2), RX0(E5_i, 2),
                                         RX0(E5_ilast, 2)};
static const rx_wiring_t E5 = WIRE(E5_T, E5_F, E5_R, 1);

/* F2: two folds on the same slice; F3: three folds on three slices, each read */
static const ev_type_t F2_T[] = {TY(1, EV_SESSION), TY(2, EV_DURABLE)};
L16(F2_f0, 2);
L16(F2_f1, 1);
static const rx_fold_desc_t F2_F[] = {FD(0, F2_f0), FD(0, F2_f1)};
static const rx_reactor_desc_t F2_R[] = {RX(A1_in, A1_rd, A1_em, 1, 4)};
static const rx_wiring_t F2 = WIRE(F2_T, F2_F, F2_R, 1);

static const ev_type_t F3_T[] = {TY(1, EV_SESSION), TY(2, EV_DURABLE), TY(3, EV_DURABLE)};
L16(F3_f0, 2);
L16(F3_f1, 1);
L16(F3_f2, 3);
static const rx_fold_desc_t F3_F[] = {FD(0, F3_f0), FD(1, F3_f1), FD(2, F3_f2)};
L8(F3_rd, 0, 1, 2);
L16(F3_em, 2, 3);
static const rx_reactor_desc_t F3_R[] = {RX(A1_in, F3_rd, F3_em, 2, 4)};
static const rx_wiring_t F3 = WIRE(F3_T, F3_F, F3_R, 3);

/* F4: the last fold's slice is out of range for a reactor read (unread), and one type row with a bad class */
static const ev_type_t F4_T[] = {TY(1, EV_SESSION), TY(2, EV_DURABLE), TY(3, 0)};
static const rx_fold_desc_t F4_F[] = {FD(0, A1_fi), FD(1, A1_fi)};
L8(F4_rd, 2);
static const rx_reactor_desc_t F4_R[] = {RX(A1_in, F4_rd, A1_em, 1, 4)};
static const rx_wiring_t F4_unread = WIRE(F4_T, F4_F, F4_R, 3);

static void ok(ctest_t *t, const rx_wiring_t *w, uint16_t depth, uint16_t fanout) {
    rxwire_report_t r;
    memset(&r, 0xA5, sizeof r);
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(w, &r), (int64_t)RXW_OK);
    CHECK_EQ_U64(t, r.depth, depth);
    CHECK_EQ_U64(t, r.fanout, fanout);
}

static uint64_t g_store[256];

static void index_of(ctest_t *t, const rx_wiring_t *w) {
    rx_index_t ix;
    rx_consumers_t c;
    size_t n = rxwire_index_bytes(w);
    uint16_t i, k;
    uint8_t a;
    CHECK(t, n >= 16 && n <= sizeof g_store);
    if (!(n >= 16 && n <= sizeof g_store)) {
        return;
    }
    CHECK(t, rxwire_index(w, g_store, n, &ix));
    for (i = 0; i < w->n_types; i++) {
        uint16_t nf = 0, nr = 0;
        for (k = 0; k < w->n_folds; k++) {
            for (a = 0; a < w->folds[k].n_in; a++) {
                if (w->folds[k].in[a] == w->types[i].id) {
                    nf++;
                    break;
                }
            }
        }
        for (k = 0; k < w->n_reactors; k++) {
            for (a = 0; a < w->reactors[k].n_in; a++) {
                if (w->reactors[k].in[a] == w->types[i].id) {
                    nr++;
                    break;
                }
            }
        }
        CHECK(t, rxwire_lookup(&ix, w->types[i].id, &c));
        CHECK_EQ_U64(t, c.n_folds, nf);
        CHECK_EQ_U64(t, c.n_reactors, nr);
    }
    CHECK(t, !rxwire_lookup(&ix, 0, &c));
    CHECK(t, !rxwire_lookup(&ix, 99, &c));
}


/* ---- a poison row directly behind each reactor table: reading element n changes the verdict, the depth or the fan-out */

#define RXE(in, em, mx, rk) {in, NN(in), NULL, 0, em, NN(em), mx, rk, fn_react, "p"}

L16(PO_x, 77);
L16(PO_in2, 2);
L16(PO_in6, 6);
static const ev_type_t PA1_T[] = {TY(1, EV_SESSION), TY(2, EV_DURABLE), TY(77, EV_DURABLE)};
L16(PA1_fi, 2, 77);
static const rx_fold_desc_t PA1_F[] = {FD(0, PA1_fi)};
static const ev_type_t PA5_T[] = {TY(1, EV_SESSION), TY(2, EV_DURABLE), TY(3, EV_DURABLE), TY(4, EV_DURABLE),
                                  TY(5, EV_DURABLE), TY(6, EV_DURABLE), TY(77, EV_DURABLE)};
L16(PA5_fi, 2, 3, 4, 5, 6, 77);
static const rx_fold_desc_t PA5_F[] = {FD(0, PA5_fi)};
L16(PC5_fi, 6, 77);
static const rx_fold_desc_t PC5_F[] = {FD(0, PC5_fi)};

#define POISONED(NAME, TYPES, FOLDS, N, RP, PIN, ...)                                                    \
    static const struct {                                                                                \
        rx_reactor_desc_t r[N];                                                                          \
        rx_reactor_desc_t poison;                                                                        \
    } NAME##_R = {{__VA_ARGS__}, RXE(PIN, PO_x, 8, RP)};                                                 \
    static const rx_wiring_t NAME = WIRE(TYPES, FOLDS, NAME##_R.r, 1)

#define A1_REACT RX(A1_in, A1_rd, A1_em, 1, 4)
#define A5_REACTS RX(A5_in, A5_rd, A5_e0, 1, 7), RX(A5_in, A5_rd, A5_e1, 1, 7), RX(A5_in, A5_rd, A5_e2, 1, 7), \
                  RX(A5_in, A5_rd, A5_e3, 1, 7), RX(A5_in, A5_rd, A5_e4, 1, 7)
#define C5_REACTS RX(C5_i0, C5_rd, C5_e0, 1, 1), RX(C5_i1, C5_rd, C5_e1, 1, 2), RX(C5_i2, C5_rd, C5_e2, 1, 3), \
                  RX(C5_i3, C5_rd, C5_e3, 1, 4), RX(C5_i4, C5_rd, C5_e4, 1, 5)

POISONED(PA1_lo, PA1_T, PA1_F, 1, 0, PO_in2, A1_REACT);
POISONED(PA1_eq, PA1_T, PA1_F, 1, 4, PO_in2, A1_REACT);
POISONED(PA1_hi, PA1_T, PA1_F, 1, 255, PO_in2, A1_REACT);
POISONED(PA5_lo, PA5_T, PA5_F, 5, 0, PO_in2, A5_REACTS);
POISONED(PA5_eq, PA5_T, PA5_F, 5, 7, PO_in2, A5_REACTS);
POISONED(PA5_hi, PA5_T, PA5_F, 5, 255, PO_in2, A5_REACTS);
POISONED(PC5_lo, PA5_T, PC5_F, 5, 0, PO_in6, C5_REACTS);
POISONED(PC5_eq, PA5_T, PC5_F, 5, 5, PO_in6, C5_REACTS);
POISONED(PC5_hi, PA5_T, PC5_F, 5, 255, PO_in6, C5_REACTS);

static void t_table_poison_row(ctest_t *t) {
    ok(t, &PA1_lo, 2, 1);
    ok(t, &PA1_eq, 2, 1);
    ok(t, &PA1_hi, 2, 1);
    ok(t, &PA5_lo, 2, 1);
    ok(t, &PA5_eq, 2, 1);
    ok(t, &PA5_hi, 2, 1);
    ok(t, &PC5_lo, 6, 1);
    ok(t, &PC5_eq, 6, 1);
    ok(t, &PC5_hi, 6, 1);
}

static void t_table_poison_row_index(ctest_t *t) {
    rx_index_t ix;
    rx_consumers_t c;
    size_t n;
    /* the poison row eats a type: reading it as a reactor would add a consumer and change the size */
    n = rxwire_index_bytes(&PA1_hi);
    CHECK_EQ_U64(t, n, 56); /* 3 types, E = 2 (fold) + 1 (reactor) = 3: 16 + 30 + 6 = 52 -> 56 */
    CHECK(t, rxwire_index(&PA1_hi, g_store, rxwire_index_bytes(&PA1_hi), &ix));
    CHECK(t, rxwire_lookup(&ix, 2, &c));
    CHECK_EQ_U64(t, c.n_reactors, 0);
    CHECK_EQ_U64(t, c.n_folds, 1);
    CHECK(t, rxwire_lookup(&ix, 77, &c));
    CHECK_EQ_U64(t, c.n_reactors, 0);
    CHECK(t, rxwire_index(&PC5_hi, g_store, rxwire_index_bytes(&PC5_hi), &ix));
    CHECK(t, rxwire_lookup(&ix, 6, &c));
    CHECK_EQ_U64(t, c.n_reactors, 0);
    CHECK_EQ_U64(t, c.n_folds, 1);
    CHECK(t, rxwire_lookup(&ix, 5, &c));
    CHECK_EQ_U64(t, c.n_reactors, 1);
}

/* ---- the poison row has the rank of a real reactor and would build a longer chain than the real wiring has ---- */

#define POISONED2(NAME, TYPES, FOLDS, N, RP, PIN, PEM, ...)                                              \
    static const struct {                                                                                \
        rx_reactor_desc_t r[N];                                                                          \
        rx_reactor_desc_t poison;                                                                        \
    } NAME##_R = {{__VA_ARGS__}, RXE(PIN, PEM, 8, RP)};                                                  \
    static const rx_wiring_t NAME = WIRE(TYPES, FOLDS, NAME##_R.r, 1)

L16(PO_e1, 1);
L16(PO_e11, 11);
L16(PO_in12, 12);
L16(PO_in1, 1);
L16(PO_in2b, 2);
L16(PO_in6b, 6);

/* one reactor, rank 4: chain 1 -> 2 (depth 2); poison eats 2 and emits 1, so 2 would get depth 3 */
POISONED2(PX1_4, A1_T, A1_F, 1, 4, PO_in2b, PO_e1, A1_REACT);
/* five reactors of rank 7 (1 -> 2..6, depth 2); poison eats 2 and emits 1: depth 3 */
POISONED2(PX5_7, A5_T, A5_F, 5, 7, PO_in2b, PO_e1, A5_REACTS);
/* chain of five, ranks 1..5 (depth 6); poison eats the tail 6 and emits the head 1: depth 7; rank 1, 3 and 5 */
POISONED2(PXC_1, C5_T, C5_F, 5, 1, PO_in6b, PO_e1, C5_REACTS);
POISONED2(PXC_3, C5_T, C5_F, 5, 3, PO_in6b, PO_e1, C5_REACTS);
POISONED2(PXC_5, C5_T, C5_F, 5, 5, PO_in6b, PO_e1, C5_REACTS);

/* two chains: A is 1 -> 2 (rank 2); B is 11 -> 12 (rank 1) -> 13 (rank 3), depth 3 */
static const ev_type_t PB_T[] = {TY(1, EV_SESSION), TY(2, EV_DURABLE), TY(11, EV_SESSION), TY(12, EV_DURABLE),
                                 TY(13, EV_DURABLE)};
L16(PB_fi, 2, 13);
static const rx_fold_desc_t PB_F[] = {FD(0, PB_fi)};
L16(PB_a_in, 1);
L16(PB_a_em, 2);
L16(PB_b1_in, 11);
L16(PB_b1_em, 12);
L16(PB_b2_in, 12);
L16(PB_b2_em, 13);
L8(PB_rd, 0);
#define PB_REACTS RX(PB_a_in, PB_rd, PB_a_em, 1, 2), RX(PB_b1_in, PB_rd, PB_b1_em, 1, 1), \
                  RX(PB_b2_in, PB_rd, PB_b2_em, 1, 3)
/* poison eats the tail of A (or its head) and emits the head of B: dep would be 4 (or 5) against 3 */
POISONED2(PXB_t1, PB_T, PB_F, 3, 1, PO_in2b, PO_e11, PB_REACTS);
POISONED2(PXB_t2, PB_T, PB_F, 3, 2, PO_in2b, PO_e11, PB_REACTS);
POISONED2(PXB_t3, PB_T, PB_F, 3, 3, PO_in2b, PO_e11, PB_REACTS);
POISONED2(PXB_h1, PB_T, PB_F, 3, 1, PO_in1, PO_e11, PB_REACTS);
POISONED2(PXB_h2, PB_T, PB_F, 3, 2, PO_in1, PO_e11, PB_REACTS);
POISONED2(PXB_h3, PB_T, PB_F, 3, 3, PO_in1, PO_e11, PB_REACTS);
/* poison eats the middle of B and emits the head of A */
POISONED2(PXB_m1, PB_T, PB_F, 3, 1, PO_in12, PO_e1, PB_REACTS);
POISONED2(PXB_m2, PB_T, PB_F, 3, 2, PO_in12, PO_e1, PB_REACTS);
POISONED2(PXB_m3, PB_T, PB_F, 3, 3, PO_in12, PO_e1, PB_REACTS);

static void t_table_poison_same_rank_longer_chain(ctest_t *t) {
    ok(t, &PX1_4, 2, 1);
    ok(t, &PX5_7, 2, 1);
    ok(t, &PXC_1, 6, 1);
    ok(t, &PXC_3, 6, 1);
    ok(t, &PXC_5, 6, 1);
    ok(t, &PXB_t1, 3, 1);
    ok(t, &PXB_t2, 3, 1);
    ok(t, &PXB_t3, 3, 1);
    ok(t, &PXB_h1, 3, 1);
    ok(t, &PXB_h2, 3, 1);
    ok(t, &PXB_h3, 3, 1);
    ok(t, &PXB_m1, 3, 1);
    ok(t, &PXB_m2, 3, 1);
    ok(t, &PXB_m3, 3, 1);
}

/* three independent single-edge chains at ranks 2, 5 and 9 (depth 2); the poison row has the rank of one of them and
 * eats the tail of another while emitting the head of its own-rank chain: that head's depth is final when the poison
 * row is reached, in a walk by rank in either direction, so the tail would reach depth 3 */
static const ev_type_t PT_T[] = {TY(1, EV_SESSION),  TY(2, EV_DURABLE),  TY(11, EV_SESSION),
                                 TY(12, EV_DURABLE), TY(21, EV_SESSION), TY(22, EV_DURABLE)};
L16(PT_fi, 2, 12, 22);
static const rx_fold_desc_t PT_F[] = {FD(0, PT_fi)};
L16(PT_i0, 1);
L16(PT_e0, 2);
L16(PT_i1, 11);
L16(PT_e1, 12);
L16(PT_i2, 21);
L16(PT_e2, 22);
L16(PT_h0, 1);
L16(PT_h1, 11);
L16(PT_h2, 21);
L16(PT_t0, 2);
L16(PT_t1, 12);
L16(PT_t2, 22);
#define PT_REACTS RX(PT_i0, PB_rd, PT_e0, 1, 2), RX(PT_i1, PB_rd, PT_e1, 1, 5), RX(PT_i2, PB_rd, PT_e2, 1, 9)
POISONED2(PXT_2, PT_T, PT_F, 3, 2, PT_t1, PT_h0, PT_REACTS);
POISONED2(PXT_2b, PT_T, PT_F, 3, 2, PT_t2, PT_h0, PT_REACTS);
POISONED2(PXT_5, PT_T, PT_F, 3, 5, PT_t2, PT_h1, PT_REACTS);
POISONED2(PXT_5b, PT_T, PT_F, 3, 5, PT_t0, PT_h1, PT_REACTS);
POISONED2(PXT_9, PT_T, PT_F, 3, 9, PT_t0, PT_h2, PT_REACTS);
POISONED2(PXT_9b, PT_T, PT_F, 3, 9, PT_t1, PT_h2, PT_REACTS);

static void t_table_poison_same_rank_chains(ctest_t *t) {
    ok(t, &PXT_2, 2, 1);
    ok(t, &PXT_2b, 2, 1);
    ok(t, &PXT_5, 2, 1);
    ok(t, &PXT_5b, 2, 1);
    ok(t, &PXT_9, 2, 1);
    ok(t, &PXT_9b, 2, 1);
}

static void t_table_valid_equal_ranks(ctest_t *t) {
    ok(t, &A1, 2, 1);
    ok(t, &A2, 2, 1);
    ok(t, &A5, 2, 1);
}

static void t_table_valid_chains(ctest_t *t) {
    ok(t, &C2, 3, 1);
    ok(t, &C5, 6, 1);
    ok(t, &F3, 2, 2);
}

static void t_table_rank_cycle(ctest_t *t) {
    rxwire_report_t r;
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&E2, &r), (int64_t)RXW_RANK_CYCLE);
    CHECK_EQ_U64(t, r.type, 2);
    CHECK_EQ_U64(t, r.other, 0);
    CHECK_EQ_U64(t, r.reactor, 1);
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&E5, &r), (int64_t)RXW_RANK_CYCLE);
    CHECK_EQ_U64(t, r.type, 3);
    CHECK_EQ_U64(t, r.other, 0);
    CHECK_EQ_U64(t, r.reactor, 4);
}

static void t_table_fold_errors(ctest_t *t) {
    rxwire_report_t r;
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&F2, &r), (int64_t)RXW_SLICE_TWO_FOLDS);
    CHECK_EQ_U64(t, r.fold, 1);
    CHECK_EQ_U64(t, r.other, 0);
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&F4_unread, &r), (int64_t)RXW_UNKNOWN_CLASS);
    CHECK_EQ_U64(t, r.type, 3);
}

static void t_table_index(ctest_t *t) {
    CHECK(t, rxwire_index_bytes(&A1) >= 16);
    index_of(t, &A1);
    index_of(t, &A2);
    index_of(t, &A5);
    index_of(t, &C2);
    index_of(t, &C5);
    index_of(t, &E2);
    index_of(t, &E5);
    index_of(t, &F2);
    index_of(t, &F3);
}

CTEST_SUITE("rxwire_table",
    {"table_valid_equal_ranks", t_table_valid_equal_ranks},
    {"table_valid_chains", t_table_valid_chains},
    {"table_rank_cycle", t_table_rank_cycle},
    {"table_fold_errors", t_table_fold_errors},
    {"table_index", t_table_index},
    {"table_poison_row", t_table_poison_row},
    {"table_poison_row_index", t_table_poison_row_index},
    {"table_poison_same_rank_longer_chain", t_table_poison_same_rank_longer_chain},
    {"table_poison_same_rank_chains", t_table_poison_same_rank_chains})

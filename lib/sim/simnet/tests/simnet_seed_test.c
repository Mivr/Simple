/* Tests for simnet.h: seeded faults (the seed-to-fault mapping), seed determinism of the byte/time trace, and
 * the framing canary: a known-bad client (assumes one read returns a whole frame) fails under the partial-frame
 * family, while a correct framing client survives every fault. Public header only. */
#include "lib/sim/simnet/tests/peerkit.h"

static void t_random_matches_rng_prediction(ctest_t *t) {
    uint64_t seed;
    for (seed = 1; seed <= 20; seed++) {
        simrng_t m;
        simrng_t before;
        int d;
        (void)setup(t, M_ECHO, 10, 64, seed);
        m = RG;
        before = RG;
        for (d = 0; d < 3; d++) {
            simnet_fault_t out = {0, 0, 0};
            uint64_t kind = 1u + simrng_below(&m, 9);
            uint64_t after = simrng_below(&m, 1001);
            uint64_t delay = simrng_below(&m, 501);
            CHECK(t, simnet_arm_random(&N, 1000, 500, &out));
            CHECK_EQ_U64(t, out.kind, kind);
            CHECK_EQ_U64(t, out.after_bytes, after);
            CHECK_EQ_U64(t, out.delay_ms, delay);
        }
        CHECK_EQ_U64(t, simnet_armed(&N), 3);
        CHECK_EQ_MEM(t, RG.s, sizeof RG.s, before.s, sizeof before.s); /* the host's rng is not advanced */
    }
}

static void t_random_zero_ranges_consume_nothing(ctest_t *t) {
    simrng_t m;
    int d;
    (void)setup(t, M_ECHO, 10, 64, 7);
    m = RG;
    for (d = 0; d < 3; d++) {
        simnet_fault_t out = {99, 99, 99};
        uint64_t kind = 1u + simrng_below(&m, 9);
        CHECK(t, simnet_arm_random(&N, 0, 0, &out));
        CHECK_EQ_U64(t, out.kind, kind);
        CHECK_EQ_U64(t, out.after_bytes, 0);
        CHECK_EQ_U64(t, out.delay_ms, 0);
    }
}

static void t_random_out_null_and_full_list(ctest_t *t) {
    simrng_t m;
    int d;
    simnet_fault_t out = {0, 0, 0};
    (void)setup(t, M_ECHO, 10, 64, 11);
    m = RG;
    CHECK(t, simnet_arm_random(&N, 5, 5, NULL));
    for (d = 1; d < 4; d++) CHECK(t, simnet_arm_random(&N, 5, 5, NULL));
    CHECK_EQ_U64(t, simnet_armed(&N), SIMNET_MAX_FAULTS);
    for (d = 0; d < 4; d++) {
        (void)simrng_below(&m, 9);
        (void)simrng_below(&m, 6);
        (void)simrng_below(&m, 6);
    }
    /* the list is full: not armed, but the three draws still happen and *out is set */
    {
        uint64_t kind = 1u + simrng_below(&m, 9);
        uint64_t after = simrng_below(&m, 6);
        uint64_t delay = simrng_below(&m, 6);
        CHECK(t, !simnet_arm_random(&N, 5, 5, &out));
        CHECK_EQ_U64(t, out.kind, kind);
        CHECK_EQ_U64(t, out.after_bytes, after);
        CHECK_EQ_U64(t, out.delay_ms, delay);
        CHECK_EQ_U64(t, simnet_armed(&N), SIMNET_MAX_FAULTS);
    }
}

static void t_random_without_rng(ctest_t *t) {
    simnet_fault_t out = {42, 42, 42};
    (void)setup(t, M_ECHO, 10, 64, 0);
    CHECK(t, !simnet_arm_random(&N, 5, 5, &out));
    CHECK_EQ_U64(t, out.kind, 42);
    CHECK_EQ_U64(t, out.after_bytes, 42);
    CHECK_EQ_U64(t, simnet_armed(&N), 0);
}

static void t_random_ranges_and_coverage(ctest_t *t) {
    unsigned kinds[SIMNET_FAULT_LAST + 1u], afters[8], delays[4];
    int i;
    unsigned k, covered = 0;
    memset(kinds, 0, sizeof kinds);
    memset(afters, 0, sizeof afters);
    memset(delays, 0, sizeof delays);
    (void)setup(t, M_ECHO, 10, 64, 99);
    for (i = 0; i < 400; i++) {
        simnet_fault_t out = {0, 0, 0};
        (void)simnet_arm_random(&N, 7, 3, &out);
        CHECK(t, out.kind >= 1 && out.kind <= SIMNET_FAULT_LAST);
        CHECK(t, out.after_bytes <= 7);
        CHECK(t, out.delay_ms <= 3);
        if (out.kind >= 1 && out.kind <= SIMNET_FAULT_LAST) kinds[out.kind]++;
        if (out.after_bytes <= 7) afters[out.after_bytes]++;
        if (out.delay_ms <= 3) delays[out.delay_ms]++;
    }
    for (k = 1; k <= SIMNET_FAULT_LAST; k++) covered += kinds[k] > 0;
    CHECK_EQ_U64(t, covered, SIMNET_FAULT_LAST);
    for (k = 0; k < 8; k++) CHECK(t, afters[k] > 0);
    for (k = 0; k < 4; k++) CHECK(t, delays[k] > 0);
}

static void t_different_seeds_different_faults(ctest_t *t) {
    static simnet_fault_t f[64];
    uint64_t seed;
    unsigned i, j, distinct = 0;
    for (seed = 1; seed <= 64; seed++) {
        (void)setup(t, M_ECHO, 10, 64, seed);
        CHECK(t, simnet_arm_random(&N, 1000, 1000, &f[seed - 1u]));
    }
    for (i = 0; i < 64; i++) {
        bool dup = false;
        for (j = 0; j < i; j++)
            if (f[i].kind == f[j].kind && f[i].after_bytes == f[j].after_bytes && f[i].delay_ms == f[j].delay_ms) dup = true;
        distinct += !dup;
    }
    CHECK(t, distinct >= 60);
}

/* ---- seed determinism of the whole byte/time trace ---- */
#define TR_MAX 1024u
static uint64_t TR[2][TR_MAX];
static size_t NTR[2];

static void tr(int w, uint64_t a, uint64_t b, uint64_t c, uint64_t d) {
    if (NTR[w] + 4u <= TR_MAX) {
        TR[w][NTR[w]++] = a;
        TR[w][NTR[w]++] = b;
        TR[w][NTR[w]++] = c;
        TR[w][NTR[w]++] = d;
    }
}

static uint64_t fnv(const uint8_t *p, size_t n) {
    uint64_t h = 1469598103934665603ull;
    size_t i;
    for (i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

static void scenario(ctest_t *t, uint64_t seed, int w) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, seed);
    simnet_stats_t st;
    int cycle, r;
    NTR[w] = 0;
    for (cycle = 0; cycle < 8; cycle++) {
        simnet_fault_t f = {0, 0, 0};
        ports_stream_err_t e;
        (void)simnet_arm_random(&N, 20, 300, &f);
        tr(w, 10, f.kind, f.after_bytes, f.delay_ms);
        e = conn(s, clk() + 1000);
        tr(w, 1, (uint64_t)e, 0, clk());
        if (e == E_OK) {
            e = wr(s, "r\n");
            tr(w, 2, (uint64_t)e, 0, clk());
            for (r = 0; r < 3; r++) {
                uint8_t b[16];
                size_t n = 0;
                e = rd(s, b, sizeof b, &n);
                tr(w, 3, (uint64_t)e, n, clk());
                tr(w, 4, e == E_OK ? fnv(b, n) : 0, 0, 0);
            }
            e = cl(s);
            tr(w, 5, (uint64_t)e, 0, clk());
        }
        simclock_advance(&CK, 5);
    }
    st = simnet_stats(&N);
    tr(w, st.connect_calls, st.connects, st.closes, st.resets);
    tr(w, st.bytes_to_peer, st.bytes_to_client, clk(), 0);
}

static void t_same_seed_same_trace(ctest_t *t) {
    uint64_t seed;
    for (seed = 1; seed <= 6; seed++) {
        scenario(t, seed, 0);
        scenario(t, seed, 1);
        CHECK(t, NTR[0] > 100);
        CHECK_EQ_U64(t, NTR[0], NTR[1]);
        CHECK_EQ_MEM(t, TR[0], NTR[0] * sizeof TR[0][0], TR[1], NTR[1] * sizeof TR[1][0]);
    }
}

static void t_different_seeds_different_traces(ctest_t *t) {
    uint64_t seed;
    unsigned differ = 0;
    scenario(t, 1, 0);
    for (seed = 2; seed <= 17; seed++) {
        scenario(t, seed, 1);
        if (NTR[0] != NTR[1] || memcmp(TR[0], TR[1], NTR[0] * sizeof TR[0][0]) != 0) differ++;
    }
    CHECK(t, differ >= 14);
}

/* ---- framing canary ---- */
static int good_client(ports_stream_t s, uint8_t *f) {
    size_t got = 0;
    int r;
    ports_stream_err_t e = conn(s, clk() + 1000);
    if (e != E_OK) return (int)e;
    e = wr(s, "r\n");
    if (e != E_OK) {
        (void)cl(s);
        return (int)e;
    }
    r = read_all(s, f, FRAME, &got);
    (void)cl(s);
    return r;
}

static bool bad_client(ports_stream_t s, uint8_t *f) {
    size_t n = 0;
    ports_stream_err_t e;
    bool whole;
    if (conn(s, clk() + 1000) != E_OK) return false;
    if (wr(s, "r\n") != E_OK) {
        (void)cl(s);
        return false;
    }
    e = rd(s, f, FRAME, &n);
    whole = e == E_OK && n == FRAME;
    (void)cl(s);
    return whole;
}

static void t_p4_bad_client_control_passes(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t f[FRAME], want[FRAME];
    CHECK(t, bad_client(s, f));
    frame_bytes(0, want);
    CHECK_EQ_MEM(t, f, FRAME, want, FRAME);
    CHECK_EQ_U64(t, clk(), 1100);
}

static void t_p4_bad_client_fails_cut_faults(ctest_t *t) {
    static const simnet_fault_t faults[] = {
        {SIMNET_FAULT_PARTIAL_FRAME, 4, 30}, {SIMNET_FAULT_PARTIAL_FRAME, 1, 0}, {SIMNET_FAULT_PARTIAL_FRAME, 10, 500},
        {SIMNET_FAULT_STALL_AFTER, 4, 0},    {SIMNET_FAULT_EOF_AFTER, 4, 0},
    };
    size_t i;
    for (i = 0; i < sizeof faults / sizeof faults[0]; i++) {
        ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
        uint8_t f[FRAME];
        arm(t, faults[i].kind, faults[i].after_bytes, faults[i].delay_ms);
        CHECK(t, !bad_client(s, f));
    }
}

static void t_p4_good_client_survives_partial_frame(ctest_t *t) {
    uint32_t k;
    for (k = 0; k <= 10; k++) {
        ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
        uint8_t f[FRAME], want[FRAME];
        arm(t, SIMNET_FAULT_PARTIAL_FRAME, k, 30);
        CHECK_EQ_I64(t, good_client(s, f), 0);
        frame_bytes(0, want);
        CHECK_EQ_MEM(t, f, FRAME, want, FRAME);
        CHECK_EQ_U64(t, clk(), k == 0 ? 1100u : 1130u);
    }
}

static void t_p4_good_client_every_fault_kind(ctest_t *t) {
    typedef struct row_t { uint8_t kind; uint32_t after, delay; int expect; } row_t;
    static const row_t rows[] = {
        {SIMNET_FAULT_REFUSE, 0, 0, (int)E_NET},
        {SIMNET_FAULT_CONNECT_STALL, 0, 0, (int)E_TMO},
        {SIMNET_FAULT_CONNECT_DELAY, 0, 100, 0},
        {SIMNET_FAULT_LATE_REPLY, 0, 40, 0},
        {SIMNET_FAULT_SHORT_WRITE, 0, 0, (int)E_NET},
        {SIMNET_FAULT_SHORT_WRITE, 1, 0, (int)E_NET},
        {SIMNET_FAULT_SHORT_WRITE, 2, 0, 0},
        {SIMNET_FAULT_RESET, 0, 0, (int)E_NET},
        {SIMNET_FAULT_RESET, 4, 0, (int)E_NET},
        {SIMNET_FAULT_RESET, 10, 0, (int)E_NET},
        {SIMNET_FAULT_RESET, 11, 0, 0},
        {SIMNET_FAULT_STALL_AFTER, 0, 0, (int)E_TMO},
        {SIMNET_FAULT_STALL_AFTER, 4, 0, (int)E_TMO},
        {SIMNET_FAULT_STALL_AFTER, 10, 0, (int)E_TMO},
        {SIMNET_FAULT_STALL_AFTER, 11, 0, 0},
        {SIMNET_FAULT_EOF_AFTER, 0, 0, 100},
        {SIMNET_FAULT_EOF_AFTER, 4, 0, 100},
        {SIMNET_FAULT_EOF_AFTER, 10, 0, 100},
        {SIMNET_FAULT_EOF_AFTER, 11, 0, 0},
    };
    size_t i;
    for (i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
        uint8_t f[FRAME], want[FRAME];
        int got;
        memset(f, 0, sizeof f);
        arm(t, rows[i].kind, rows[i].after, rows[i].delay);
        got = good_client(s, f);
        CHECK_EQ_I64(t, got, rows[i].expect);
        if (got == 0) {
            frame_bytes(0, want);
            CHECK_EQ_MEM(t, f, FRAME, want, FRAME);
        }
    }
}

static void t_p4_random_faults(ctest_t *t) {
    uint64_t seed;
    unsigned good_ok = 0, good_err = 0, bad_fail = 0, partial_cases = 0;
    for (seed = 1; seed <= 64; seed++) {
        simnet_fault_t fa = {0, 0, 0}, fb = {0, 0, 0};
        ports_stream_t s = setup(t, M_RESP, 1000, 64, seed);
        uint8_t f[FRAME], want[FRAME];
        int got;
        bool whole;
        CHECK(t, simnet_arm_random(&N, 20, 60, &fa));
        memset(f, 0, sizeof f);
        got = good_client(s, f);
        CHECK(t, got == 0 || got == (int)E_NET || got == (int)E_TMO || got == 100);
        if (got == 0) {
            frame_bytes(0, want);
            CHECK_EQ_MEM(t, f, FRAME, want, FRAME);
            good_ok++;
        } else {
            good_err++;
        }
        s = setup(t, M_RESP, 1000, 64, seed);
        CHECK(t, simnet_arm_random(&N, 20, 60, &fb));
        CHECK_EQ_U64(t, fb.kind, fa.kind);
        CHECK_EQ_U64(t, fb.after_bytes, fa.after_bytes);
        whole = bad_client(s, f);
        if (!whole) bad_fail++;
        if (fa.kind == SIMNET_FAULT_PARTIAL_FRAME && fa.after_bytes >= 1 && fa.after_bytes <= 10) {
            partial_cases++;
            CHECK_EQ_I64(t, got, 0);
            CHECK(t, !whole);
        }
        if (fa.kind == SIMNET_FAULT_LATE_REPLY) CHECK(t, whole && got == 0);
    }
    CHECK(t, good_ok >= 10);
    CHECK(t, good_err >= 10);
    CHECK(t, bad_fail >= 5);
    CHECK(t, partial_cases >= 1);
}

CTEST_SUITE("simnet_seed",
    { "random_matches_rng_prediction", t_random_matches_rng_prediction },
    { "random_zero_ranges_consume_nothing", t_random_zero_ranges_consume_nothing },
    { "random_out_null_and_full_list", t_random_out_null_and_full_list },
    { "random_without_rng", t_random_without_rng },
    { "random_ranges_and_coverage", t_random_ranges_and_coverage },
    { "different_seeds_different_faults", t_different_seeds_different_faults },
    { "same_seed_same_trace", t_same_seed_same_trace },
    { "different_seeds_different_traces", t_different_seeds_different_traces },
    { "p4_bad_client_control_passes", t_p4_bad_client_control_passes },
    { "p4_bad_client_fails_cut_faults", t_p4_bad_client_fails_cut_faults },
    { "p4_good_client_survives_partial_frame", t_p4_good_client_survives_partial_frame },
    { "p4_good_client_every_fault_kind", t_p4_good_client_every_fault_kind },
    { "p4_random_faults", t_p4_random_faults })

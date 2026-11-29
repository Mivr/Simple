/* Tests for simnet.h: construction, the stream port's shape, NULL/uninitialised handling, arming rules and
 * stats. Public header only; peers are scripted in this file. */
#include "lib/sim/simnet/tests/peerkit.h"

static void t_state_size(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 10, 64, 1);
    CHECK(t, sizeof(simnet_t) <= SIMNET_STATE_BYTES);
    CHECK_EQ_U64(t, SIMNET_STATE_BYTES, 320);
    CHECK_EQ_U64(t, SIMNET_MAX_FAULTS, 4);
    CHECK_EQ_U64(t, SIMNET_BUF_DEFAULT, 65536);
    CHECK_EQ_I64(t, cl(s), E_CLS);
}

static void t_init_initial_state(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 10, 64, 0);
    simnet_stats_t st = simnet_stats(&N);
    size_t n = 5;
    uint8_t b[4];
    CHECK_EQ_U64(t, simnet_armed(&N), 0);
    CHECK_EQ_U64(t, st.connect_calls, 0);
    CHECK_EQ_U64(t, st.connects, 0);
    CHECK_EQ_U64(t, st.closes, 0);
    CHECK_EQ_U64(t, st.bytes_to_peer, 0);
    CHECK_EQ_U64(t, st.bytes_to_client, 0);
    CHECK_EQ_U64(t, st.resets, 0);
    CHECK_EQ_I64(t, cl(s), E_CLS);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_CLS);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, NULL, 0), E_OK);
    CHECK_EQ_U64(t, P.accepts, 0);
    CHECK_EQ_U64(t, clk(), 10);
}

static void t_init_accepts_power_of_two_sizes(ctest_t *t) {
    static uint8_t big_a[1u << 17], big_b[1u << 17];
    simnet_cfg_t cfg;
    simnet_t n2;
    uint32_t caps[] = {1, 2, 4, 1024, 1u << 16, 1u << 17};
    size_t i;
    (void)setup(t, M_ECHO, 10, 64, 0);
    for (i = 0; i < sizeof caps / sizeof caps[0]; i++) {
        memset(&cfg, 0, sizeof cfg);
        cfg.clock = &CK;
        cfg.ops = &PEER_OPS;
        cfg.peer = &P;
        cfg.c2p_buf = big_a;
        cfg.c2p_cap = caps[i];
        cfg.p2c_buf = big_b;
        cfg.p2c_cap = caps[i];
        CHECK(t, simnet_init(&n2, &cfg));
    }
}

static void t_init_rejects_invalid(ctest_t *t) {
    simnet_cfg_t good, c;
    static simnet_t n2;
    simnet_peer_ops_t o;
    (void)setup(t, M_ECHO, 10, 64, 0);
    memset(&good, 0, sizeof good);
    good.clock = &CK;
    good.ops = &PEER_OPS;
    good.peer = &P;
    good.c2p_buf = C2P;
    good.c2p_cap = PEERKIT_C2P_CAP;
    good.p2c_buf = P2C;
    good.p2c_cap = 64;
    CHECK(t, simnet_init(&n2, &good));
    CHECK(t, !simnet_init(NULL, &good));
    CHECK(t, !simnet_init(&n2, NULL));
    c = good; c.clock = NULL; CHECK(t, !simnet_init(&n2, &c));
    c = good; c.ops = NULL; CHECK(t, !simnet_init(&n2, &c));
    c = good; c.c2p_buf = NULL; CHECK(t, !simnet_init(&n2, &c));
    c = good; c.p2c_buf = NULL; CHECK(t, !simnet_init(&n2, &c));
    c = good; c.c2p_cap = 0; CHECK(t, !simnet_init(&n2, &c));
    c = good; c.p2c_cap = 0; CHECK(t, !simnet_init(&n2, &c));
    c = good; c.c2p_cap = 48; CHECK(t, !simnet_init(&n2, &c));
    c = good; c.p2c_cap = 3; CHECK(t, !simnet_init(&n2, &c));
    c = good; c.p2c_cap = 100; CHECK(t, !simnet_init(&n2, &c));
    o = PEER_OPS; o.accept = NULL; c = good; c.ops = &o; CHECK(t, !simnet_init(&n2, &c));
    o = PEER_OPS; o.on_bytes = NULL; c = good; c.ops = &o; CHECK(t, !simnet_init(&n2, &c));
    o = PEER_OPS; o.next_due = NULL; c = good; c.ops = &o; CHECK(t, !simnet_init(&n2, &c));
    o = PEER_OPS; o.emit = NULL; c = good; c.ops = &o; CHECK(t, !simnet_init(&n2, &c));
    o = PEER_OPS; o.on_close = NULL; c = good; c.ops = &o; CHECK(t, !simnet_init(&n2, &c));
    CHECK(t, simnet_init(&n2, &good));
}

static void t_failed_init_leaves_zero(ctest_t *t) {
    static simnet_t z;
    simnet_cfg_t cfg;
    ports_stream_t s;
    size_t i, nz = 0, n = 3;
    uint8_t b[2];
    simnet_fault_t f = {SIMNET_FAULT_REFUSE, 0, 0};
    (void)setup(t, M_ECHO, 10, 64, 1);
    CHECK(t, simnet_arm(&N, &f));
    memset(&cfg, 0, sizeof cfg);
    memset(&z, 0xAB, sizeof z);
    CHECK(t, !simnet_init(&z, &cfg));
    for (i = 0; i < sizeof z; i++) nz += ((const uint8_t *)&z)[i] != 0;
    CHECK_EQ_U64(t, nz, 0);
    s = simnet_port(&z);
    CHECK_EQ_I64(t, conn(s, 0), E_ARG);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_ARG);
    CHECK_EQ_I64(t, cl(s), E_ARG);
    CHECK(t, !simnet_arm(&z, &f));
    CHECK_EQ_U64(t, simnet_armed(&z), 0);
    CHECK_EQ_U64(t, n, 3);
}

static void t_port_shape(ctest_t *t) {
    simnet_t other;
    simnet_cfg_t cfg;
    ports_stream_t a = setup(t, M_ECHO, 10, 64, 0), b, nul;
    memset(&cfg, 0, sizeof cfg);
    cfg.clock = &CK;
    cfg.ops = &PEER_OPS;
    cfg.peer = &P;
    cfg.c2p_buf = C2P;
    cfg.c2p_cap = PEERKIT_C2P_CAP;
    cfg.p2c_buf = P2C;
    cfg.p2c_cap = 64;
    CHECK(t, simnet_init(&other, &cfg));
    b = simnet_port(&other);
    nul = simnet_port(NULL);
    CHECK(t, a.ops != NULL);
    CHECK(t, a.ctx == (void *)&N);
    CHECK(t, b.ctx == (void *)&other);
    CHECK(t, a.ops == b.ops);
    CHECK(t, nul.ops != NULL);
    CHECK(t, nul.ctx == NULL);
    CHECK(t, a.ops != NULL && a.ops->connect != NULL && a.ops->write != NULL && a.ops->read != NULL && a.ops->close != NULL);
}

static void t_null_ctx(ctest_t *t) {
    ports_stream_t nul = simnet_port(NULL);
    uint8_t b[2];
    size_t n = 9;
    (void)setup(t, M_ECHO, 10, 64, 0);
    CHECK(t, nul.ops != NULL);
    if (nul.ops == NULL) return;
    CHECK_EQ_I64(t, conn(nul, 0), E_ARG);
    CHECK_EQ_I64(t, rd(nul, b, sizeof b, &n), E_ARG);
    CHECK_EQ_I64(t, nul.ops->write(nul.ctx, "x", 1), E_ARG);
    CHECK_EQ_I64(t, nul.ops->write(nul.ctx, NULL, 0), E_ARG);
    CHECK_EQ_I64(t, cl(nul), E_ARG);
    CHECK_EQ_U64(t, n, 9);
    CHECK_EQ_U64(t, P.accepts, 0);
}

static void t_uninitialised_object(ctest_t *t) {
    static simnet_t z;
    ports_stream_t s = simnet_port(&z);
    simnet_fault_t f = {SIMNET_FAULT_REFUSE, 0, 0}, out = {77, 77, 77};
    simnet_stats_t st;
    uint8_t b[2];
    size_t n = 4;
    (void)setup(t, M_ECHO, 10, 64, 0);
    memset(&z, 0, sizeof z);
    CHECK(t, s.ops != NULL);
    CHECK_EQ_I64(t, conn(s, 0), E_ARG);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_ARG);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, NULL, 0), E_ARG);
    CHECK_EQ_I64(t, cl(s), E_ARG);
    CHECK(t, !simnet_arm(&z, &f));
    CHECK(t, !simnet_arm_random(&z, 5, 5, &out));
    CHECK_EQ_U64(t, out.kind, 77);
    CHECK_EQ_U64(t, simnet_armed(&z), 0);
    st = simnet_stats(&z);
    CHECK_EQ_U64(t, st.connect_calls + st.connects + st.closes + st.bytes_to_peer + st.bytes_to_client + st.resets, 0);
    CHECK_EQ_U64(t, n, 4);
}

static void t_arm_validation(ctest_t *t) {
    simnet_fault_t f = {0, 0, 0};
    uint8_t k;
    (void)setup(t, M_ECHO, 10, 64, 0);
    CHECK(t, !simnet_arm(&N, NULL));
    CHECK(t, !simnet_arm(&N, &f));
    f.kind = SIMNET_FAULT_LAST + 1;
    CHECK(t, !simnet_arm(&N, &f));
    f.kind = 255;
    CHECK(t, !simnet_arm(&N, &f));
    CHECK_EQ_U64(t, simnet_armed(&N), 0);
    CHECK_EQ_U64(t, SIMNET_FAULT_LAST, 9);
    for (k = 1; k <= SIMNET_MAX_FAULTS; k++) {
        f.kind = k;
        CHECK(t, simnet_arm(&N, &f));
        CHECK_EQ_U64(t, simnet_armed(&N), k);
    }
    f.kind = SIMNET_FAULT_RESET;
    CHECK(t, !simnet_arm(&N, &f));
    CHECK_EQ_U64(t, simnet_armed(&N), SIMNET_MAX_FAULTS);
}

static void t_kind_numbers(ctest_t *t) {
    simnet_fault_t f = {0, 1, 2};
    uint8_t k;
    CHECK_EQ_U64(t, SIMNET_FAULT_REFUSE, 1);
    CHECK_EQ_U64(t, SIMNET_FAULT_CONNECT_STALL, 2);
    CHECK_EQ_U64(t, SIMNET_FAULT_CONNECT_DELAY, 3);
    CHECK_EQ_U64(t, SIMNET_FAULT_STALL_AFTER, 4);
    CHECK_EQ_U64(t, SIMNET_FAULT_PARTIAL_FRAME, 5);
    CHECK_EQ_U64(t, SIMNET_FAULT_LATE_REPLY, 6);
    CHECK_EQ_U64(t, SIMNET_FAULT_RESET, 7);
    CHECK_EQ_U64(t, SIMNET_FAULT_SHORT_WRITE, 8);
    CHECK_EQ_U64(t, SIMNET_FAULT_EOF_AFTER, 9);
    for (k = 1; k <= SIMNET_FAULT_LAST; k++) {
        (void)setup(t, M_ECHO, 10, 64, 0);
        f.kind = k;
        CHECK(t, simnet_arm(&N, &f));
        CHECK_EQ_U64(t, simnet_armed(&N), 1);
    }
}

static void t_arm_while_open_applies_next(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 10, 64, 0);
    uint8_t b[4];
    size_t n = 0;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    arm(t, SIMNET_FAULT_REFUSE, 0, 0);
    arm(t, SIMNET_FAULT_RESET, 0, 0);
    CHECK_EQ_U64(t, simnet_armed(&N), 2);
    CHECK_EQ_I64(t, wr(s, "abc"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 3);
    CHECK_EQ_I64(t, cl(s), E_OK);
    CHECK_EQ_U64(t, simnet_armed(&N), 2);
    CHECK_EQ_I64(t, conn(s, 0), E_NET);
    CHECK_EQ_U64(t, simnet_armed(&N), 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
}

static void t_stats_exact(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 10, 64, 0);
    simnet_stats_t st;
    uint8_t b[16];
    size_t n = 0;
    P.refuse = 1;
    CHECK_EQ_I64(t, conn(s, 0), E_NET);
    P.refuse = 0;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, conn(s, 0), E_NET); /* already open */
    CHECK_EQ_I64(t, wr(s, "hello"), E_OK);
    CHECK_EQ_I64(t, wr(s, ""), E_OK);
    CHECK_EQ_I64(t, rd(s, b, 3, &n), E_OK);
    CHECK_EQ_U64(t, n, 3);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_I64(t, cl(s), E_OK);
    CHECK_EQ_I64(t, cl(s), E_CLS);
    CHECK_EQ_I64(t, s.ops->connect(s.ctx, hostn(), 0, 0), E_ARG); /* not counted */
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, cl(s), E_OK);
    st = simnet_stats(&N);
    CHECK_EQ_U64(t, st.connect_calls, 4);
    CHECK_EQ_U64(t, st.connects, 2);
    CHECK_EQ_U64(t, st.closes, 2);
    CHECK_EQ_U64(t, st.bytes_to_peer, 5);
    CHECK_EQ_U64(t, st.bytes_to_client, 5);
    CHECK_EQ_U64(t, st.resets, 0);
}

static void t_peer_may_be_null(ctest_t *t) {
    simnet_cfg_t cfg;
    simnet_t n2;
    (void)setup(t, M_ECHO, 10, 64, 0);
    memset(&cfg, 0, sizeof cfg);
    cfg.clock = &CK;
    cfg.ops = &PEER_OPS;
    cfg.peer = NULL;
    cfg.c2p_buf = C2P;
    cfg.c2p_cap = PEERKIT_C2P_CAP;
    cfg.p2c_buf = P2C;
    cfg.p2c_cap = 64;
    CHECK(t, simnet_init(&n2, &cfg));
}

CTEST_SUITE("simnet_api",
    { "state_size", t_state_size },
    { "init_initial_state", t_init_initial_state },
    { "init_accepts_power_of_two_sizes", t_init_accepts_power_of_two_sizes },
    { "init_rejects_invalid", t_init_rejects_invalid },
    { "failed_init_leaves_zero", t_failed_init_leaves_zero },
    { "port_shape", t_port_shape },
    { "null_ctx", t_null_ctx },
    { "uninitialised_object", t_uninitialised_object },
    { "arm_validation", t_arm_validation },
    { "kind_numbers", t_kind_numbers },
    { "arm_while_open_applies_next", t_arm_while_open_applies_next },
    { "stats_exact", t_stats_exact },
    { "peer_may_be_null", t_peer_may_be_null })

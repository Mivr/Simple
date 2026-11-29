/* Tests for simnet.h: boundary cases found by mutation (limits, NULL objects, which event wins a blocked
 * read, what a cut fault does and does not delay, how much the peer is asked for, p2c room and wrap).
 * Public header only. */
#include "lib/sim/simnet/tests/peerkit.h"

static void t_init_max_cap(ctest_t *t) {
    simnet_cfg_t cfg;
    static simnet_t n2;
    (void)setup(t, M_ECHO, 10, 64, 0);
    memset(&cfg, 0, sizeof cfg);
    cfg.clock = &CK;
    cfg.ops = &PEER_OPS;
    cfg.peer = &P;
    cfg.c2p_buf = C2P;
    cfg.c2p_cap = 1u << 30; /* storage is never touched by init */
    cfg.p2c_buf = P2C;
    cfg.p2c_cap = 1u << 30;
    CHECK(t, simnet_init(&n2, &cfg));
    cfg.c2p_cap = 64;
    CHECK(t, simnet_init(&n2, &cfg));
    cfg.p2c_cap = 1u << 31;
    CHECK(t, !simnet_init(&n2, &cfg));
    cfg.p2c_cap = 1u << 30;
    cfg.c2p_cap = 1u << 31;
    CHECK(t, !simnet_init(&n2, &cfg));
    cfg.c2p_cap = 64;
    cfg.p2c_cap = 1;
    CHECK(t, simnet_init(&n2, &cfg));
}

static void t_null_object_queries(ctest_t *t) {
    simnet_stats_t st;
    simnet_fault_t f = {SIMNET_FAULT_REFUSE, 0, 0}, out = {55, 55, 55};
    (void)setup(t, M_ECHO, 10, 64, 1);
    CHECK_EQ_U64(t, simnet_armed(NULL), 0);
    st = simnet_stats(NULL);
    CHECK_EQ_U64(t, st.connect_calls + st.connects + st.closes + st.bytes_to_peer + st.bytes_to_client + st.resets, 0);
    CHECK(t, !simnet_arm(NULL, &f));
    CHECK(t, !simnet_arm_random(NULL, 3, 3, &out));
    CHECK_EQ_U64(t, out.kind, 55);
    arm(t, SIMNET_FAULT_REFUSE, 0, 0);
    CHECK_EQ_U64(t, simnet_armed(&N), 1);
    CHECK_EQ_U64(t, simnet_armed(NULL), 0);
}

/* chatty peer: chunks of 8 at 600, 700 (connect at 500), then nothing */
static ports_stream_t chatty(ctest_t *t, size_t total) {
    ports_stream_t s = setup(t, M_CHAT, 500, 64, 0);
    P.total = total;
    return s;
}

static void t_late_release_before_peer_event(ctest_t *t) {
    ports_stream_t s = chatty(t, 2);
    uint8_t b[64];
    size_t n = 0;
    arm(t, SIMNET_FAULT_LATE_REPLY, 0, 30);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 8);
    CHECK_EQ_U64(t, clk(), 630);
    CHECK_EQ_U64(t, P.last_emit_now, 600);
}

static void t_late_release_after_peer_event(ctest_t *t) {
    ports_stream_t s = chatty(t, 2);
    uint8_t b[64];
    size_t n = 0, i;
    arm(t, SIMNET_FAULT_LATE_REPLY, 0, 500);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 16);
    for (i = 0; i < n; i++) CHECK_EQ_U64(t, b[i], i);
    CHECK_EQ_U64(t, clk(), 1100);
    CHECK_EQ_U64(t, P.last_emit_now, 700);
}

static void t_partial_release_before_peer_event(ctest_t *t) {
    ports_stream_t s = chatty(t, 2);
    uint8_t b[64];
    size_t n = 0, i;
    arm(t, SIMNET_FAULT_PARTIAL_FRAME, 4, 30);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, rd(s, b, 4, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_U64(t, clk(), 600);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    for (i = 0; i < n; i++) CHECK_EQ_U64(t, b[i], 4 + i);
    CHECK_EQ_U64(t, clk(), 630);
}

static void t_partial_release_after_peer_event(ctest_t *t) {
    ports_stream_t s = chatty(t, 2);
    uint8_t b[64];
    size_t n = 0, i;
    arm(t, SIMNET_FAULT_PARTIAL_FRAME, 4, 500);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, rd(s, b, 4, &n), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 12);
    for (i = 0; i < n; i++) CHECK_EQ_U64(t, b[i], 4 + i);
    CHECK_EQ_U64(t, clk(), 1100);
    CHECK_EQ_U64(t, P.last_emit_now, 700);
}

static void t_stall_peer_done_does_not_wake(ctest_t *t) {
    ports_stream_t s = chatty(t, 5);
    uint8_t b[64];
    size_t n = 0;
    arm(t, SIMNET_FAULT_STALL_AFTER, 8, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 8);
    CHECK_EQ_U64(t, clk(), 600);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET); /* next_due is 700, but the peer no longer counts */
    CHECK_EQ_U64(t, clk(), 600);
    CHECK_EQ_U64(t, P.emitted_total, 8);
}

static void t_stall_peer_done_deadline(ctest_t *t) {
    ports_stream_t s = chatty(t, 5);
    uint8_t b[64];
    size_t n = 0;
    arm(t, SIMNET_FAULT_STALL_AFTER, 8, 0);
    CHECK_EQ_I64(t, conn(s, 1000), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 1000);
    CHECK_EQ_U64(t, P.last_emit_now, 600);
    CHECK_EQ_U64(t, P.emitted_total, 8);
}

static void t_stall_with_late_hold(ctest_t *t) {
    ports_stream_t s = chatty(t, 5);
    uint8_t b[64];
    size_t n = 0;
    arm(t, SIMNET_FAULT_STALL_AFTER, 8, 0);
    arm(t, SIMNET_FAULT_LATE_REPLY, 0, 50);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 8);
    CHECK_EQ_U64(t, clk(), 650);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET);
    CHECK_EQ_U64(t, clk(), 650);
}

static void t_eof_with_late_hold(ctest_t *t) {
    ports_stream_t s = chatty(t, 5);
    uint8_t b[64];
    size_t n = 0;
    arm(t, SIMNET_FAULT_EOF_AFTER, 8, 0);
    arm(t, SIMNET_FAULT_LATE_REPLY, 0, 50);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 8);
    CHECK_EQ_U64(t, clk(), 650);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, clk(), 650);
}

static void t_other_cuts_ignore_delay(ctest_t *t) {
    static const uint8_t kinds[] = {SIMNET_FAULT_EOF_AFTER, SIMNET_FAULT_RESET, SIMNET_FAULT_STALL_AFTER};
    size_t i;
    for (i = 0; i < sizeof kinds; i++) {
        ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
        uint8_t b[16];
        size_t n = 7;
        arm(t, kinds[i], 4, 99);
        CHECK_EQ_I64(t, conn(s, 0), E_OK);
        CHECK_EQ_I64(t, wr(s, "abcdefgh"), E_OK);
        CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
        CHECK_EQ_U64(t, n, 4); /* exactly k bytes */
        CHECK_EQ_U64(t, clk(), 1000);
        n = 7;
        if (kinds[i] == SIMNET_FAULT_EOF_AFTER) {
            CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
            CHECK_EQ_U64(t, n, 0);
        } else {
            CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET);
            CHECK_EQ_U64(t, n, 7);
        }
        CHECK_EQ_U64(t, clk(), 1000);
    }
}

static void t_partial_blocks_below_k(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t f[FRAME];
    size_t n = 0;
    P.delay = 100;
    arm(t, SIMNET_FAULT_PARTIAL_FRAME, 4, 50);
    CHECK_EQ_I64(t, conn(s, 1120), E_OK);
    CHECK_EQ_I64(t, wr(s, "r\n"), E_OK);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_OK); /* blocked at rx < k: woken by the reply at 1100 */
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_U64(t, clk(), 1100);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_TMO); /* window until 1150 */
    CHECK_EQ_U64(t, clk(), 1120);
}

static void t_partial_below_k_deadline_first(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t f[FRAME];
    size_t n = 0;
    P.delay = 100;
    arm(t, SIMNET_FAULT_PARTIAL_FRAME, 4, 50);
    CHECK_EQ_I64(t, conn(s, 1080), E_OK);
    CHECK_EQ_I64(t, wr(s, "r\n"), E_OK);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 1080);
    CHECK_EQ_U64(t, P.emit_calls, 0);
}

static void t_emit_only_when_due(ctest_t *t) {
    ports_stream_t s = setup(t, M_RAW, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    P.raw_due = 1100;
    P.raw_n = 4;
    CHECK_EQ_I64(t, conn(s, 1050), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 1050);
    CHECK_EQ_U64(t, P.emit_calls, 0);
    simclock_advance(&CK, 50);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_U64(t, P.early_emits, 0);
    CHECK_EQ_U64(t, clk(), 1100);
}

static void t_next_due_one(ctest_t *t) {
    ports_stream_t s = setup(t, M_RAW, 1, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    P.raw_due = 1; /* the earliest possible time: due at once */
    P.raw_n = 4;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_U64(t, clk(), 1);
    CHECK_EQ_U64(t, P.early_emits, 0);
    CHECK_EQ_I64(t, cl(s), E_OK);
    P.raw_due = 2;
    P.raw_n = 4;
    CHECK_EQ_I64(t, conn(s, 3), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_U64(t, clk(), 2);
    CHECK_EQ_U64(t, P.early_emits, 0);
}

static void t_next_due_one_in_future(ctest_t *t) {
    ports_stream_t s = setup(t, M_RAW, 1, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    P.raw_due = 2;
    P.raw_n = 4;
    CHECK_EQ_I64(t, conn(s, 2), E_OK); /* deadline 2 == the event: times out, no emit */
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 2);
    CHECK_EQ_U64(t, P.early_emits, 0);
}

static void t_p2c_room_one(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 1, 0);
    uint8_t b[8];
    size_t n = 0, i;
    CHECK_EQ_I64(t, conn(s, 1100), E_OK);
    CHECK_EQ_I64(t, wr(s, "abc"), E_OK);
    for (i = 0; i < 3; i++) {
        CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
        CHECK_EQ_U64(t, n, 1);
        CHECK_EQ_U64(t, b[0], 'a' + i);
        CHECK_EQ_U64(t, P.last_emit_cap, 1);
    }
    CHECK_EQ_U64(t, P.max_emit_cap, 1);
    CHECK_EQ_U64(t, clk(), 1000);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
}

static void t_peer_emits_one_byte_per_call(ctest_t *t) {
    ports_stream_t s = setup(t, M_RAW, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 0, i;
    P.raw_due = 1;
    P.raw_n = 5;
    P.raw_step = 1;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 5);
    for (i = 0; i < 5; i++) CHECK_EQ_U64(t, b[i], i);
    CHECK_EQ_U64(t, P.emit_calls, 5);
}

static void t_peer_one_byte_room_one(ctest_t *t) {
    ports_stream_t s = setup(t, M_RAW, 1000, 1, 0);
    uint8_t b[16];
    size_t n = 0, i;
    P.raw_due = 1;
    P.raw_n = 3;
    P.raw_step = 1;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    for (i = 0; i < 3; i++) {
        CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
        CHECK_EQ_U64(t, n, 1);
        CHECK_EQ_U64(t, b[0], i);
    }
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET);
    CHECK_EQ_U64(t, P.emit_calls, 3);
}

static void t_cuts_ask_for_at_most_k(ctest_t *t) {
    static const uint8_t kinds[] = {SIMNET_FAULT_STALL_AFTER, SIMNET_FAULT_EOF_AFTER};
    static const uint32_t ks[] = {0, 1, 3};
    size_t i, j;
    for (i = 0; i < sizeof kinds; i++) {
        for (j = 0; j < sizeof ks / sizeof ks[0]; j++) {
            ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
            uint8_t b[16];
            size_t n = 0;
            arm(t, kinds[i], ks[j], 0);
            CHECK_EQ_I64(t, conn(s, 1100), E_OK);
            CHECK_EQ_I64(t, wr(s, "0123456789"), E_OK);
            if (ks[j] > 0) {
                CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
                CHECK_EQ_U64(t, n, ks[j]);
            }
            (void)rd(s, b, sizeof b, &n);
            (void)rd(s, b, sizeof b, &n);
            CHECK_EQ_U64(t, P.emitted_total, ks[j]);
            CHECK_EQ_U64(t, P.zero_cap_calls, 0); /* emit's cap is always >= 1 */
            CHECK(t, P.max_emit_cap <= (ks[j] == 0 ? 0u : ks[j]) || P.emit_calls == 0);
        }
    }
}

static void t_partial_does_not_limit_peer(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    arm(t, SIMNET_FAULT_PARTIAL_FRAME, 4, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "0123456789"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 6);
    CHECK_EQ_U64(t, P.emitted_total, 10);
}

static void t_ring_wrap_40_40(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t in[40], b[128];
    size_t n = 0, i, round;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    for (round = 0; round < 3; round++) {
        for (i = 0; i < sizeof in; i++) in[i] = (uint8_t)(round * 50 + i);
        CHECK_EQ_I64(t, s.ops->write(s.ctx, in, sizeof in), E_OK);
        CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
        CHECK_EQ_U64(t, n, 40);
        CHECK_EQ_MEM(t, b, 40, in, 40);
        CHECK(t, P.last_emit_cap <= 64 && P.last_emit_cap >= 40);
    }
}

static void t_ring_wrap_partial_room(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t in[60], all[128], b[128];
    size_t n = 0, i;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    for (i = 0; i < 60; i++) all[i] = in[i] = (uint8_t)i;
    CHECK_EQ_I64(t, s.ops->write(s.ctx, in, sizeof in), E_OK);
    CHECK_EQ_I64(t, rd(s, b, 50, &n), E_OK);
    CHECK_EQ_U64(t, n, 50);
    CHECK_EQ_MEM(t, b, 50, all, 50);
    for (i = 0; i < 60; i++) all[60 + i] = in[i] = (uint8_t)(100 + i);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, in, sizeof in), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 64); /* 10 left over + 54 that fit */
    CHECK_EQ_MEM(t, b, 64, all + 50, 64);
    CHECK(t, P.last_emit_cap <= 54);
    CHECK_EQ_U64(t, P.emitted_total, 114);
    CHECK_EQ_U64(t, P.zero_cap_calls, 0);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 6);
    CHECK_EQ_MEM(t, b, 6, all + 114, 6);
    CHECK_EQ_U64(t, clk(), 1000);
}

static void t_cut_asks_stay_within_k_across_pulls(ctest_t *t) {
    static const uint8_t kinds[] = {SIMNET_FAULT_STALL_AFTER, SIMNET_FAULT_EOF_AFTER};
    static const uint32_t rooms[] = {64, 8, 16}; /* room 8 and 16 lie between k - produced and k + produced */
    size_t i, r;
    for (i = 0; i < sizeof kinds; i++) for (r = 0; r < sizeof rooms / sizeof rooms[0]; r++) {
        ports_stream_t s = setup(t, M_CHAT, 500, rooms[r], 0);
        uint8_t b[64];
        size_t n = 0, total = 0;
        P.chunk = 4; /* chunks of 4 at 600, 700, ...; the peer holds 20 bytes */
        P.total = 5;
        P.ask_limit = 6; /* k */
        arm(t, kinds[i], 6, 0);
        CHECK_EQ_I64(t, conn(s, 0), E_OK);
        CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK); /* first pull: 4 of the 6 */
        CHECK_EQ_U64(t, n, 4);
        total += n;
        CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK); /* second pull: at most 2 more */
        CHECK_EQ_U64(t, n, 2);
        CHECK_EQ_U64(t, clk(), 700);
        total += n;
        CHECK_EQ_U64(t, total, 6);
        CHECK(t, P.emitted_total <= 6);
        CHECK_EQ_U64(t, P.over_ask, 0); /* every emit cap was <= k - bytes produced so far */
        CHECK_EQ_U64(t, P.zero_cap_calls, 0);
    }
}

CTEST_SUITE("simnet_edge",
    { "init_max_cap", t_init_max_cap },
    { "null_object_queries", t_null_object_queries },
    { "late_release_before_peer_event", t_late_release_before_peer_event },
    { "late_release_after_peer_event", t_late_release_after_peer_event },
    { "partial_release_before_peer_event", t_partial_release_before_peer_event },
    { "partial_release_after_peer_event", t_partial_release_after_peer_event },
    { "stall_peer_done_does_not_wake", t_stall_peer_done_does_not_wake },
    { "stall_peer_done_deadline", t_stall_peer_done_deadline },
    { "stall_with_late_hold", t_stall_with_late_hold },
    { "eof_with_late_hold", t_eof_with_late_hold },
    { "other_cuts_ignore_delay", t_other_cuts_ignore_delay },
    { "partial_blocks_below_k", t_partial_blocks_below_k },
    { "partial_below_k_deadline_first", t_partial_below_k_deadline_first },
    { "emit_only_when_due", t_emit_only_when_due },
    { "next_due_one", t_next_due_one },
    { "next_due_one_in_future", t_next_due_one_in_future },
    { "p2c_room_one", t_p2c_room_one },
    { "peer_emits_one_byte_per_call", t_peer_emits_one_byte_per_call },
    { "peer_one_byte_room_one", t_peer_one_byte_room_one },
    { "cuts_ask_for_at_most_k", t_cuts_ask_for_at_most_k },
    { "cut_asks_stay_within_k_across_pulls", t_cut_asks_stay_within_k_across_pulls },
    { "partial_does_not_limit_peer", t_partial_does_not_limit_peer },
    { "ring_wrap_40_40", t_ring_wrap_40_40 },
    { "ring_wrap_partial_room", t_ring_wrap_partial_room })

/* Tests for simnet.h: the ports_stream_t contract clause by clause (connect, write, read, close), with scripted
 * peers and no faults armed. Public header only. */
#include "lib/sim/simnet/tests/peerkit.h"

static void t_connect_args(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    core_str_t empty_nonnull = {"x", 0};
    core_str_t null_len = {NULL, 4};
    CHECK_EQ_I64(t, s.ops->connect(s.ctx, empty_nonnull, 4196, 0), E_ARG);
    CHECK_EQ_I64(t, s.ops->connect(s.ctx, null_len, 4196, 0), E_ARG);
    CHECK_EQ_I64(t, s.ops->connect(s.ctx, hostn(), 0, 0), E_ARG);
    CHECK_EQ_U64(t, P.accepts, 0);
    CHECK_EQ_U64(t, simnet_stats(&N).connect_calls, 0);
    CHECK_EQ_I64(t, cl(s), E_CLS);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
}

static void t_connect_passes_host_port(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    core_str_t h = {"peer.local-extra", 10};
    CHECK_EQ_I64(t, s.ops->connect(s.ctx, h, 4196, 0), E_OK);
    CHECK_EQ_U64(t, P.accepts, 1);
    CHECK_EQ_U64(t, P.port, 4196);
    CHECK_EQ_U64(t, P.hostlen, 10);
    CHECK_EQ_MEM(t, P.host, P.hostlen, "peer.local", 10);
    CHECK_EQ_U64(t, P.accept_now, 100);
    CHECK_EQ_U64(t, clk(), 100);
}

static void t_connect_deadline_future_or_none(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    CHECK_EQ_I64(t, conn(s, 101), E_OK);
    CHECK_EQ_U64(t, clk(), 100);
    CHECK_EQ_I64(t, cl(s), E_OK);
    CHECK_EQ_I64(t, conn(s, PORTS_NO_DEADLINE), E_OK);
    CHECK_EQ_U64(t, clk(), 100);
}

static void t_connect_deadline_passed(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    arm(t, SIMNET_FAULT_REFUSE, 0, 0);
    CHECK_EQ_I64(t, conn(s, 100), E_TMO);
    CHECK_EQ_I64(t, conn(s, 99), E_TMO);
    CHECK_EQ_I64(t, conn(s, 1), E_TMO);
    CHECK_EQ_U64(t, clk(), 100);
    CHECK_EQ_U64(t, P.accepts, 0);
    CHECK_EQ_U64(t, simnet_armed(&N), 1);
    CHECK_EQ_I64(t, cl(s), E_CLS);
    CHECK_EQ_U64(t, simnet_stats(&N).connect_calls, 3);
    CHECK_EQ_U64(t, simnet_stats(&N).connects, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_NET); /* the kept fault applies now */
    CHECK_EQ_U64(t, simnet_armed(&N), 0);
}

static void t_connect_while_open(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    uint8_t b[4];
    size_t n = 0;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    arm(t, SIMNET_FAULT_REFUSE, 0, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_NET);
    CHECK_EQ_U64(t, P.accepts, 1);
    CHECK_EQ_U64(t, simnet_armed(&N), 1);
    CHECK_EQ_I64(t, wr(s, "ok"), E_OK); /* still open and usable */
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, P.closes, 0);
    CHECK_EQ_I64(t, cl(s), E_OK);
    CHECK_EQ_U64(t, simnet_stats(&N).connects, 1);
    CHECK_EQ_U64(t, simnet_stats(&N).connect_calls, 2);
}

static void t_connect_refused_by_peer(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    uint8_t b[4];
    size_t n = 5;
    P.refuse = 1;
    CHECK_EQ_I64(t, conn(s, 0), E_NET);
    CHECK_EQ_U64(t, P.accepts, 1);
    CHECK_EQ_U64(t, clk(), 100);
    CHECK_EQ_I64(t, wr(s, "a"), E_CLS);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_CLS);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_I64(t, cl(s), E_CLS);
    CHECK_EQ_U64(t, P.closes, 0);
    P.refuse = 0;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, cl(s), E_OK);
    CHECK_EQ_U64(t, P.closes, 1);
}

static void t_not_open_calls(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    uint8_t b[4];
    size_t n = 41;
    CHECK_EQ_I64(t, wr(s, "abc"), E_CLS);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_CLS);
    CHECK_EQ_U64(t, n, 41);
    CHECK_EQ_I64(t, cl(s), E_CLS);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, NULL, 0), E_OK);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, "x", 0), E_OK);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, NULL, 3), E_ARG);
    CHECK_EQ_I64(t, rd(s, NULL, 4, &n), E_ARG);
    CHECK_EQ_I64(t, rd(s, b, 0, &n), E_ARG);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, NULL), E_ARG);
    CHECK_EQ_U64(t, n, 41);
    CHECK_EQ_U64(t, P.accepts, 0);
    CHECK_EQ_U64(t, P.gotlen, 0);
}

static void t_read_arg_errors_when_open(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    uint8_t b[4];
    size_t n = 41;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "abcd"), E_OK);
    CHECK_EQ_I64(t, rd(s, NULL, 4, &n), E_ARG);
    CHECK_EQ_I64(t, rd(s, b, 0, &n), E_ARG);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, NULL), E_ARG);
    CHECK_EQ_U64(t, n, 41);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, NULL, 2), E_ARG);
    CHECK_EQ_U64(t, P.gotlen, 4);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK); /* the data survived the failed calls */
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_MEM(t, b, 4, "abcd", 4);
}

static void t_write_len0(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, NULL, 0), E_OK);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, "x", 0), E_OK);
    CHECK_EQ_U64(t, P.got_calls, 0);
    CHECK_EQ_U64(t, P.gotlen, 0);
    CHECK_EQ_U64(t, simnet_stats(&N).bytes_to_peer, 0);
    CHECK_EQ_U64(t, clk(), 100);
}

static void t_write_delivers_in_order(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "abc"), E_OK);
    CHECK_EQ_U64(t, P.got_now, 100);
    simclock_advance(&CK, 7);
    CHECK_EQ_I64(t, wr(s, "defg"), E_OK);
    CHECK_EQ_U64(t, P.got_now, 107);
    CHECK_EQ_U64(t, P.gotlen, 7);
    CHECK_EQ_MEM(t, P.got, P.gotlen, "abcdefg", 7);
    CHECK_EQ_U64(t, simnet_stats(&N).bytes_to_peer, 7);
    CHECK_EQ_U64(t, clk(), 107);
    CHECK(t, P.min_chunk >= 1);
}

static void t_write_larger_than_c2p(ctest_t *t) {
    static uint8_t data[300];
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    size_t i;
    for (i = 0; i < sizeof data; i++) data[i] = (uint8_t)(i * 7u + 1u);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, data, sizeof data), E_OK);
    CHECK_EQ_U64(t, P.gotlen, sizeof data);
    CHECK_EQ_MEM(t, P.got, P.gotlen, data, sizeof data);
    CHECK(t, P.min_chunk >= 1);
    CHECK_EQ_U64(t, P.got_now, 100);
    CHECK_EQ_U64(t, clk(), 100);
    CHECK_EQ_U64(t, simnet_stats(&N).bytes_to_peer, sizeof data);
}

static void t_write_ignores_deadline(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    CHECK_EQ_I64(t, conn(s, 105), E_OK);
    simclock_advance(&CK, 50);
    CHECK_EQ_I64(t, wr(s, "late"), E_OK);
    CHECK_EQ_U64(t, P.gotlen, 4);
    CHECK_EQ_U64(t, clk(), 150);
}

static void t_read_order_and_cap(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "0123456789"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, 4, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_MEM(t, b, 4, "0123", 4);
    CHECK_EQ_I64(t, rd(s, b, 4, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_MEM(t, b, 4, "4567", 4);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_MEM(t, b, 2, "89", 2);
    CHECK_EQ_U64(t, clk(), 100);
    CHECK_EQ_U64(t, simnet_stats(&N).bytes_to_client, 10);
}

static void t_read_writes_only_n_bytes(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    uint8_t b[12];
    size_t n = 0, i, bad = 0;
    memset(b, 0xEE, sizeof b);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "xyz"), E_OK);
    CHECK_EQ_I64(t, rd(s, b + 2, 8, &n), E_OK);
    CHECK_EQ_U64(t, n, 3);
    for (i = 0; i < sizeof b; i++) if (i < 2 || i >= 5) bad += b[i] != 0xEE;
    CHECK_EQ_U64(t, bad, 0);
    CHECK_EQ_MEM(t, b + 2, 3, "xyz", 3);
}

static void t_close_ok_then_not_open(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    uint8_t b[4];
    size_t n = 1;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, cl(s), E_OK);
    CHECK_EQ_U64(t, P.closes, 1);
    CHECK_EQ_I64(t, cl(s), E_CLS);
    CHECK_EQ_U64(t, P.closes, 1);
    CHECK_EQ_I64(t, wr(s, "a"), E_CLS);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_CLS);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, NULL, 0), E_OK);
    CHECK_EQ_U64(t, simnet_stats(&N).closes, 1);
    CHECK_EQ_U64(t, clk(), 100);
}

static void t_close_discards_buffers(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    uint8_t b[8];
    size_t n = 0;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "stale!"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, 1, &n), E_OK); /* five bytes stay buffered */
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_I64(t, cl(s), E_OK);
    CHECK_EQ_I64(t, conn(s, 150), E_OK);
    n = 99;
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, n, 99);
    CHECK_EQ_U64(t, clk(), 150);
}

static void t_reconnect_is_fresh(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    uint8_t b[8];
    size_t n = 0;
    int round;
    for (round = 0; round < 3; round++) {
        CHECK_EQ_I64(t, conn(s, 0), E_OK);
        CHECK_EQ_I64(t, wr(s, "ping"), E_OK);
        CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
        CHECK_EQ_U64(t, n, 4);
        CHECK_EQ_MEM(t, b, 4, "ping", 4);
        CHECK_EQ_I64(t, cl(s), E_OK);
    }
    CHECK_EQ_U64(t, P.accepts, 3);
    CHECK_EQ_U64(t, P.closes, 3);
}

static void t_deadline_is_per_connection(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 100, 64, 0);
    uint8_t b[8];
    size_t n = 0;
    CHECK_EQ_I64(t, conn(s, 120), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 120);
    CHECK_EQ_I64(t, cl(s), E_OK);
    CHECK_EQ_I64(t, conn(s, 200), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 200);
}

CTEST_SUITE("simnet_stream",
    { "connect_args", t_connect_args },
    { "connect_passes_host_port", t_connect_passes_host_port },
    { "connect_deadline_future_or_none", t_connect_deadline_future_or_none },
    { "connect_deadline_passed", t_connect_deadline_passed },
    { "connect_while_open", t_connect_while_open },
    { "connect_refused_by_peer", t_connect_refused_by_peer },
    { "not_open_calls", t_not_open_calls },
    { "read_arg_errors_when_open", t_read_arg_errors_when_open },
    { "write_len0", t_write_len0 },
    { "write_delivers_in_order", t_write_delivers_in_order },
    { "write_larger_than_c2p", t_write_larger_than_c2p },
    { "write_ignores_deadline", t_write_ignores_deadline },
    { "read_order_and_cap", t_read_order_and_cap },
    { "read_writes_only_n_bytes", t_read_writes_only_n_bytes },
    { "close_ok_then_not_open", t_close_ok_then_not_open },
    { "close_discards_buffers", t_close_discards_buffers },
    { "reconnect_is_fresh", t_reconnect_is_fresh },
    { "deadline_is_per_connection", t_deadline_is_per_connection })

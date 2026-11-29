/* Tests for simnet.h (connect-phase faults, reset, short write, class rules): each fault kind against a scripted client, with exact bytes, statuses, clock readings and
 * stats. Public header only. */
#include "lib/sim/simnet/tests/peerkit.h"

static void t_refuse(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    arm(t, SIMNET_FAULT_REFUSE, 0, 0);
    CHECK_EQ_I64(t, conn(s, 5000), E_NET);
    CHECK_EQ_U64(t, clk(), 1000);
    CHECK_EQ_U64(t, P.accepts, 0);
    CHECK_EQ_U64(t, simnet_armed(&N), 0);
    CHECK_EQ_I64(t, cl(s), E_CLS);
    CHECK_EQ_I64(t, wr(s, "x"), E_CLS);
    CHECK_EQ_I64(t, conn(s, 5000), E_OK); /* one-shot */
    CHECK_EQ_U64(t, simnet_stats(&N).connect_calls, 2);
    CHECK_EQ_U64(t, simnet_stats(&N).connects, 1);
    CHECK_EQ_U64(t, simnet_stats(&N).resets, 0);
}

static void t_refuse_consumes_whole_list(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[8];
    size_t n = 0;
    arm(t, SIMNET_FAULT_RESET, 0, 0);
    arm(t, SIMNET_FAULT_REFUSE, 0, 0);
    arm(t, SIMNET_FAULT_SHORT_WRITE, 0, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_NET);
    CHECK_EQ_U64(t, simnet_armed(&N), 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "ok"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
}

static void t_connect_stall(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    arm(t, SIMNET_FAULT_CONNECT_STALL, 0, 0);
    CHECK_EQ_I64(t, conn(s, 5000), E_TMO);
    CHECK_EQ_U64(t, clk(), 5000);
    CHECK_EQ_U64(t, P.accepts, 0);
    CHECK_EQ_U64(t, simnet_armed(&N), 0);
    CHECK_EQ_I64(t, cl(s), E_CLS);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_U64(t, clk(), 5000);
}

static void t_connect_stall_without_deadline(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    arm(t, SIMNET_FAULT_CONNECT_STALL, 0, 0);
    CHECK_EQ_I64(t, conn(s, PORTS_NO_DEADLINE), E_NET);
    CHECK_EQ_U64(t, clk(), 1000);
    CHECK_EQ_U64(t, P.accepts, 0);
    CHECK_EQ_I64(t, cl(s), E_CLS);
}

static void t_connect_phase_precedence(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    arm(t, SIMNET_FAULT_CONNECT_DELAY, 0, 50);
    arm(t, SIMNET_FAULT_CONNECT_STALL, 0, 0);
    CHECK_EQ_I64(t, conn(s, 3000), E_TMO); /* stall beats delay */
    CHECK_EQ_U64(t, clk(), 3000);
    arm(t, SIMNET_FAULT_CONNECT_STALL, 0, 0);
    arm(t, SIMNET_FAULT_REFUSE, 0, 0);
    CHECK_EQ_I64(t, conn(s, 9000), E_NET); /* refuse beats stall */
    CHECK_EQ_U64(t, clk(), 3000);
    arm(t, SIMNET_FAULT_CONNECT_DELAY, 0, 50);
    arm(t, SIMNET_FAULT_REFUSE, 0, 0);
    CHECK_EQ_I64(t, conn(s, 9000), E_NET); /* refuse beats delay: no time passes */
    CHECK_EQ_U64(t, clk(), 3000);
    CHECK_EQ_U64(t, P.accepts, 0);
}

static void t_connect_delay(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    arm(t, SIMNET_FAULT_CONNECT_DELAY, 0, 300);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_U64(t, clk(), 1300);
    CHECK_EQ_U64(t, P.accept_now, 1300);
    CHECK_EQ_I64(t, cl(s), E_OK);
    arm(t, SIMNET_FAULT_CONNECT_DELAY, 0, 300);
    CHECK_EQ_I64(t, conn(s, 1601), E_OK); /* arrives at 1600 < 1601 */
    CHECK_EQ_U64(t, clk(), 1600);
    CHECK_EQ_I64(t, cl(s), E_OK);
    arm(t, SIMNET_FAULT_CONNECT_DELAY, 0, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_U64(t, clk(), 1600);
}

static void t_connect_delay_reaches_deadline(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    arm(t, SIMNET_FAULT_CONNECT_DELAY, 0, 300);
    CHECK_EQ_I64(t, conn(s, 1300), E_TMO); /* arrival == deadline counts as passed */
    CHECK_EQ_U64(t, clk(), 1300);
    CHECK_EQ_U64(t, P.accepts, 0);
    CHECK_EQ_I64(t, cl(s), E_CLS);
    arm(t, SIMNET_FAULT_CONNECT_DELAY, 0, 300);
    CHECK_EQ_I64(t, conn(s, 1450), E_TMO);
    CHECK_EQ_U64(t, clk(), 1450);
    CHECK_EQ_U64(t, P.accepts, 0);
}

static void t_connect_delay_then_peer_refuses(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    P.refuse = 1;
    arm(t, SIMNET_FAULT_CONNECT_DELAY, 0, 300);
    CHECK_EQ_I64(t, conn(s, 0), E_NET);
    CHECK_EQ_U64(t, clk(), 1300);
    CHECK_EQ_U64(t, P.accepts, 1);
    CHECK_EQ_U64(t, P.accept_now, 1300);
}

static void t_reset(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 0, before;
    arm(t, SIMNET_FAULT_RESET, 4, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "0123456789"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_U64(t, simnet_stats(&N).resets, 0);
    n = 55;
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET);
    CHECK_EQ_U64(t, n, 55);
    CHECK_EQ_U64(t, simnet_stats(&N).resets, 1);
    before = P.gotlen;
    CHECK_EQ_I64(t, wr(s, "zzz"), E_NET);
    CHECK_EQ_U64(t, P.gotlen, before);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, NULL, 0), E_OK);
    CHECK_EQ_U64(t, simnet_stats(&N).resets, 1);
    CHECK_EQ_U64(t, clk(), 1000);
    CHECK_EQ_I64(t, cl(s), E_OK);
    CHECK_EQ_U64(t, P.closes, 1);
    CHECK_EQ_I64(t, conn(s, 0), E_OK); /* the fault is gone */
    CHECK_EQ_I64(t, wr(s, "fine"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
}

static void t_reset_small_reads(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    arm(t, SIMNET_FAULT_RESET, 4, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "0123456789"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, 3, &n), E_OK);
    CHECK_EQ_U64(t, n, 3);
    CHECK_EQ_I64(t, rd(s, b, 3, &n), E_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_I64(t, rd(s, b, 3, &n), E_NET);
}

static void t_reset_at_zero_on_read(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    arm(t, SIMNET_FAULT_RESET, 0, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET);
    CHECK_EQ_U64(t, clk(), 1000);
    CHECK_EQ_I64(t, wr(s, "a"), E_NET);
    CHECK_EQ_U64(t, P.gotlen, 0);
    CHECK_EQ_U64(t, simnet_stats(&N).resets, 1);
    CHECK_EQ_I64(t, cl(s), E_OK);
}

static void t_reset_at_zero_on_write(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    arm(t, SIMNET_FAULT_RESET, 0, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, NULL, 0), E_OK); /* len 0 is a no-op, not a trigger */
    CHECK_EQ_I64(t, wr(s, "abc"), E_NET);
    CHECK_EQ_U64(t, P.gotlen, 0);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET);
    CHECK_EQ_U64(t, simnet_stats(&N).resets, 1);
    CHECK_EQ_I64(t, cl(s), E_OK);
}

static void t_short_write(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    arm(t, SIMNET_FAULT_SHORT_WRITE, 5, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "abc"), E_OK);
    CHECK_EQ_I64(t, wr(s, "defg"), E_NET);
    CHECK_EQ_U64(t, P.gotlen, 5);
    CHECK_EQ_MEM(t, P.got, 5, "abcde", 5);
    CHECK_EQ_U64(t, simnet_stats(&N).bytes_to_peer, 5);
    CHECK_EQ_U64(t, simnet_stats(&N).resets, 1);
    CHECK_EQ_I64(t, wr(s, "h"), E_NET);
    CHECK_EQ_U64(t, P.gotlen, 5);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, NULL, 0), E_OK);
    CHECK_EQ_U64(t, simnet_stats(&N).resets, 1);
    CHECK_EQ_I64(t, cl(s), E_OK);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "unbroken"), E_OK);
}

static void t_short_write_exact_and_zero(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    arm(t, SIMNET_FAULT_SHORT_WRITE, 5, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "abcde"), E_OK); /* reaches k exactly */
    CHECK_EQ_I64(t, wr(s, "f"), E_NET);
    CHECK_EQ_U64(t, P.gotlen, 5);
    CHECK_EQ_I64(t, cl(s), E_OK);
    arm(t, SIMNET_FAULT_SHORT_WRITE, 0, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, NULL, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "x"), E_NET);
    CHECK_EQ_U64(t, P.gotlen, 5);
    CHECK_EQ_U64(t, simnet_stats(&N).resets, 2);
}

static void t_short_write_spans_c2p(ctest_t *t) {
    static uint8_t data[300];
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    size_t i;
    for (i = 0; i < sizeof data; i++) data[i] = (uint8_t)i;
    arm(t, SIMNET_FAULT_SHORT_WRITE, 200, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, data, sizeof data), E_NET);
    CHECK_EQ_U64(t, P.gotlen, 200);
    CHECK_EQ_MEM(t, P.got, 200, data, 200);
}

static void t_first_armed_wins_per_class(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 9;
    arm(t, SIMNET_FAULT_EOF_AFTER, 2, 0);
    arm(t, SIMNET_FAULT_RESET, 2, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "abcdef"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK); /* EOF, not a reset */
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, simnet_stats(&N).resets, 0);
    CHECK_EQ_I64(t, cl(s), E_OK);
    arm(t, SIMNET_FAULT_RESET, 2, 0);
    arm(t, SIMNET_FAULT_EOF_AFTER, 1, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "abcdef"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET);
    CHECK_EQ_I64(t, cl(s), E_OK);
    arm(t, SIMNET_FAULT_SHORT_WRITE, 3, 0);
    arm(t, SIMNET_FAULT_SHORT_WRITE, 10, 0);
    P.gotlen = 0;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "abcde"), E_NET);
    CHECK_EQ_U64(t, P.gotlen, 3);
}

static void t_classes_combine(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 9;
    arm(t, SIMNET_FAULT_RESET, 100, 0);
    arm(t, SIMNET_FAULT_SHORT_WRITE, 3, 0);
    arm(t, SIMNET_FAULT_LATE_REPLY, 0, 40);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "ab"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, clk(), 1040);
    CHECK_EQ_I64(t, wr(s, "cdef"), E_NET);
    CHECK_EQ_U64(t, P.gotlen, 3);
}

static void t_faults_apply_to_one_connection(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 9;
    arm(t, SIMNET_FAULT_RESET, 0, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, cl(s), E_OK);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "ok"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, simnet_armed(&N), 0);
}

CTEST_SUITE("simnet_fault_conn",
    { "refuse", t_refuse },
    { "refuse_consumes_whole_list", t_refuse_consumes_whole_list },
    { "connect_stall", t_connect_stall },
    { "connect_stall_without_deadline", t_connect_stall_without_deadline },
    { "connect_phase_precedence", t_connect_phase_precedence },
    { "connect_delay", t_connect_delay },
    { "connect_delay_reaches_deadline", t_connect_delay_reaches_deadline },
    { "connect_delay_then_peer_refuses", t_connect_delay_then_peer_refuses },
    { "reset", t_reset },
    { "reset_small_reads", t_reset_small_reads },
    { "reset_at_zero_on_read", t_reset_at_zero_on_read },
    { "reset_at_zero_on_write", t_reset_at_zero_on_write },
    { "short_write", t_short_write },
    { "short_write_exact_and_zero", t_short_write_exact_and_zero },
    { "short_write_spans_c2p", t_short_write_spans_c2p },
    { "first_armed_wins_per_class", t_first_armed_wins_per_class },
    { "classes_combine", t_classes_combine },
    { "faults_apply_to_one_connection", t_faults_apply_to_one_connection })

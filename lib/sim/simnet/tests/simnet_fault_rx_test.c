/* Tests for simnet.h (stall, partial frame, late reply, EOF): each fault kind against a scripted client, with exact bytes, statuses, clock readings and
 * stats. Public header only. */
#include "lib/sim/simnet/tests/peerkit.h"

static void t_stall_after(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    arm(t, SIMNET_FAULT_STALL_AFTER, 4, 0);
    CHECK_EQ_I64(t, conn(s, 1500), E_OK);
    CHECK_EQ_I64(t, wr(s, "0123456789"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_MEM(t, b, 4, "0123", 4);
    CHECK_EQ_U64(t, clk(), 1000);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 1500);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK(t, P.emitted_total <= 4);
    CHECK_EQ_I64(t, wr(s, "more"), E_OK);
    CHECK_EQ_I64(t, cl(s), E_OK);
}

static void t_stall_after_small_reads_and_zero(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    arm(t, SIMNET_FAULT_STALL_AFTER, 4, 0);
    CHECK_EQ_I64(t, conn(s, 1500), E_OK);
    CHECK_EQ_I64(t, wr(s, "0123456789"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, 3, &n), E_OK);
    CHECK_EQ_U64(t, n, 3);
    CHECK_EQ_I64(t, rd(s, b, 3, &n), E_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_MEM(t, b, 1, "3", 1);
    CHECK_EQ_I64(t, rd(s, b, 3, &n), E_TMO);
    CHECK_EQ_I64(t, cl(s), E_OK);
    arm(t, SIMNET_FAULT_STALL_AFTER, 0, 0);
    CHECK_EQ_I64(t, conn(s, 2000), E_OK);
    CHECK_EQ_I64(t, wr(s, "abc"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 2000);
}

static void t_stall_after_without_deadline(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    arm(t, SIMNET_FAULT_STALL_AFTER, 4, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "0123456789"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET);
    CHECK_EQ_U64(t, clk(), 1000);
}

static void t_partial_frame_cut_and_delay(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t f[FRAME], want[FRAME];
    size_t n = 0;
    P.delay = 100;
    arm(t, SIMNET_FAULT_PARTIAL_FRAME, 4, 50);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "r\n"), E_OK);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_U64(t, clk(), 1100);
    frame_bytes(0, want);
    CHECK_EQ_MEM(t, f, 4, want, 4);
    CHECK_EQ_I64(t, rd(s, f + 4, sizeof f - 4, &n), E_OK);
    CHECK_EQ_U64(t, n, FRAME - 4);
    CHECK_EQ_U64(t, clk(), 1150);
    CHECK_EQ_MEM(t, f, FRAME, want, FRAME);
}

static void t_partial_frame_zero_delay(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t f[FRAME], want[FRAME];
    size_t n = 0;
    P.delay = 100;
    arm(t, SIMNET_FAULT_PARTIAL_FRAME, 4, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "r\n"), E_OK);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_I64(t, rd(s, f + 4, sizeof f - 4, &n), E_OK);
    CHECK_EQ_U64(t, n, FRAME - 4);
    CHECK_EQ_U64(t, clk(), 1100);
    frame_bytes(0, want);
    CHECK_EQ_MEM(t, f, FRAME, want, FRAME);
}

static void t_partial_frame_small_reads_and_deadline(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t f[FRAME];
    size_t n = 0;
    P.delay = 100;
    arm(t, SIMNET_FAULT_PARTIAL_FRAME, 4, 500);
    CHECK_EQ_I64(t, conn(s, 1300), E_OK);
    CHECK_EQ_I64(t, wr(s, "r\n"), E_OK);
    CHECK_EQ_I64(t, rd(s, f, 2, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_I64(t, rd(s, f, 2, &n), E_OK); /* byte 4 returned at 1100: window to 1600 */
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 1300);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 1300);
}

static void t_partial_frame_zero_and_beyond(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    arm(t, SIMNET_FAULT_PARTIAL_FRAME, 0, 70);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "hi"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, clk(), 1070);
    CHECK_EQ_I64(t, cl(s), E_OK);
    arm(t, SIMNET_FAULT_PARTIAL_FRAME, 100, 70);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "hello"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_U64(t, clk(), 1070);
}

static void t_late_reply(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t f[FRAME], want[FRAME];
    size_t n = 0;
    P.delay = 100;
    arm(t, SIMNET_FAULT_LATE_REPLY, 0, 200);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "r\n"), E_OK);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_OK);
    CHECK_EQ_U64(t, n, FRAME);
    CHECK_EQ_U64(t, clk(), 1300); /* emitted at 1100, held until 1300 */
    frame_bytes(0, want);
    CHECK_EQ_MEM(t, f, FRAME, want, FRAME);
    CHECK_EQ_I64(t, wr(s, "r\n"), E_OK);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_OK);
    CHECK_EQ_U64(t, clk(), 1400); /* later replies are on time */
}

static void t_late_reply_with_deadline_and_zero(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[8];
    size_t n = 0;
    arm(t, SIMNET_FAULT_LATE_REPLY, 0, 150);
    CHECK_EQ_I64(t, conn(s, 1100), E_OK);
    CHECK_EQ_I64(t, wr(s, "ab"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 1100);
    CHECK_EQ_I64(t, cl(s), E_OK);
    arm(t, SIMNET_FAULT_LATE_REPLY, 0, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "ab"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, clk(), 1100);
}

static void t_late_reply_held_bytes_arrive_together(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 0;
    arm(t, SIMNET_FAULT_LATE_REPLY, 0, 150);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "ab"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, 1, &n), E_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, clk(), 1150);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_MEM(t, b, 1, "b", 1);
    CHECK_EQ_U64(t, clk(), 1150);
}

static void t_eof_after(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 9;
    arm(t, SIMNET_FAULT_EOF_AFTER, 4, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "0123456789"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_MEM(t, b, 4, "0123", 4);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 0);
    n = 9;
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, clk(), 1000);
    CHECK_EQ_I64(t, wr(s, "after-eof"), E_OK);
    CHECK_EQ_U64(t, P.gotlen, 19);
    CHECK(t, P.emitted_total <= 4);
    CHECK_EQ_I64(t, cl(s), E_OK);
}

static void t_eof_after_small_reads(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 9;
    arm(t, SIMNET_FAULT_EOF_AFTER, 4, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "0123456789"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, 3, &n), E_OK);
    CHECK_EQ_U64(t, n, 3);
    CHECK_EQ_I64(t, rd(s, b, 3, &n), E_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_I64(t, rd(s, b, 3, &n), E_OK);
    CHECK_EQ_U64(t, n, 0);
}

static void t_eof_at_zero_needs_no_peer(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 9;
    arm(t, SIMNET_FAULT_EOF_AFTER, 0, 0);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, clk(), 1000);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_I64(t, cl(s), E_OK);
}

static void t_eof_waits_for_k_bytes(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[16];
    size_t n = 9;
    arm(t, SIMNET_FAULT_EOF_AFTER, 100, 0);
    CHECK_EQ_I64(t, conn(s, 1400), E_OK);
    CHECK_EQ_I64(t, wr(s, "short"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 1400);
}

CTEST_SUITE("simnet_fault_rx",
    { "stall_after", t_stall_after },
    { "stall_after_small_reads_and_zero", t_stall_after_small_reads_and_zero },
    { "stall_after_without_deadline", t_stall_after_without_deadline },
    { "partial_frame_cut_and_delay", t_partial_frame_cut_and_delay },
    { "partial_frame_zero_delay", t_partial_frame_zero_delay },
    { "partial_frame_small_reads_and_deadline", t_partial_frame_small_reads_and_deadline },
    { "partial_frame_zero_and_beyond", t_partial_frame_zero_and_beyond },
    { "late_reply", t_late_reply },
    { "late_reply_with_deadline_and_zero", t_late_reply_with_deadline_and_zero },
    { "late_reply_held_bytes_arrive_together", t_late_reply_held_bytes_arrive_together },
    { "eof_after", t_eof_after },
    { "eof_after_small_reads", t_eof_after_small_reads },
    { "eof_at_zero_needs_no_peer", t_eof_at_zero_needs_no_peer },
    { "eof_waits_for_k_bytes", t_eof_waits_for_k_bytes })

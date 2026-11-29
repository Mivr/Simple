/* Tests for simnet.h: virtual time. The clock moves only inside a blocking read (to exactly the next peer
 * emission, never to or past the deadline), emissions are collected at the clock reading of the read, and
 * deadlines give E_TIMEOUT with the clock exactly at the deadline. Public header only. */
#include "lib/sim/simnet/tests/peerkit.h"

static void t_echo_takes_no_time(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[8];
    size_t n = 0;
    CHECK_EQ_I64(t, conn(s, 5000), E_OK);
    CHECK_EQ_I64(t, wr(s, "hi"), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, clk(), 1000);
}

static void t_responder_delay_exact(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t f[FRAME], want[FRAME];
    size_t got = 0;
    P.delay = 250;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "req\n"), E_OK);
    CHECK_EQ_U64(t, clk(), 1000);
    CHECK_EQ_I64(t, read_all(s, f, FRAME, &got), 0);
    CHECK_EQ_U64(t, got, FRAME);
    frame_bytes(0, want);
    CHECK_EQ_MEM(t, f, FRAME, want, FRAME);
    CHECK_EQ_U64(t, clk(), 1250);
    CHECK_EQ_U64(t, P.last_emit_now, 1250);
    CHECK_EQ_I64(t, wr(s, "again\n"), E_OK);
    CHECK_EQ_U64(t, P.got_now, 1250);
    CHECK_EQ_I64(t, read_all(s, f, FRAME, &got), 0);
    frame_bytes(1, want);
    CHECK_EQ_MEM(t, f, FRAME, want, FRAME);
    CHECK_EQ_U64(t, clk(), 1500);
}

static void t_responder_two_requests_same_instant(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t f[2 * FRAME], want[FRAME];
    size_t got = 0;
    P.delay = 100;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "a\nb\n"), E_OK);
    CHECK_EQ_I64(t, read_all(s, f, sizeof f, &got), 0);
    CHECK_EQ_U64(t, got, sizeof f);
    frame_bytes(0, want);
    CHECK_EQ_MEM(t, f, FRAME, want, FRAME);
    frame_bytes(1, want);
    CHECK_EQ_MEM(t, f + FRAME, FRAME, want, FRAME);
    CHECK_EQ_U64(t, clk(), 1100);
}

static void t_responder_requests_at_different_times(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t f[FRAME];
    size_t n = 0;
    P.delay = 250;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "a\n"), E_OK);
    simclock_advance(&CK, 100);
    CHECK_EQ_I64(t, wr(s, "b\n"), E_OK);
    CHECK_EQ_I64(t, rd(s, f, FRAME, &n), E_OK);
    CHECK_EQ_U64(t, n, FRAME);
    CHECK_EQ_U64(t, clk(), 1250);
    CHECK_EQ_I64(t, rd(s, f, FRAME, &n), E_OK);
    CHECK_EQ_U64(t, n, FRAME);
    CHECK_EQ_U64(t, clk(), 1350);
}

static void t_chatty_period(ctest_t *t) {
    ports_stream_t s = setup(t, M_CHAT, 500, 64, 0);
    uint8_t b[64];
    size_t n = 0, i;
    int round;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    for (round = 1; round <= 5; round++) {
        CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
        CHECK_EQ_U64(t, n, 8);
        for (i = 0; i < n; i++) CHECK_EQ_U64(t, b[i], (unsigned)(round - 1) * 8u + i);
        CHECK_EQ_U64(t, clk(), 500u + 100u * (unsigned)round);
    }
}

static void t_chatty_exhausted_without_deadline(ctest_t *t) {
    ports_stream_t s = setup(t, M_CHAT, 500, 64, 0);
    uint8_t b[64];
    size_t n = 17;
    int round;
    P.total = 2;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    for (round = 0; round < 2; round++) CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, clk(), 700);
    n = 17;
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET);
    CHECK_EQ_U64(t, n, 17);
    CHECK_EQ_U64(t, clk(), 700);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET); /* broken until close */
    CHECK_EQ_I64(t, wr(s, "x"), E_NET);
    CHECK_EQ_I64(t, cl(s), E_OK);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, clk(), 800);
}

static void t_emissions_collected_at_read_time(ctest_t *t) {
    ports_stream_t s = setup(t, M_CHAT, 500, 64, 0);
    uint8_t b[64];
    size_t n = 0, i;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    simclock_advance(&CK, 350); /* chunks were due at 600, 700, 800; now is 850 */
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 24);
    for (i = 0; i < n; i++) CHECK_EQ_U64(t, b[i], i);
    CHECK_EQ_U64(t, P.last_emit_now, 850);
    CHECK_EQ_U64(t, clk(), 850);
}

static void t_deadline_timeout_exact(ctest_t *t) {
    ports_stream_t s = setup(t, M_CHAT, 500, 64, 0);
    uint8_t b[64];
    size_t n = 17;
    CHECK_EQ_I64(t, conn(s, 550), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, n, 17);
    CHECK_EQ_U64(t, clk(), 550);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO); /* now == deadline: one attempt, nothing due */
    CHECK_EQ_U64(t, clk(), 550);
    CHECK_EQ_U64(t, n, 17);
}

static void t_timeout_leaves_stream_usable(ctest_t *t) {
    ports_stream_t s = setup(t, M_CHAT, 500, 64, 0);
    uint8_t b[64];
    size_t n = 0;
    CHECK_EQ_I64(t, conn(s, 650), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK); /* 600 < 650 */
    CHECK_EQ_U64(t, n, 8);
    CHECK_EQ_U64(t, clk(), 600);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO); /* 700 >= 650 */
    CHECK_EQ_U64(t, clk(), 650);
    CHECK_EQ_I64(t, wr(s, "w"), E_OK); /* still open */
    CHECK_EQ_I64(t, cl(s), E_OK);
}

static void t_event_exactly_at_deadline_times_out(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t f[FRAME], want[FRAME];
    size_t n = 0;
    P.delay = 100;
    CHECK_EQ_I64(t, conn(s, 1100), E_OK);
    CHECK_EQ_I64(t, wr(s, "r\n"), E_OK);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 1100);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_OK); /* nothing was consumed; the reply is due now */
    CHECK_EQ_U64(t, n, FRAME);
    frame_bytes(0, want);
    CHECK_EQ_MEM(t, f, FRAME, want, FRAME);
    CHECK_EQ_U64(t, clk(), 1100);
}

static void t_deadline_passed_read_makes_one_attempt(ctest_t *t) {
    ports_stream_t s = setup(t, M_ECHO, 1000, 64, 0);
    uint8_t b[8];
    size_t n = 0;
    CHECK_EQ_I64(t, conn(s, 1100), E_OK);
    CHECK_EQ_I64(t, wr(s, "hi"), E_OK);
    simclock_advance(&CK, 100);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 1100);
    simclock_advance(&CK, 100);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 1200); /* never moves backwards */
}

static void t_no_deadline_no_event(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t b[8];
    size_t n = 3;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET);
    CHECK_EQ_U64(t, n, 3);
    CHECK_EQ_U64(t, clk(), 1000);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_NET);
    CHECK_EQ_I64(t, wr(s, "x\n"), E_NET);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, NULL, 0), E_OK);
    CHECK_EQ_I64(t, cl(s), E_OK);
    CHECK_EQ_U64(t, P.closes, 1);
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
}

static void t_deadline_without_event(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t b[8];
    size_t n = 0;
    CHECK_EQ_I64(t, conn(s, 1500), E_OK);
    CHECK_EQ_I64(t, rd(s, b, sizeof b, &n), E_TMO);
    CHECK_EQ_U64(t, clk(), 1500);
}

static void t_deadline_bounds_every_read(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, 1000, 64, 0);
    uint8_t f[FRAME];
    size_t n = 0;
    P.delay = 200;
    CHECK_EQ_I64(t, conn(s, 1300), E_OK);
    CHECK_EQ_I64(t, wr(s, "a\n"), E_OK);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_OK);
    CHECK_EQ_U64(t, clk(), 1200);
    CHECK_EQ_I64(t, wr(s, "b\n"), E_OK);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_TMO); /* due 1400 */
    CHECK_EQ_U64(t, clk(), 1300);
}

static void t_p2c_backpressure(ctest_t *t) {
    ports_stream_t s = setup(t, M_CHAT, 100, 4, 0);
    uint8_t b[64];
    size_t n = 0, total = 0, i;
    P.period = 10;
    P.chunk = 16;
    P.total = 1;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    while (total < 16) {
        CHECK_EQ_I64(t, rd(s, b + total, sizeof b - total, &n), E_OK);
        CHECK(t, n >= 1 && n <= 4);
        total += n;
        if (n == 0) break;
    }
    CHECK_EQ_U64(t, total, 16);
    for (i = 0; i < total; i++) CHECK_EQ_U64(t, b[i], i);
    CHECK(t, P.max_emit_cap <= 4);
    CHECK_EQ_U64(t, P.emitted_total, 16);
    CHECK_EQ_U64(t, clk(), 110);
}

static void t_clock_start_late_and_saturation_safe(ctest_t *t) {
    ports_stream_t s = setup(t, M_RESP, UINT64_MAX - 1000, 64, 0);
    uint8_t f[FRAME];
    size_t n = 0;
    P.delay = 500;
    CHECK_EQ_I64(t, conn(s, 0), E_OK);
    CHECK_EQ_I64(t, wr(s, "a\n"), E_OK);
    CHECK_EQ_I64(t, rd(s, f, sizeof f, &n), E_OK);
    CHECK_EQ_U64(t, clk(), UINT64_MAX - 500);
}

CTEST_SUITE("simnet_time",
    { "echo_takes_no_time", t_echo_takes_no_time },
    { "responder_delay_exact", t_responder_delay_exact },
    { "responder_two_requests_same_instant", t_responder_two_requests_same_instant },
    { "responder_requests_at_different_times", t_responder_requests_at_different_times },
    { "chatty_period", t_chatty_period },
    { "chatty_exhausted_without_deadline", t_chatty_exhausted_without_deadline },
    { "emissions_collected_at_read_time", t_emissions_collected_at_read_time },
    { "deadline_timeout_exact", t_deadline_timeout_exact },
    { "timeout_leaves_stream_usable", t_timeout_leaves_stream_usable },
    { "event_exactly_at_deadline_times_out", t_event_exactly_at_deadline_times_out },
    { "deadline_passed_read_makes_one_attempt", t_deadline_passed_read_makes_one_attempt },
    { "no_deadline_no_event", t_no_deadline_no_event },
    { "deadline_without_event", t_deadline_without_event },
    { "deadline_bounds_every_read", t_deadline_bounds_every_read },
    { "p2c_backpressure", t_p2c_backpressure },
    { "clock_start_late", t_clock_start_late_and_saturation_safe })

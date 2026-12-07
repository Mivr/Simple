/* posix_net: send, recv and drain over a scripted seam with virtual time. Public header only. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_net/posix_net.h"
#include "lib/io/posix_net/tests/kit.h"

static pnet_t P;
static unsigned char g_buf[512];

/* An open connection (fd K_FD) with the connect events cleared from the log. */
static void start_open(ctest_t *t) {
    posix_net_kit_reset();
    CHECK(t, pnet_init(&P, &k_sys, &k_token));
    CHECK_EQ_I64(t, pnet_connect(&P, kit_str("h"), 80, PORTS_NO_DEADLINE), PNET_OK);
    K.nev = 0;
    K.sock.calls = 0;
}

static void start_closed(ctest_t *t) {
    posix_net_kit_reset();
    CHECK(t, pnet_init(&P, &k_sys, &k_token));
}

static const char DATA[] = "0123456789";
#define DLEN (sizeof DATA - 1u)

/* ---- send ---------------------------------------------------------------------------------------------- */

static void t_send_arguments_and_state(ctest_t *t) {
    start_closed(t);
    CHECK_EQ_I64(t, pnet_send(NULL, DATA, DLEN, 0), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_send(&P, NULL, 3, 0), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, 0), PNET_E_CLOSED);
    CHECK_EQ_I64(t, pnet_send(&P, NULL, 0, 0), PNET_OK); /* empty is a no-op even when not open */
    CHECK_EQ_I64(t, pnet_send(&P, DATA, 0, 5), PNET_OK);
    KIT_NOSEQ(t);
    start_open(t);
    CHECK_EQ_I64(t, pnet_send(&P, NULL, 0, 0), PNET_OK);
    KIT_NOSEQ(t);
}

static void t_send_all_in_one_attempt_reads_no_clock(ctest_t *t) {
    start_open(t);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, K_T0 + 500u), PNET_OK);
    KIT_SEQ(t, K_SEND);
    CHECK_EQ_I64(t, K.ev[0].a, K_FD);
    CHECK_EQ_I64(t, K.ev[0].b, (int64_t)DLEN);
    CHECK_EQ_U64(t, K.nsent, DLEN);
    CHECK_EQ_MEM(t, K.sent, K.nsent, DATA, DLEN);
}

static void t_short_sends_are_continued_with_the_rest(ctest_t *t) {
    start_open(t);
    KIT_SET(send, 3, 4, INT64_MAX);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, K_T0 + 500u), PNET_OK);
    KIT_SEQ(t, K_SEND, K_NOW, K_POLL, K_SEND, K_NOW, K_POLL, K_SEND);
    CHECK_EQ_I64(t, K.ev[0].b, 10);
    CHECK_EQ_I64(t, K.ev[3].b, 7);
    CHECK_EQ_I64(t, K.ev[6].b, 3);
    CHECK_EQ_I64(t, K.ev[2].b, PNET_POLL_OUT);
    CHECK_EQ_I64(t, K.ev[2].c, 500);
    CHECK_EQ_MEM(t, K.sent, K.nsent, DATA, DLEN); /* every byte exactly once, in order */
}

static void t_short_sends_without_deadline_poll_forever(ctest_t *t) {
    start_open(t);
    KIT_SET(send, 1, INT64_MAX);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, PORTS_NO_DEADLINE), PNET_OK);
    KIT_SEQ(t, K_SEND, K_POLL, K_SEND);
    CHECK_EQ_I64(t, K.ev[1].c, -1);
    CHECK_EQ_MEM(t, K.sent, K.nsent, DATA, DLEN);
}

static void t_zero_byte_send_is_waited_like_a_full_buffer(ctest_t *t) {
    start_open(t);
    KIT_SET(send, 0, INT64_MAX);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, PORTS_NO_DEADLINE), PNET_OK);
    KIT_SEQ(t, K_SEND, K_POLL, K_SEND);
    CHECK_EQ_I64(t, K.ev[2].b, 10);
}

static void t_eagain_loops_until_the_buffer_has_room(ctest_t *t) {
    start_open(t);
    KIT_SET(send, -EAGAIN, -EAGAIN, -EAGAIN, INT64_MAX);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, K_T0 + 100u), PNET_OK);
    KIT_SEQ(t, K_SEND, K_NOW, K_POLL, K_SEND, K_NOW, K_POLL, K_SEND, K_NOW, K_POLL, K_SEND);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 0);
    CHECK_EQ_MEM(t, K.sent, K.nsent, DATA, DLEN);
}

static void t_send_poll_timeout_leaves_the_connection_open(ctest_t *t) {
    start_open(t);
    KIT_SET(send, 4, -EAGAIN);
    KIT_SET(poll, 0);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, K_T0 + 80u), PNET_E_TIMEOUT);
    KIT_SEQ(t, K_SEND, K_NOW, K_POLL);
    CHECK_EQ_U64(t, K.t, K_T0 + 80u);
    CHECK(t, pnet_is_open(&P));
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 0);
}

static void t_send_with_a_passed_deadline_is_one_attempt(ctest_t *t) {
    start_open(t);
    KIT_SET(send, -EAGAIN);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, K_T0), PNET_E_TIMEOUT);
    KIT_SEQ(t, K_SEND, K_NOW);
    start_open(t);
    KIT_SET(send, 4);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, K_T0 - 1u), PNET_E_TIMEOUT); /* partial, then expired */
    KIT_SEQ(t, K_SEND, K_NOW);
    start_open(t);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, K_T0 - 1u), PNET_OK); /* completes in the one attempt */
    KIT_SEQ(t, K_SEND);
}

static void t_send_eintr_is_retried_at_once(ctest_t *t) {
    start_open(t);
    KIT_SET(send, -EINTR, -EINTR, INT64_MAX);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, K_T0 - 1u), PNET_OK); /* even with a passed deadline */
    KIT_SEQ(t, K_SEND, K_SEND, K_SEND);
    CHECK_EQ_I64(t, K.ev[2].b, 10);
    CHECK_EQ_MEM(t, K.sent, K.nsent, DATA, DLEN);
}

static void t_send_eintr_after_a_short_send_resumes_the_rest(ctest_t *t) {
    start_open(t);
    KIT_SET(send, 6, -EINTR, INT64_MAX);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, PORTS_NO_DEADLINE), PNET_OK);
    KIT_SEQ(t, K_SEND, K_POLL, K_SEND, K_SEND);
    CHECK_EQ_I64(t, K.ev[2].b, 4);
    CHECK_EQ_I64(t, K.ev[3].b, 4);
    CHECK_EQ_MEM(t, K.sent, K.nsent, DATA, DLEN);
}

static void t_send_errors_are_net_and_do_not_close(ctest_t *t) {
    start_open(t);
    KIT_SET(send, -EPIPE);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, PORTS_NO_DEADLINE), PNET_E_NET);
    KIT_SEQ(t, K_SEND);
    CHECK(t, pnet_is_open(&P));
    start_open(t);
    KIT_SET(send, 2, -ECONNRESET);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, K_T0 + 90u), PNET_E_NET);
    KIT_SEQ(t, K_SEND, K_NOW, K_POLL, K_SEND);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 0);
    CHECK_EQ_I64(t, pnet_close(&P), PNET_OK);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 1);
}

static void t_send_wait_failures(ctest_t *t) {
    start_open(t);
    KIT_SET(send, -EAGAIN);
    KIT_SET(poll, -EBADF);
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, PORTS_NO_DEADLINE), PNET_E_NET);
    KIT_SEQ(t, K_SEND, K_POLL);
    start_open(t);
    KIT_SET(send, -EAGAIN, INT64_MAX);
    KIT_SET(poll, -EINTR, 1);
    K.poll_adv[0] = 10;
    CHECK_EQ_I64(t, pnet_send(&P, DATA, DLEN, K_T0 + 100u), PNET_OK);
    KIT_SEQ(t, K_SEND, K_NOW, K_POLL, K_NOW, K_POLL, K_SEND);
    CHECK_EQ_I64(t, K.ev[4].c, 90);
}

/* ---- recv ---------------------------------------------------------------------------------------------- */

static void t_recv_arguments_and_state(ctest_t *t) {
    start_closed(t);
    size_t n = 99;
    CHECK_EQ_I64(t, pnet_recv(NULL, g_buf, 8, &n, 0), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_recv(&P, NULL, 8, &n, 0), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 0, &n, 0), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 8, NULL, 0), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 8, &n, 0), PNET_E_CLOSED);
    CHECK_EQ_U64(t, n, 99);
    KIT_NOSEQ(t);
}

static void t_recv_returns_what_one_call_gave(ctest_t *t) {
    start_open(t);
    size_t n = 0;
    KIT_SET(recv, 5);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, K_T0 + 10u), PNET_OK);
    KIT_SEQ(t, K_RECV);
    CHECK_EQ_I64(t, K.ev[0].b, 16);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_U64(t, g_buf[0], 0);
    CHECK_EQ_U64(t, g_buf[4], 4);
}

static void t_peer_close_is_a_distinct_result(ctest_t *t) {
    start_open(t);
    size_t n = 99;
    KIT_SET(recv, 0);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, PORTS_NO_DEADLINE), PNET_PEER_CLOSED);
    CHECK_EQ_U64(t, n, 0);
    KIT_SEQ(t, K_RECV);
    CHECK(t, pnet_is_open(&P)); /* not closed by recv */
    n = 99;
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, PORTS_NO_DEADLINE), PNET_PEER_CLOSED); /* asks the seam again */
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, posix_net_kit_count(K_RECV), 2);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 0);
}

static void t_recv_eagain_waits_for_readability_then_reads(ctest_t *t) {
    start_open(t);
    size_t n = 0;
    KIT_SET(recv, -EAGAIN, -EAGAIN, 3);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, K_T0 + 200u), PNET_OK);
    KIT_SEQ(t, K_RECV, K_NOW, K_POLL, K_RECV, K_NOW, K_POLL, K_RECV);
    CHECK_EQ_I64(t, K.ev[2].b, PNET_POLL_IN);
    CHECK_EQ_I64(t, K.ev[2].c, 200);
    CHECK_EQ_I64(t, K.ev[2].a, K_FD);
    CHECK_EQ_U64(t, n, 3);
}

static void t_recv_without_deadline_polls_forever(ctest_t *t) {
    start_open(t);
    size_t n = 0;
    KIT_SET(recv, -EAGAIN, 2);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, PORTS_NO_DEADLINE), PNET_OK);
    KIT_SEQ(t, K_RECV, K_POLL, K_RECV);
    CHECK_EQ_I64(t, K.ev[1].c, -1);
}

static void t_recv_timeout_leaves_the_connection_usable(ctest_t *t) {
    start_open(t);
    size_t n = 99;
    KIT_SET(recv, -EAGAIN, 4);
    KIT_SET(poll, 0);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, K_T0 + 60u), PNET_E_TIMEOUT);
    KIT_SEQ(t, K_RECV, K_NOW, K_POLL);
    CHECK_EQ_U64(t, n, 99); /* untouched */
    CHECK_EQ_U64(t, K.t, K_T0 + 60u);
    CHECK(t, pnet_is_open(&P));
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, PORTS_NO_DEADLINE), PNET_OK);
    CHECK_EQ_U64(t, n, 4);
}

static void t_recv_with_a_passed_deadline_is_one_attempt(ctest_t *t) {
    start_open(t);
    size_t n = 99;
    KIT_SET(recv, -EAGAIN);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, K_T0), PNET_E_TIMEOUT);
    KIT_SEQ(t, K_RECV, K_NOW);
    CHECK_EQ_U64(t, n, 99);
    start_open(t);
    KIT_SET(recv, 6);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, 1), PNET_OK); /* data that is there is returned */
    KIT_SEQ(t, K_RECV);
    CHECK_EQ_U64(t, n, 6);
    start_open(t);
    KIT_SET(recv, 0);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, 1), PNET_PEER_CLOSED);
}

static void t_recv_eintr_is_retried_at_once(ctest_t *t) {
    start_open(t);
    size_t n = 0;
    KIT_SET(recv, -EINTR, -EINTR, 7);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, K_T0 - 1u), PNET_OK);
    KIT_SEQ(t, K_RECV, K_RECV, K_RECV);
    CHECK_EQ_U64(t, n, 7);
}

static void t_recv_errors_are_net_and_leave_outputs_alone(ctest_t *t) {
    start_open(t);
    size_t n = 99;
    KIT_SET(recv, -ECONNRESET);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, PORTS_NO_DEADLINE), PNET_E_NET);
    KIT_SEQ(t, K_RECV);
    CHECK_EQ_U64(t, n, 99);
    CHECK(t, pnet_is_open(&P));
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 0);
}

static void t_recv_wait_failures(ctest_t *t) {
    start_open(t);
    size_t n = 99;
    KIT_SET(recv, -EAGAIN);
    KIT_SET(poll, -EIO);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, PORTS_NO_DEADLINE), PNET_E_NET);
    KIT_SEQ(t, K_RECV, K_POLL);
    CHECK_EQ_U64(t, n, 99);
    start_open(t);
    KIT_SET(recv, -EAGAIN, 2);
    KIT_SET(poll, -EINTR, 1);
    K.poll_adv[0] = 25;
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, 16, &n, K_T0 + 100u), PNET_OK);
    KIT_SEQ(t, K_RECV, K_NOW, K_POLL, K_NOW, K_POLL, K_RECV);
    CHECK_EQ_I64(t, K.ev[4].c, 75);
}

/* ---- drain --------------------------------------------------------------------------------------------- */

static void t_drain_arguments_and_state(ctest_t *t) {
    start_closed(t);
    size_t r = 99;
    CHECK_EQ_I64(t, pnet_drain(NULL, 8, &r), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_drain(&P, 8, &r), PNET_E_CLOSED);
    CHECK_EQ_U64(t, r, 99);
    KIT_NOSEQ(t);
    start_open(t);
    CHECK_EQ_I64(t, pnet_drain(&P, 0, &r), PNET_OK);
    CHECK_EQ_U64(t, r, 0);
    CHECK_EQ_I64(t, pnet_drain(&P, 0, NULL), PNET_OK);
    KIT_NOSEQ(t);
}

static void t_drain_stops_when_a_read_would_block(ctest_t *t) {
    start_open(t);
    size_t r = 99;
    KIT_SET(recv, 10, 6, -EAGAIN);
    CHECK_EQ_I64(t, pnet_drain(&P, 100, &r), PNET_OK);
    CHECK_EQ_U64(t, r, 16);
    KIT_SEQ(t, K_RECV, K_RECV, K_RECV);
    start_open(t);
    KIT_SET(recv, -EAGAIN);
    CHECK_EQ_I64(t, pnet_drain(&P, 100, &r), PNET_OK);
    CHECK_EQ_U64(t, r, 0);
    CHECK_EQ_I64(t, pnet_drain(&P, 100, NULL), PNET_OK); /* removed is optional */
}

static void t_drain_never_waits_and_never_reads_the_clock(ctest_t *t) {
    start_open(t);
    size_t r = 0;
    KIT_SET(recv, 3, -EAGAIN);
    CHECK_EQ_I64(t, pnet_drain(&P, 50, &r), PNET_OK);
    CHECK_EQ_U64(t, posix_net_kit_count(K_POLL) + posix_net_kit_count(K_NOW) + posix_net_kit_count(K_CLOSE), 0);
}

static void t_drain_asks_for_at_most_the_chunk_and_never_past_max(ctest_t *t) {
    start_open(t);
    size_t r = 0;
    CHECK_EQ_I64(t, pnet_drain(&P, 150, &r), PNET_OK); /* the peer always has more */
    CHECK_EQ_U64(t, r, 150);
    KIT_SEQ(t, K_RECV, K_RECV, K_RECV);
    CHECK_EQ_I64(t, K.ev[0].b, PNET_DRAIN_CHUNK);
    CHECK_EQ_I64(t, K.ev[1].b, PNET_DRAIN_CHUNK);
    CHECK_EQ_I64(t, K.ev[2].b, 22);
    start_open(t);
    CHECK_EQ_I64(t, pnet_drain(&P, 5, &r), PNET_OK);
    CHECK_EQ_U64(t, r, 5);
    KIT_SEQ(t, K_RECV);
    CHECK_EQ_I64(t, K.ev[0].b, 5);
}

static void t_drain_reaching_max_makes_no_further_read(ctest_t *t) {
    start_open(t);
    size_t r = 0;
    CHECK_EQ_I64(t, pnet_drain(&P, PNET_DRAIN_CHUNK, &r), PNET_OK);
    CHECK_EQ_U64(t, r, PNET_DRAIN_CHUNK);
    KIT_SEQ(t, K_RECV);
}

static void t_drain_continues_after_a_short_read(ctest_t *t) {
    start_open(t);
    size_t r = 0;
    KIT_SET(recv, 1, 2, 3, -EAGAIN);
    CHECK_EQ_I64(t, pnet_drain(&P, 64, &r), PNET_OK);
    CHECK_EQ_U64(t, r, 6);
    KIT_SEQ(t, K_RECV, K_RECV, K_RECV, K_RECV);
    CHECK_EQ_I64(t, K.ev[1].b, 63);
    CHECK_EQ_I64(t, K.ev[2].b, 61);
    CHECK_EQ_I64(t, K.ev[3].b, 58);
}

static void t_drain_eintr_is_retried(ctest_t *t) {
    start_open(t);
    size_t r = 0;
    KIT_SET(recv, -EINTR, 4, -EINTR, -EAGAIN);
    CHECK_EQ_I64(t, pnet_drain(&P, 64, &r), PNET_OK);
    CHECK_EQ_U64(t, r, 4);
    KIT_SEQ(t, K_RECV, K_RECV, K_RECV, K_RECV);
}

static void t_drain_peer_close_and_errors_report_the_count(ctest_t *t) {
    start_open(t);
    size_t r = 99;
    KIT_SET(recv, 5, 0);
    CHECK_EQ_I64(t, pnet_drain(&P, 100, &r), PNET_PEER_CLOSED);
    CHECK_EQ_U64(t, r, 5);
    CHECK(t, pnet_is_open(&P));
    start_open(t);
    r = 99;
    KIT_SET(recv, 0);
    CHECK_EQ_I64(t, pnet_drain(&P, 100, &r), PNET_PEER_CLOSED);
    CHECK_EQ_U64(t, r, 0);
    start_open(t);
    KIT_SET(recv, 4, -ECONNRESET);
    CHECK_EQ_I64(t, pnet_drain(&P, 100, &r), PNET_E_NET);
    CHECK_EQ_U64(t, r, 4);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 0);
    CHECK(t, pnet_is_open(&P));
}

CTEST_SUITE("posix_net_io",
    {"send_arguments_and_state", t_send_arguments_and_state},
    {"send_all_in_one_attempt_reads_no_clock", t_send_all_in_one_attempt_reads_no_clock},
    {"short_sends_are_continued_with_the_rest", t_short_sends_are_continued_with_the_rest},
    {"short_sends_without_deadline_poll_forever", t_short_sends_without_deadline_poll_forever},
    {"zero_byte_send_is_waited_like_a_full_buffer", t_zero_byte_send_is_waited_like_a_full_buffer},
    {"eagain_loops_until_the_buffer_has_room", t_eagain_loops_until_the_buffer_has_room},
    {"send_poll_timeout_leaves_the_connection_open", t_send_poll_timeout_leaves_the_connection_open},
    {"send_with_a_passed_deadline_is_one_attempt", t_send_with_a_passed_deadline_is_one_attempt},
    {"send_eintr_is_retried_at_once", t_send_eintr_is_retried_at_once},
    {"send_eintr_after_a_short_send_resumes_the_rest", t_send_eintr_after_a_short_send_resumes_the_rest},
    {"send_errors_are_net_and_do_not_close", t_send_errors_are_net_and_do_not_close},
    {"send_wait_failures", t_send_wait_failures},
    {"recv_arguments_and_state", t_recv_arguments_and_state},
    {"recv_returns_what_one_call_gave", t_recv_returns_what_one_call_gave},
    {"peer_close_is_a_distinct_result", t_peer_close_is_a_distinct_result},
    {"recv_eagain_waits_for_readability_then_reads", t_recv_eagain_waits_for_readability_then_reads},
    {"recv_without_deadline_polls_forever", t_recv_without_deadline_polls_forever},
    {"recv_timeout_leaves_the_connection_usable", t_recv_timeout_leaves_the_connection_usable},
    {"recv_with_a_passed_deadline_is_one_attempt", t_recv_with_a_passed_deadline_is_one_attempt},
    {"recv_eintr_is_retried_at_once", t_recv_eintr_is_retried_at_once},
    {"recv_errors_are_net_and_leave_outputs_alone", t_recv_errors_are_net_and_leave_outputs_alone},
    {"recv_wait_failures", t_recv_wait_failures},
    {"drain_arguments_and_state", t_drain_arguments_and_state},
    {"drain_stops_when_a_read_would_block", t_drain_stops_when_a_read_would_block},
    {"drain_never_waits_and_never_reads_the_clock", t_drain_never_waits_and_never_reads_the_clock},
    {"drain_asks_for_at_most_the_chunk_and_never_past_max", t_drain_asks_for_at_most_the_chunk_and_never_past_max},
    {"drain_reaching_max_makes_no_further_read", t_drain_reaching_max_makes_no_further_read},
    {"drain_continues_after_a_short_read", t_drain_continues_after_a_short_read},
    {"drain_eintr_is_retried", t_drain_eintr_is_retried},
    {"drain_peer_close_and_errors_report_the_count", t_drain_peer_close_and_errors_report_the_count})

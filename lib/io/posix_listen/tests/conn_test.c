/* posix_listen: accept, recv, send and close_conn over a scripted seam. Public header only. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "lib/io/posix_listen/tests/kit.h"

/* Accepted fds are 20, 21, 22, ... in accept order (kit default). */
#define FD0 20

static void start_listening(ctest_t *t, plis_t *p) {
    posix_listen_kit_reset();
    CHECK(t, plis_init(p, &posix_listen_k_sys, &k_token));
    uint16_t port = 0;
    CHECK_EQ_I64(t, plis_listen(p, &port), PLIS_OK);
    K.nev = 0;
}

/* Listening with `n` connections accepted into slots 0..n-1; the event log is cleared. */
static void start_with(ctest_t *t, plis_t *p, uint32_t n) {
    start_listening(t, p);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t c = 99;
        CHECK_EQ_I64(t, plis_accept(p, &c), PLIS_OK);
        CHECK_EQ_U64(t, c, i);
    }
    K.nev = 0;
}

/* ---- accept -------------------------------------------------------------------------------------------- */

static void t_accept_fills_the_lowest_free_slot(ctest_t *t) {
    plis_t p;
    start_listening(t, &p);
    uint32_t c = 99;
    for (uint32_t i = 0; i < 3; i++) {
        CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK);
        CHECK_EQ_U64(t, c, i);
    }
    KIT_SEQ(t, K_ACCEPT, K_ACCEPT, K_ACCEPT);
    CHECK_EQ_I64(t, K.ev[0].a, K_LFD);
    CHECK_EQ_I64(t, K.ev[2].a, K_LFD);
    CHECK(t, plis_conn_open(&p, 0) && plis_conn_open(&p, 1) && plis_conn_open(&p, 2));
    CHECK(t, !plis_conn_open(&p, 3) && !plis_conn_open(&p, 4) && !plis_conn_open(&p, 0xFFFFFFFFu));
    CHECK_EQ_I64(t, plis_close_conn(&p, 1), PLIS_OK);
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK); /* the freed slot is the lowest free one again */
    CHECK_EQ_U64(t, c, 1);
    K.nev = 0;
    unsigned char b[4];
    size_t n = 0;
    CHECK_EQ_I64(t, plis_recv(&p, 1, b, sizeof b, &n), PLIS_OK);
    CHECK_EQ_I64(t, K.ev[0].a, FD0 + 3); /* slot 1 now holds the fourth accepted fd */
    CHECK_EQ_I64(t, K.bad_ctx, 0);
}

static void t_accept_again_cases(ctest_t *t) {
    static const int64_t errs[] = {EAGAIN, EWOULDBLOCK, EINTR};
    for (size_t e = 0; e < sizeof errs / sizeof errs[0]; e++) {
        plis_t p;
        start_listening(t, &p);
        int64_t v = -errs[e];
        posix_listen_kit_set(&K.accept, &v, 1);
        uint32_t c = 77;
        CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_AGAIN);
        CHECK_EQ_U64(t, c, 77);
        CHECK(t, !plis_conn_open(&p, 0));
        KIT_SEQ(t, K_ACCEPT);
        KIT_SET(accept, 5); /* control: a connection arrives */
        CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK);
        CHECK_EQ_U64(t, c, 0);
        CHECK(t, plis_conn_open(&p, 0));
    }
}

static void t_accept_failure_is_net(ctest_t *t) {
    static const int64_t errs[] = {ECONNABORTED, EMFILE, ENOMEM, EBADF, EPROTO};
    for (size_t e = 0; e < sizeof errs / sizeof errs[0]; e++) {
        plis_t p;
        start_listening(t, &p);
        int64_t v = -errs[e];
        posix_listen_kit_set(&K.accept, &v, 1);
        uint32_t c = 77;
        CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_NET);
        CHECK_EQ_U64(t, c, 77);
        CHECK(t, !plis_conn_open(&p, 0));
        CHECK(t, plis_is_listening(&p));
        KIT_SEQ(t, K_ACCEPT); /* nothing was opened, so nothing is closed */
        KIT_SET(accept, 5); /* control */
        CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK);
        CHECK_EQ_U64(t, c, 0);
    }
}

static void t_accept_with_a_full_table_makes_no_call(ctest_t *t) {
    plis_t p;
    start_with(t, &p, PLIS_MAX_CONN);
    uint32_t c = 77;
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_AGAIN);
    CHECK_EQ_U64(t, c, 77);
    KIT_NOSEQ(t);
    for (uint32_t i = 0; i < PLIS_MAX_CONN; i++) {
        CHECK(t, plis_conn_open(&p, i));
    }
    CHECK_EQ_I64(t, plis_close_conn(&p, 2), PLIS_OK); /* control: room again */
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK);
    CHECK_EQ_U64(t, c, 2);
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_AGAIN);
    CHECK_EQ_U64(t, posix_listen_kit_count(K_ACCEPT), 1);
    CHECK_EQ_U64(t, posix_listen_kit_count(K_CLOSE), 1);
}

static void t_accept_arguments_and_state(ctest_t *t) {
    plis_t p;
    posix_listen_kit_reset();
    CHECK(t, plis_init(&p, &posix_listen_k_sys, &k_token));
    uint32_t c = 77;
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_ARG); /* not listening */
    KIT_NOSEQ(t);
    uint16_t port = 0;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
    K.nev = 0;
    CHECK_EQ_I64(t, plis_accept(NULL, &c), PLIS_ARG);
    CHECK_EQ_I64(t, plis_accept(&p, NULL), PLIS_ARG);
    KIT_NOSEQ(t);
    CHECK_EQ_U64(t, c, 77);
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK); /* control */
    CHECK_EQ_U64(t, c, 0);
}

/* ---- recv ---------------------------------------------------------------------------------------------- */

static void t_recv_returns_the_bytes_once(ctest_t *t) {
    plis_t p;
    start_with(t, &p, 2);
    KIT_SET(recv, 5, 3);
    K.next_byte = 0x41;
    unsigned char b[16];
    memset(b, 0, sizeof b);
    size_t n = 99;
    CHECK_EQ_I64(t, plis_recv(&p, 1, b, sizeof b, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_MEM(t, b, 5, "ABCDE", 5);
    CHECK_EQ_U64(t, b[5], 0);
    KIT_SEQ(t, K_RECV);
    CHECK_EQ_I64(t, K.ev[0].a, FD0 + 1);
    CHECK_EQ_I64(t, K.ev[0].b, 16);
    CHECK_EQ_I64(t, plis_recv(&p, 0, b, sizeof b, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 3);
    CHECK_EQ_I64(t, K.ev[1].a, FD0);
    CHECK_EQ_U64(t, posix_listen_kit_count(K_CLOSE), 0);
    CHECK_EQ_I64(t, K.bad_ctx, 0);
}

static void t_recv_zero_is_end_of_stream_and_stays_open(ctest_t *t) {
    plis_t p;
    start_with(t, &p, 1);
    KIT_SET(recv, 0);
    unsigned char b[8];
    size_t n = 99;
    CHECK_EQ_I64(t, plis_recv(&p, 0, b, sizeof b, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK(t, plis_conn_open(&p, 0));
    n = 99;
    CHECK_EQ_I64(t, plis_recv(&p, 0, b, sizeof b, &n), PLIS_OK); /* the seam is asked again */
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, posix_listen_kit_count(K_RECV), 2);
    CHECK_EQ_U64(t, posix_listen_kit_count(K_CLOSE), 0);
}

static void t_recv_again_and_net_leave_outputs_and_connection(ctest_t *t) {
    static const int64_t again[] = {EAGAIN, EINTR};
    static const int64_t net[] = {ECONNRESET, EIO, ETIMEDOUT, EBADF};
    plis_t p;
    start_with(t, &p, 1);
    unsigned char b[8];
    for (size_t i = 0; i < sizeof again / sizeof again[0]; i++) {
        int64_t v = -again[i];
        posix_listen_kit_set(&K.recv, &v, 1);
        size_t n = 99;
        CHECK_EQ_I64(t, plis_recv(&p, 0, b, sizeof b, &n), PLIS_AGAIN);
        CHECK_EQ_U64(t, n, 99);
    }
    for (size_t i = 0; i < sizeof net / sizeof net[0]; i++) {
        int64_t v = -net[i];
        posix_listen_kit_set(&K.recv, &v, 1);
        size_t n = 99;
        CHECK_EQ_I64(t, plis_recv(&p, 0, b, sizeof b, &n), PLIS_NET);
        CHECK_EQ_U64(t, n, 99);
        CHECK(t, plis_conn_open(&p, 0)); /* recv never closes */
    }
    CHECK_EQ_U64(t, posix_listen_kit_count(K_CLOSE), 0);
    KIT_SET(recv, 2); /* control */
    size_t n = 99;
    CHECK_EQ_I64(t, plis_recv(&p, 0, b, sizeof b, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 2);
}

static void t_recv_arguments(ctest_t *t) {
    plis_t p;
    start_with(t, &p, 1);
    unsigned char b[8];
    size_t n = 99;
    CHECK_EQ_I64(t, plis_recv(NULL, 0, b, sizeof b, &n), PLIS_ARG);
    CHECK_EQ_I64(t, plis_recv(&p, 0, NULL, sizeof b, &n), PLIS_ARG);
    CHECK_EQ_I64(t, plis_recv(&p, 0, b, 0, &n), PLIS_ARG);
    CHECK_EQ_I64(t, plis_recv(&p, 0, b, sizeof b, NULL), PLIS_ARG);
    CHECK_EQ_I64(t, plis_recv(&p, 1, b, sizeof b, &n), PLIS_ARG); /* a free slot */
    CHECK_EQ_I64(t, plis_recv(&p, PLIS_MAX_CONN, b, sizeof b, &n), PLIS_ARG);
    CHECK_EQ_I64(t, plis_recv(&p, 0xFFFFFFFFu, b, sizeof b, &n), PLIS_ARG);
    KIT_NOSEQ(t);
    CHECK_EQ_U64(t, n, 99);
    CHECK_EQ_I64(t, plis_recv(&p, 0, b, 1, &n), PLIS_OK); /* control: cap 1 is the smallest valid */
    CHECK_EQ_I64(t, K.ev[0].b, 1);
    CHECK_EQ_I64(t, plis_close_conn(&p, 0), PLIS_OK);
    CHECK_EQ_I64(t, plis_recv(&p, 0, b, sizeof b, &n), PLIS_ARG); /* closed handle */
    CHECK_EQ_U64(t, posix_listen_kit_count(K_RECV), 1);
}

/* ---- send ---------------------------------------------------------------------------------------------- */

static void t_send_short_counts_are_reported(ctest_t *t) {
    plis_t p;
    start_with(t, &p, 2);
    KIT_SET(send, 3, INT64_MAX);
    size_t n = 99;
    CHECK_EQ_I64(t, plis_send(&p, 1, "abcdefgh", 8, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 3);
    KIT_SEQ(t, K_SEND);
    CHECK_EQ_I64(t, K.ev[0].a, FD0 + 1);
    CHECK_EQ_I64(t, K.ev[0].b, 8);
    CHECK_EQ_I64(t, plis_send(&p, 1, "defgh", 5, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_I64(t, K.ev[1].b, 5);
    CHECK_EQ_MEM(t, K.sent, K.nsent, "abcdefgh", 8);
    CHECK_EQ_I64(t, plis_send(&p, 0, "z", 1, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_I64(t, K.ev[2].a, FD0);
    CHECK_EQ_U64(t, posix_listen_kit_count(K_CLOSE), 0);
    CHECK_EQ_I64(t, K.bad_ctx, 0);
}

static void t_send_again_and_net_leave_outputs_and_connection(ctest_t *t) {
    static const int64_t again[] = {-EAGAIN, -EINTR, 0};
    static const int64_t net[] = {-EPIPE, -ECONNRESET, -EIO, -EBADF};
    plis_t p;
    start_with(t, &p, 1);
    for (size_t i = 0; i < sizeof again / sizeof again[0]; i++) {
        posix_listen_kit_set(&K.send, &again[i], 1);
        size_t n = 99;
        CHECK_EQ_I64(t, plis_send(&p, 0, "abc", 3, &n), PLIS_AGAIN);
        CHECK_EQ_U64(t, n, 99);
    }
    for (size_t i = 0; i < sizeof net / sizeof net[0]; i++) {
        posix_listen_kit_set(&K.send, &net[i], 1);
        size_t n = 99;
        CHECK_EQ_I64(t, plis_send(&p, 0, "abc", 3, &n), PLIS_NET);
        CHECK_EQ_U64(t, n, 99);
        CHECK(t, plis_conn_open(&p, 0)); /* send never closes */
    }
    CHECK_EQ_U64(t, K.nsent, 0);
    CHECK_EQ_U64(t, posix_listen_kit_count(K_CLOSE), 0);
    KIT_SET(send, 3); /* control */
    size_t n = 99;
    CHECK_EQ_I64(t, plis_send(&p, 0, "abc", 3, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 3);
}

static void t_send_arguments(ctest_t *t) {
    plis_t p;
    start_with(t, &p, 1);
    size_t n = 99;
    CHECK_EQ_I64(t, plis_send(NULL, 0, "a", 1, &n), PLIS_ARG);
    CHECK_EQ_I64(t, plis_send(&p, 0, NULL, 1, &n), PLIS_ARG);
    CHECK_EQ_I64(t, plis_send(&p, 0, "a", 0, &n), PLIS_ARG);
    CHECK_EQ_I64(t, plis_send(&p, 0, "a", 1, NULL), PLIS_ARG);
    CHECK_EQ_I64(t, plis_send(&p, 1, "a", 1, &n), PLIS_ARG); /* a free slot */
    CHECK_EQ_I64(t, plis_send(&p, PLIS_MAX_CONN, "a", 1, &n), PLIS_ARG);
    CHECK_EQ_I64(t, plis_send(&p, 0xFFFFFFFFu, "a", 1, &n), PLIS_ARG);
    KIT_NOSEQ(t);
    CHECK_EQ_U64(t, n, 99);
    CHECK_EQ_I64(t, plis_send(&p, 0, "a", 1, &n), PLIS_OK); /* control */
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_I64(t, plis_close_conn(&p, 0), PLIS_OK);
    CHECK_EQ_I64(t, plis_send(&p, 0, "a", 1, &n), PLIS_ARG); /* closed handle */
    CHECK_EQ_U64(t, posix_listen_kit_count(K_SEND), 1);
}

/* ---- close_conn ---------------------------------------------------------------------------------------- */

static void t_close_conn_closes_once_and_frees_the_slot(ctest_t *t) {
    plis_t p;
    start_with(t, &p, 3);
    KIT_SET(close, -EIO); /* the close result is ignored */
    CHECK_EQ_I64(t, plis_close_conn(&p, 1), PLIS_OK);
    KIT_SEQ(t, K_CLOSE);
    CHECK_EQ_I64(t, K.ev[0].a, FD0 + 1);
    CHECK(t, plis_conn_open(&p, 0) && !plis_conn_open(&p, 1) && plis_conn_open(&p, 2));
    CHECK(t, plis_is_listening(&p)); /* the listener is unaffected */
    K.nev = 0;
    CHECK_EQ_I64(t, plis_close_conn(&p, 1), PLIS_ARG); /* already closed: no second close */
    CHECK_EQ_I64(t, plis_close_conn(&p, 3), PLIS_ARG); /* never accepted */
    CHECK_EQ_I64(t, plis_close_conn(&p, PLIS_MAX_CONN), PLIS_ARG);
    CHECK_EQ_I64(t, plis_close_conn(&p, 0xFFFFFFFFu), PLIS_ARG);
    CHECK_EQ_I64(t, plis_close_conn(NULL, 0), PLIS_ARG);
    KIT_NOSEQ(t);
    CHECK_EQ_I64(t, plis_close_conn(&p, 0), PLIS_OK); /* control: the others still close */
    CHECK_EQ_I64(t, plis_close_conn(&p, 2), PLIS_OK);
    CHECK_EQ_U64(t, posix_listen_kit_count(K_CLOSE), 2);
    CHECK_EQ_I64(t, K.ev[0].a, FD0);
    CHECK_EQ_I64(t, K.ev[1].a, FD0 + 2);
}

/* ---- wait ---------------------------------------------------------------------------------------------- */

static void t_wait_results_map_the_seam_answer(ctest_t *t) {
    static const struct {
        int64_t seam;
        plis_rc_t rc;
    } cases[] = {{1, PLIS_OK}, {3, PLIS_OK}, {0, PLIS_AGAIN}, {-EINTR, PLIS_AGAIN},
                 {-EAGAIN, PLIS_NET}, {-EBADF, PLIS_NET}, {-EINVAL, PLIS_NET}, {-ENOMEM, PLIS_NET}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        plis_t p;
        start_listening(t, &p);
        K.wait.v[0] = cases[i].seam;
        CHECK_EQ_I64(t, plis_wait(&p, 10), cases[i].rc);
        KIT_SEQ(t, K_WAIT);
        CHECK_EQ_I64(t, K.bad_ctx, 0);
        CHECK(t, plis_is_listening(&p) && !plis_conn_open(&p, 0));
    }
}

static void t_wait_arguments_make_no_seam_call(ctest_t *t) {
    plis_t p;
    posix_listen_kit_reset();
    CHECK_EQ_I64(t, plis_wait(NULL, 10), PLIS_ARG);
    CHECK(t, plis_init(&p, &posix_listen_k_sys, &k_token));
    CHECK_EQ_I64(t, plis_wait(&p, 10), PLIS_ARG); /* not listening */
    uint16_t port = 0;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
    K.nev = 0;
    CHECK_EQ_I64(t, plis_wait(&p, 10), PLIS_ARG); /* closed again */
    KIT_NOSEQ(t);
}

static void t_wait_lists_the_listener_then_the_open_connections_in_slot_order(ctest_t *t) {
    plis_t p;
    start_listening(t, &p);
    CHECK_EQ_I64(t, plis_wait(&p, 1), PLIS_OK);
    CHECK_EQ_U64(t, K.wait_n, 1);
    CHECK_EQ_I64(t, K.wait_fds[0], K_LFD);
    CHECK_EQ_I64(t, K.ev[0].a, 1);
    uint32_t c = 99;
    for (uint32_t i = 0; i < PLIS_MAX_CONN; i++) {
        CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK); /* fds 20..23 in slots 0..3 */
    }
    CHECK_EQ_I64(t, plis_close_conn(&p, 1), PLIS_OK); /* a hole in slot 1 */
    K.nev = 0;
    CHECK_EQ_I64(t, plis_wait(&p, 1), PLIS_OK);
    KIT_SEQ(t, K_WAIT);
    CHECK_EQ_U64(t, K.wait_n, 4);
    CHECK_EQ_I64(t, K.wait_fds[0], K_LFD);
    CHECK_EQ_I64(t, K.wait_fds[1], FD0);
    CHECK_EQ_I64(t, K.wait_fds[2], FD0 + 2);
    CHECK_EQ_I64(t, K.wait_fds[3], FD0 + 3);
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK); /* the freed slot is reused: fd 24 in slot 1 */
    K.nev = 0;
    CHECK_EQ_I64(t, plis_wait(&p, 1), PLIS_OK);
    CHECK_EQ_U64(t, K.wait_n, 5);
    CHECK_EQ_I64(t, K.wait_fds[2], FD0 + 4);
    CHECK_EQ_I64(t, K.wait_fds[4], FD0 + 3);
}

static void t_wait_passes_the_timeout_through_and_changes_nothing(ctest_t *t) {
    static const uint32_t ms[] = {0u, 1u, 50u, 123456u, 0xFFFFFFFFu};
    plis_t p;
    start_with(t, &p, 2);
    for (size_t i = 0; i < sizeof ms / sizeof ms[0]; i++) {
        K.nev = 0;
        CHECK_EQ_I64(t, plis_wait(&p, ms[i]), PLIS_OK);
        KIT_SEQ(t, K_WAIT);
        CHECK_EQ_I64(t, K.ev[0].b, (int64_t)ms[i]);
    }
    K.nev = 0;
    CHECK(t, plis_is_listening(&p) && plis_conn_open(&p, 0) && plis_conn_open(&p, 1) && !plis_conn_open(&p, 2));
    CHECK_EQ_U64(t, posix_listen_kit_count(K_CLOSE) + posix_listen_kit_count(K_ACCEPT) + posix_listen_kit_count(K_RECV) + posix_listen_kit_count(K_SEND), 0);
}

CTEST_SUITE("posix_listen_conn",
    {"accept_fills_the_lowest_free_slot", t_accept_fills_the_lowest_free_slot},
    {"accept_again_cases", t_accept_again_cases},
    {"accept_failure_is_net", t_accept_failure_is_net},
    {"accept_with_a_full_table_makes_no_call", t_accept_with_a_full_table_makes_no_call},
    {"accept_arguments_and_state", t_accept_arguments_and_state},
    {"recv_returns_the_bytes_once", t_recv_returns_the_bytes_once},
    {"recv_zero_is_end_of_stream_and_stays_open", t_recv_zero_is_end_of_stream_and_stays_open},
    {"recv_again_and_net_leave_outputs_and_connection", t_recv_again_and_net_leave_outputs_and_connection},
    {"recv_arguments", t_recv_arguments},
    {"send_short_counts_are_reported", t_send_short_counts_are_reported},
    {"send_again_and_net_leave_outputs_and_connection", t_send_again_and_net_leave_outputs_and_connection},
    {"send_arguments", t_send_arguments},
    {"close_conn_closes_once_and_frees_the_slot", t_close_conn_closes_once_and_frees_the_slot},
    {"wait_results_map_the_seam_answer", t_wait_results_map_the_seam_answer},
    {"wait_arguments_make_no_seam_call", t_wait_arguments_make_no_seam_call},
    {"wait_lists_the_listener_then_the_open_connections_in_slot_order",
     t_wait_lists_the_listener_then_the_open_connections_in_slot_order},
    {"wait_passes_the_timeout_through_and_changes_nothing", t_wait_passes_the_timeout_through_and_changes_nothing})

/* posix_listen: plis_wait_conn over a scripted seam. Public header only. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "lib/io/posix_listen/tests/kit.h"

#define FD0 20

static void start_with(ctest_t *t, plis_t *p, uint32_t n) {
    posix_listen_kit_reset();
    CHECK(t, plis_init(p, &posix_listen_k_sys, &k_token));
    uint16_t port = 0;
    CHECK_EQ_I64(t, plis_listen(p, &port), PLIS_OK);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t c = 99;
        CHECK_EQ_I64(t, plis_accept(p, &c), PLIS_OK);
    }
    K.nev = 0;
}

static void t_wait_conn_results_map_the_seam_answer(ctest_t *t) {
    static const struct {
        int64_t seam;
        plis_rc_t rc;
    } cases[] = {{1, PLIS_OK}, {0, PLIS_AGAIN}, {-EINTR, PLIS_AGAIN}, {-EAGAIN, PLIS_NET},
                 {-EBADF, PLIS_NET}, {-EINVAL, PLIS_NET}, {-ENOMEM, PLIS_NET}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        plis_t p;
        start_with(t, &p, 1);
        K.waitfd.v[0] = cases[i].seam;
        CHECK_EQ_I64(t, plis_wait_conn(&p, 0, PLIS_READABLE, 10), cases[i].rc);
        KIT_SEQ(t, K_WAITFD);
        CHECK_EQ_I64(t, K.bad_ctx, 0);
        CHECK(t, plis_is_listening(&p) && plis_conn_open(&p, 0));
    }
}

static void t_wait_conn_arguments_make_no_seam_call(ctest_t *t) {
    plis_t p;
    posix_listen_kit_reset();
    CHECK_EQ_I64(t, plis_wait_conn(NULL, 0, PLIS_READABLE, 10), PLIS_ARG);
    CHECK(t, plis_init(&p, &posix_listen_k_sys, &k_token));
    CHECK_EQ_I64(t, plis_wait_conn(&p, 0, PLIS_READABLE, 10), PLIS_ARG);
    start_with(t, &p, 1);
    CHECK_EQ_I64(t, plis_wait_conn(&p, 1, PLIS_READABLE, 10), PLIS_ARG);
    CHECK_EQ_I64(t, plis_wait_conn(&p, PLIS_MAX_CONN, PLIS_READABLE, 10), PLIS_ARG);
    CHECK_EQ_I64(t, plis_wait_conn(&p, 0xFFFFFFFFu, PLIS_WRITABLE, 10), PLIS_ARG);
    CHECK_EQ_I64(t, plis_wait_conn(&p, 0, (plis_want_t)0, 10), PLIS_ARG);
    CHECK_EQ_I64(t, plis_wait_conn(&p, 0, (plis_want_t)3, 10), PLIS_ARG);
    CHECK_EQ_I64(t, plis_wait_conn(&p, 0, (plis_want_t)4, 10), PLIS_ARG);
    KIT_NOSEQ(t);
    CHECK_EQ_I64(t, plis_close_conn(&p, 0), PLIS_OK);
    K.nev = 0;
    CHECK_EQ_I64(t, plis_wait_conn(&p, 0, PLIS_READABLE, 10), PLIS_ARG);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
    K.nev = 0;
    CHECK_EQ_I64(t, plis_wait_conn(&p, 0, PLIS_READABLE, 10), PLIS_ARG);
    KIT_NOSEQ(t);
}

static void t_wait_conn_passes_the_fd_of_that_connection_only(ctest_t *t) {
    plis_t p;
    start_with(t, &p, 3);
    CHECK_EQ_I64(t, plis_close_conn(&p, 1), PLIS_OK);
    K.nev = 0;
    CHECK_EQ_I64(t, plis_wait_conn(&p, 0, PLIS_READABLE, 5), PLIS_OK);
    CHECK_EQ_I64(t, plis_wait_conn(&p, 2, PLIS_READABLE, 5), PLIS_OK);
    KIT_SEQ(t, K_WAITFD, K_WAITFD);
    CHECK_EQ_I64(t, K.ev[0].a, FD0);
    CHECK_EQ_I64(t, K.ev[1].a, FD0 + 2);
    CHECK_EQ_U64(t, posix_listen_kit_count(K_WAIT), 0);
}

static void t_wait_conn_passes_the_want_through(ctest_t *t) {
    plis_t p;
    start_with(t, &p, 1);
    CHECK_EQ_I64(t, plis_wait_conn(&p, 0, PLIS_READABLE, 5), PLIS_OK);
    CHECK_EQ_I64(t, K.waitfd_write, 0);
    CHECK_EQ_I64(t, plis_wait_conn(&p, 0, PLIS_WRITABLE, 5), PLIS_OK);
    CHECK_EQ_I64(t, K.waitfd_write, 1);
    CHECK_EQ_I64(t, plis_wait_conn(&p, 0, PLIS_READABLE, 5), PLIS_OK);
    CHECK_EQ_I64(t, K.waitfd_write, 0);
}

static void t_wait_conn_passes_the_timeout_through_and_changes_nothing(ctest_t *t) {
    static const uint32_t ms[] = {0u, 1u, 50u, 123456u, 0xFFFFFFFFu};
    plis_t p;
    start_with(t, &p, 2);
    for (size_t i = 0; i < sizeof ms / sizeof ms[0]; i++) {
        K.nev = 0;
        CHECK_EQ_I64(t, plis_wait_conn(&p, 1, PLIS_WRITABLE, ms[i]), PLIS_OK);
        KIT_SEQ(t, K_WAITFD);
        CHECK_EQ_I64(t, K.ev[0].b, (int64_t)ms[i]);
    }
    K.nev = 0;
    CHECK(t, plis_is_listening(&p) && plis_conn_open(&p, 0) && plis_conn_open(&p, 1) && !plis_conn_open(&p, 2));
    CHECK_EQ_U64(t, posix_listen_kit_count(K_CLOSE) + posix_listen_kit_count(K_ACCEPT) + posix_listen_kit_count(K_RECV) + posix_listen_kit_count(K_SEND), 0);
}

CTEST_SUITE("posix_listen_waitconn",
    {"wait_conn_results_map_the_seam_answer", t_wait_conn_results_map_the_seam_answer},
    {"wait_conn_arguments_make_no_seam_call", t_wait_conn_arguments_make_no_seam_call},
    {"wait_conn_passes_the_fd_of_that_connection_only", t_wait_conn_passes_the_fd_of_that_connection_only},
    {"wait_conn_passes_the_want_through", t_wait_conn_passes_the_want_through},
    {"wait_conn_passes_the_timeout_through_and_changes_nothing",
     t_wait_conn_passes_the_timeout_through_and_changes_nothing})

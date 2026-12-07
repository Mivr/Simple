/* posix_listen: plis_wait_some over a scripted seam. Public header only. */
#include <errno.h>

#include "ctest/ctest.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "lib/io/posix_listen/tests/kit.h"

enum { FIRST_FD = 20, TIMEOUT_MS = 17, ALL_SLOTS = (1u << PLIS_MAX_CONN) - 1u };

static void start_with(ctest_t *t, plis_t *p, uint32_t count) {
    posix_listen_kit_reset();
    CHECK(t, plis_init(p, &posix_listen_k_sys, &k_token));
    uint16_t port = 0;
    CHECK_EQ_I64(t, plis_listen(p, &port), PLIS_OK);
    for (uint32_t slot = 0; slot < count; slot++) {
        uint32_t conn = 99;
        CHECK_EQ_I64(t, plis_accept(p, &conn), PLIS_OK);
    }
    K.nev = 0;
}

static void expect_one_wait(ctest_t *t, size_t count) {
    KIT_SEQ(t, K_WAIT);
    CHECK_EQ_I64(t, K.ev[posix_listen_kit_nth(K_WAIT, 0)].a, (int64_t)count);
    CHECK_EQ_I64(t, K.ev[posix_listen_kit_nth(K_WAIT, 0)].b, TIMEOUT_MS);
    CHECK_EQ_I64(t, K.bad_ctx, 0);
}

static void t_wait_some_watches_only_the_chosen(ctest_t *t) {
    plis_t p;
    start_with(t, &p, 3);
    CHECK_EQ_I64(t, plis_wait_some(&p, PLIS_WATCH_LISTENER | 1u | 4u, TIMEOUT_MS), PLIS_OK);
    expect_one_wait(t, 3);
    CHECK_EQ_I64(t, K.wait_fds[0], K_LFD);
    CHECK_EQ_I64(t, K.wait_fds[1], FIRST_FD);
    CHECK_EQ_I64(t, K.wait_fds[2], FIRST_FD + 2);
    start_with(t, &p, 3);
    CHECK_EQ_I64(t, plis_wait_some(&p, 2u, TIMEOUT_MS), PLIS_OK);
    expect_one_wait(t, 1);
    CHECK_EQ_I64(t, K.wait_fds[0], FIRST_FD + 1);
    start_with(t, &p, 3);
    CHECK_EQ_I64(t, plis_wait_some(&p, PLIS_WATCH_LISTENER, TIMEOUT_MS), PLIS_OK);
    expect_one_wait(t, 1);
    CHECK_EQ_I64(t, K.wait_fds[0], K_LFD);
}

static void t_wait_some_maps_the_seam_answer_as_plis_wait_does(ctest_t *t) {
    static const struct {
        int64_t seam;
        plis_rc_t rc;
    } cases[] = {{1, PLIS_OK}, {3, PLIS_OK}, {0, PLIS_AGAIN}, {-EINTR, PLIS_AGAIN}, {-EAGAIN, PLIS_NET},
                 {-EBADF, PLIS_NET}, {-EINVAL, PLIS_NET}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        plis_t p;
        start_with(t, &p, 1);
        K.wait.v[0] = cases[index].seam;
        CHECK_EQ_I64(t, plis_wait_some(&p, PLIS_WATCH_LISTENER, TIMEOUT_MS), cases[index].rc);
        expect_one_wait(t, 1);
        CHECK(t, plis_is_listening(&p) && plis_conn_open(&p, 0));
    }
}

static void t_wait_some_with_nothing_sleeps_the_timeout(ctest_t *t) {
    plis_t p;
    start_with(t, &p, 2);
    K.wait.v[0] = 0;
    CHECK_EQ_I64(t, plis_wait_some(&p, 0u, TIMEOUT_MS), PLIS_AGAIN);
    expect_one_wait(t, 0);
    start_with(t, &p, 0);
    K.wait.v[0] = 0;
    CHECK_EQ_I64(t, plis_wait_some(&p, ALL_SLOTS, TIMEOUT_MS), PLIS_AGAIN);
    expect_one_wait(t, 0);
}

static void t_wait_some_ignores_the_bit_of_a_free_slot(ctest_t *t) {
    plis_t p;
    start_with(t, &p, 1);
    CHECK_EQ_I64(t, plis_wait_some(&p, ALL_SLOTS, TIMEOUT_MS), PLIS_OK);
    expect_one_wait(t, 1);
    CHECK_EQ_I64(t, K.wait_fds[0], FIRST_FD);
    CHECK_EQ_I64(t, plis_close_conn(&p, 0), PLIS_OK);
    K.nev = 0;
    CHECK_EQ_I64(t, plis_wait_some(&p, ALL_SLOTS | PLIS_WATCH_LISTENER, TIMEOUT_MS), PLIS_OK);
    expect_one_wait(t, 1);
    CHECK_EQ_I64(t, K.wait_fds[0], K_LFD);
}

static void t_wait_some_checks_its_arguments(ctest_t *t) {
    plis_t p;
    posix_listen_kit_reset();
    CHECK_EQ_I64(t, plis_wait_some(NULL, PLIS_WATCH_LISTENER, TIMEOUT_MS), PLIS_ARG);
    CHECK(t, plis_init(&p, &posix_listen_k_sys, &k_token));
    CHECK_EQ_I64(t, plis_wait_some(&p, PLIS_WATCH_LISTENER, TIMEOUT_MS), PLIS_ARG);
    start_with(t, &p, 1);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
    K.nev = 0;
    CHECK_EQ_I64(t, plis_wait_some(&p, ALL_SLOTS | PLIS_WATCH_LISTENER, TIMEOUT_MS), PLIS_ARG);
    KIT_NOSEQ(t);
}

CTEST_SUITE("posix_listen_wait_some",
    {"wait_some_watches_only_the_chosen", t_wait_some_watches_only_the_chosen},
    {"wait_some_maps_the_seam_answer_as_plis_wait_does", t_wait_some_maps_the_seam_answer_as_plis_wait_does},
    {"wait_some_with_nothing_sleeps_the_timeout", t_wait_some_with_nothing_sleeps_the_timeout},
    {"wait_some_ignores_the_bit_of_a_free_slot", t_wait_some_ignores_the_bit_of_a_free_slot},
    {"wait_some_checks_its_arguments", t_wait_some_checks_its_arguments})

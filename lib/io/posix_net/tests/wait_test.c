/* posix_net: pnet_wait over a scripted seam with virtual time. Public header only. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_net/posix_net.h"
#include "lib/io/posix_net/tests/kit.h"

#define POLL_MAX_MS 2147483647
#define DEAD(ms) (K_T0 + (uint64_t)(ms))

static pnet_t P;
static unsigned char g_buf[16];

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

static void t_ready_in_and_out_poll_the_time_left(ctest_t *t) {
    start_open(t);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, DEAD(500)), PNET_OK);
    KIT_SEQ(t, K_NOW, K_POLL);
    CHECK_EQ_I64(t, K.ev[1].a, K_FD);
    CHECK_EQ_I64(t, K.ev[1].b, PNET_POLL_IN);
    CHECK_EQ_I64(t, K.ev[1].c, 500);
    K.nev = 0;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_OUT, DEAD(37)), PNET_OK);
    KIT_SEQ(t, K_NOW, K_POLL);
    CHECK_EQ_I64(t, K.ev[1].b, PNET_POLL_OUT);
    CHECK_EQ_I64(t, K.ev[1].c, 37);
    CHECK_EQ_U64(t, K.bad_ctx, 0);
}

static void t_any_positive_poll_result_is_ready(ctest_t *t) {
    start_open(t);
    KIT_SET(poll, 2, INT64_MAX, 1);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, DEAD(10)), PNET_OK);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_OUT, DEAD(10)), PNET_OK);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, PORTS_NO_DEADLINE), PNET_OK);
    CHECK_EQ_U64(t, posix_net_kit_count(K_POLL), 3);
}

static void t_no_deadline_polls_forever_and_reads_no_clock(ctest_t *t) {
    start_open(t);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, PORTS_NO_DEADLINE), PNET_OK);
    KIT_SEQ(t, K_POLL);
    CHECK_EQ_I64(t, K.ev[0].a, K_FD);
    CHECK_EQ_I64(t, K.ev[0].b, PNET_POLL_IN);
    CHECK_EQ_I64(t, K.ev[0].c, -1);
    K.nev = 0;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_OUT, PORTS_NO_DEADLINE), PNET_OK);
    KIT_SEQ(t, K_POLL);
    CHECK_EQ_I64(t, K.ev[0].b, PNET_POLL_OUT);
    CHECK_EQ_I64(t, K.ev[0].c, -1);
}

static void t_poll_zero_is_a_timeout_without_a_second_clock_read(ctest_t *t) {
    start_open(t);
    KIT_SET(poll, 0);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, DEAD(80)), PNET_E_TIMEOUT);
    KIT_SEQ(t, K_NOW, K_POLL);
    CHECK_EQ_I64(t, K.ev[1].c, 80);
    CHECK_EQ_U64(t, K.t, DEAD(80));
    start_open(t);
    KIT_SET(poll, 0);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_OUT, PORTS_NO_DEADLINE), PNET_E_TIMEOUT); /* a poll that gives up */
    KIT_SEQ(t, K_POLL);
}

static void t_passed_or_equal_deadline_means_no_poll(ctest_t *t) {
    start_open(t);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, K_T0), PNET_E_TIMEOUT); /* deadline == now */
    KIT_SEQ(t, K_NOW);
    K.nev = 0;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_OUT, K_T0 - 1u), PNET_E_TIMEOUT);
    KIT_SEQ(t, K_NOW);
    K.nev = 0;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, 1u), PNET_E_TIMEOUT);
    KIT_SEQ(t, K_NOW);
    K.nev = 0;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, K_T0 + 1u), PNET_OK); /* one ms left is still a poll */
    KIT_SEQ(t, K_NOW, K_POLL);
    CHECK_EQ_I64(t, K.ev[1].c, 1);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 0);
}

static void t_timeout_is_the_time_left_clamped_to_the_poll_maximum(ctest_t *t) {
    start_open(t);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, K_T0 + (uint64_t)POLL_MAX_MS - 1u), PNET_OK);
    CHECK_EQ_I64(t, K.ev[1].c, POLL_MAX_MS - 1);
    K.nev = 0;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, K_T0 + (uint64_t)POLL_MAX_MS), PNET_OK);
    CHECK_EQ_I64(t, K.ev[1].c, POLL_MAX_MS);
    K.nev = 0;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, K_T0 + (uint64_t)POLL_MAX_MS + 1u), PNET_OK);
    CHECK_EQ_I64(t, K.ev[1].c, POLL_MAX_MS);
    K.nev = 0;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_OUT, UINT64_MAX), PNET_OK);
    KIT_SEQ(t, K_NOW, K_POLL);
    CHECK_EQ_I64(t, K.ev[1].c, POLL_MAX_MS);
}

static void t_eintr_restarts_with_the_time_left(ctest_t *t) {
    start_open(t);
    KIT_SET(poll, -EINTR, -EINTR, 1);
    K.poll_adv[0] = 10;
    K.poll_adv[1] = 20;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, DEAD(100)), PNET_OK);
    KIT_SEQ(t, K_NOW, K_POLL, K_NOW, K_POLL, K_NOW, K_POLL);
    CHECK_EQ_I64(t, K.ev[1].c, 100);
    CHECK_EQ_I64(t, K.ev[3].c, 90);
    CHECK_EQ_I64(t, K.ev[5].c, 70);
    CHECK_EQ_I64(t, K.ev[5].b, PNET_POLL_IN);
    CHECK_EQ_I64(t, K.ev[5].a, K_FD);
}

static void t_eintr_without_a_deadline_polls_again_forever(ctest_t *t) {
    start_open(t);
    KIT_SET(poll, -EINTR, -EINTR, 1);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_OUT, PORTS_NO_DEADLINE), PNET_OK);
    KIT_SEQ(t, K_POLL, K_POLL, K_POLL);
    CHECK_EQ_I64(t, K.ev[2].c, -1);
}

static void t_eintr_then_a_passed_deadline_or_timeout_ends_the_wait(ctest_t *t) {
    start_open(t);
    KIT_SET(poll, -EINTR, 1);
    K.poll_adv[0] = 100;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, DEAD(100)), PNET_E_TIMEOUT); /* expired during the EINTR */
    KIT_SEQ(t, K_NOW, K_POLL, K_NOW);
    start_open(t);
    KIT_SET(poll, -EINTR, 0);
    K.poll_adv[0] = 30;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, DEAD(100)), PNET_E_TIMEOUT);
    KIT_SEQ(t, K_NOW, K_POLL, K_NOW, K_POLL);
    CHECK_EQ_I64(t, K.ev[3].c, 70);
    start_open(t);
    KIT_SET(poll, -EINTR, -EBADF);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, DEAD(100)), PNET_E_NET);
    KIT_SEQ(t, K_NOW, K_POLL, K_NOW, K_POLL);
}

static void t_other_poll_errors_are_net_and_do_not_close(ctest_t *t) {
    start_open(t);
    KIT_SET(poll, -EBADF);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, DEAD(100)), PNET_E_NET);
    KIT_SEQ(t, K_NOW, K_POLL);
    start_open(t);
    KIT_SET(poll, -ETIMEDOUT); /* an OS error, not our deadline */
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_OUT, PORTS_NO_DEADLINE), PNET_E_NET);
    KIT_SEQ(t, K_POLL);
    start_open(t);
    KIT_SET(poll, -ENOMEM);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_OUT, DEAD(5)), PNET_E_NET);
    CHECK(t, pnet_is_open(&P));
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 0);
}

static void t_events_must_be_exactly_in_or_out(ctest_t *t) {
    start_open(t);
    CHECK_EQ_I64(t, pnet_wait(&P, 0u, DEAD(100)), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN | PNET_POLL_OUT, DEAD(100)), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_wait(&P, 4u, DEAD(100)), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN | 4u, DEAD(100)), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_OUT | 0x80000000u, PORTS_NO_DEADLINE), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_wait(&P, ~0u, 0), PNET_E_ARG);
    KIT_NOSEQ(t);
    CHECK(t, pnet_is_open(&P));
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, DEAD(100)), PNET_OK); /* the connection is unharmed */
    KIT_SEQ(t, K_NOW, K_POLL);
}

static void t_null_closed_and_bad_events_order(ctest_t *t) {
    start_closed(t);
    CHECK_EQ_I64(t, pnet_wait(NULL, PNET_POLL_IN, DEAD(100)), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_wait(NULL, 0u, DEAD(100)), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, DEAD(100)), PNET_E_CLOSED);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_OUT, PORTS_NO_DEADLINE), PNET_E_CLOSED);
    CHECK_EQ_I64(t, pnet_wait(&P, 0u, DEAD(100)), PNET_E_ARG); /* arguments are checked before the state */
    CHECK_EQ_I64(t, pnet_wait(&P, 3u, DEAD(100)), PNET_E_ARG);
    KIT_NOSEQ(t);
}

static void t_closed_after_close_and_after_failed_connect(ctest_t *t) {
    start_open(t);
    CHECK_EQ_I64(t, pnet_close(&P), PNET_OK);
    K.nev = 0;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, DEAD(100)), PNET_E_CLOSED);
    KIT_NOSEQ(t);
    start_closed(t);
    KIT_SET(sock, -EMFILE);
    CHECK_EQ_I64(t, pnet_connect(&P, kit_str("h"), 80, PORTS_NO_DEADLINE), PNET_E_NET);
    K.nev = 0;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_OUT, PORTS_NO_DEADLINE), PNET_E_CLOSED);
    KIT_NOSEQ(t);
    start_open(t);
    CHECK_EQ_I64(t, pnet_close(&P), PNET_OK);
    CHECK_EQ_I64(t, pnet_connect(&P, kit_str("h"), 80, PORTS_NO_DEADLINE), PNET_OK);
    K.nev = 0;
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, PORTS_NO_DEADLINE), PNET_OK); /* reconnected: open again */
    KIT_SEQ(t, K_POLL);
}

static void t_wait_changes_nothing_and_io_still_works(ctest_t *t) {
    start_open(t);
    KIT_SET(poll, 0, 1);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, DEAD(50)), PNET_E_TIMEOUT);
    CHECK(t, pnet_is_open(&P));
    CHECK_EQ_I64(t, pnet_fd(&P), K_FD);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, PORTS_NO_DEADLINE), PNET_OK);
    CHECK_EQ_U64(t, posix_net_kit_count(K_SEND) + posix_net_kit_count(K_RECV) + posix_net_kit_count(K_CLOSE), 0);
    size_t n = 0;
    KIT_SET(recv, 4);
    CHECK_EQ_I64(t, pnet_recv(&P, g_buf, sizeof g_buf, &n, PORTS_NO_DEADLINE), PNET_OK);
    CHECK_EQ_U64(t, n, 4);
    pnet_t other;
    CHECK(t, pnet_init(&other, &k_sys, &k_token));
    CHECK_EQ_I64(t, pnet_wait(&other, PNET_POLL_IN, 0), PNET_E_CLOSED); /* independent objects */
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, 0), PNET_OK);
}

CTEST_SUITE("posix_net_wait",
    {"ready_in_and_out_poll_the_time_left", t_ready_in_and_out_poll_the_time_left},
    {"any_positive_poll_result_is_ready", t_any_positive_poll_result_is_ready},
    {"no_deadline_polls_forever_and_reads_no_clock", t_no_deadline_polls_forever_and_reads_no_clock},
    {"poll_zero_is_a_timeout_without_a_second_clock_read", t_poll_zero_is_a_timeout_without_a_second_clock_read},
    {"passed_or_equal_deadline_means_no_poll", t_passed_or_equal_deadline_means_no_poll},
    {"timeout_is_the_time_left_clamped_to_the_poll_maximum", t_timeout_is_the_time_left_clamped_to_the_poll_maximum},
    {"eintr_restarts_with_the_time_left", t_eintr_restarts_with_the_time_left},
    {"eintr_without_a_deadline_polls_again_forever", t_eintr_without_a_deadline_polls_again_forever},
    {"eintr_then_a_passed_deadline_or_timeout_ends_the_wait", t_eintr_then_a_passed_deadline_or_timeout_ends_the_wait},
    {"other_poll_errors_are_net_and_do_not_close", t_other_poll_errors_are_net_and_do_not_close},
    {"events_must_be_exactly_in_or_out", t_events_must_be_exactly_in_or_out},
    {"null_closed_and_bad_events_order", t_null_closed_and_bad_events_order},
    {"closed_after_close_and_after_failed_connect", t_closed_after_close_and_after_failed_connect},
    {"wait_changes_nothing_and_io_still_works", t_wait_changes_nothing_and_io_still_works})

/* posix_net: init, connect and close over a scripted seam with virtual time. Public header only. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_net/posix_net.h"
#include "lib/io/posix_net/tests/kit.h"

static pnet_t P;

static void start(ctest_t *t) {
    posix_net_kit_reset();
    memset(&P, 0x5a, sizeof P);
    CHECK(t, pnet_init(&P, &k_sys, &k_token));
}

static pnet_rc_t conn(const char *host, uint64_t deadline) {
    return pnet_connect(&P, kit_str(host), K_TOKEN_PORT, deadline);
}

static void t_init_validates_and_makes_no_seam_call(ctest_t *t) {
    posix_net_kit_reset();
    pnet_t p;
    memset(&p, 0x77, sizeof p);
    static pnet_sys_t h[9];
    for (size_t i = 0; i < 9; i++) {
        h[i] = k_sys;
    }
    h[0].resolve = NULL;
    h[1].socket = NULL;
    h[2].connect = NULL;
    h[3].so_error = NULL;
    h[4].poll = NULL;
    h[5].send = NULL;
    h[6].recv = NULL;
    h[7].close = NULL;
    h[8].now_ms = NULL;
    CHECK(t, !pnet_init(NULL, &k_sys, &k_token));
    CHECK(t, !pnet_init(&p, NULL, &k_token));
    for (size_t i = 0; i < 9; i++) {
        CHECK(t, !pnet_init(&p, &h[i], &k_token));
    }
    CHECK(t, !pnet_init_real(NULL));
    CHECK_EQ_U64(t, ((unsigned char *)&p)[0], 0x77); /* untouched on failure */
    CHECK(t, pnet_init(&p, &k_sys, &k_token));
    CHECK(t, pnet_init(&p, &k_sys, NULL)); /* a NULL context is fine */
    CHECK(t, pnet_init_real(&p));
    CHECK(t, sizeof(pnet_t) <= 64u);
    KIT_NOSEQ(t);
}

static void t_fresh_object_is_not_open(ctest_t *t) {
    start(t);
    CHECK(t, !pnet_is_open(&P));
    CHECK(t, !pnet_is_open(NULL));
    CHECK_EQ_I64(t, pnet_fd(&P), -1);
    CHECK_EQ_I64(t, pnet_fd(NULL), -1);
    KIT_NOSEQ(t);
}

static void t_bad_arguments_are_arg_errors_without_a_seam_call(ctest_t *t) {
    start(t);
    char big[PNET_HOST_MAX + 2u];
    memset(big, 'a', sizeof big);
    CHECK_EQ_I64(t, pnet_connect(NULL, kit_str("h"), 80, 0), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_connect(&P, (core_str_t){NULL, 3}, 80, 0), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_connect(&P, (core_str_t){"h", 0}, 80, 0), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_connect(&P, (core_str_t){big, PNET_HOST_MAX + 1u}, 80, 0), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_connect(&P, (core_str_t){"a\0b", 3}, 80, 0), PNET_E_ARG);
    CHECK_EQ_I64(t, pnet_connect(&P, kit_str("h"), 0, 0), PNET_E_ARG);
    CHECK(t, !pnet_is_open(&P));
    KIT_NOSEQ(t);
}

static void t_host_is_copied_exactly_and_nul_terminated(ctest_t *t) {
    start(t);
    static char big[PNET_HOST_MAX + 2u];
    memset(big, 'z', sizeof big);
    CHECK_EQ_I64(t, pnet_connect(&P, (core_str_t){big, PNET_HOST_MAX}, 80, 0), PNET_OK); /* the longest host */
    CHECK_EQ_U64(t, strlen(K.host), PNET_HOST_MAX);
    CHECK(t, memcmp(K.host, big, PNET_HOST_MAX) == 0);
    CHECK_EQ_U64(t, K.ev[0].a, PNET_ADDR_MAX); /* resolve is offered PNET_ADDR_MAX slots */
    CHECK_EQ_I64(t, pnet_close(&P), PNET_OK);
    CHECK_EQ_I64(t, pnet_connect(&P, (core_str_t){"abcdef", 3}, 80, 0), PNET_OK); /* only len bytes */
    CHECK_EQ_STR(t, K.host, "abc");
}

static void t_immediate_connect_without_deadline(ctest_t *t) {
    start(t);
    CHECK_EQ_I64(t, conn("127.0.0.1", PORTS_NO_DEADLINE), PNET_OK);
    CHECK(t, pnet_is_open(&P));
    CHECK_EQ_I64(t, pnet_fd(&P), K_FD);
    KIT_SEQ(t, K_RESOLVE, K_SOCKET, K_CONNECT);
    CHECK_EQ_I64(t, K.ev[1].a, PNET_V4);
    CHECK_EQ_I64(t, K.ev[2].a, K_FD);
    CHECK_EQ_I64(t, K.ev[2].b, K_TOKEN_PORT);
    CHECK(t, memcmp(&K.conn_addr[0], &K.addrs[0], sizeof K.addrs[0]) == 0);
    CHECK_EQ_I64(t, K.bad_ctx, 0);
}

static void t_immediate_connect_with_deadline_reads_the_clock_once(ctest_t *t) {
    start(t);
    CHECK_EQ_I64(t, conn("127.0.0.1", K_T0 + 5000u), PNET_OK);
    KIT_SEQ(t, K_NOW, K_RESOLVE, K_SOCKET, K_CONNECT);
    CHECK(t, pnet_is_open(&P));
}

static void t_passed_deadline_times_out_without_network_activity(ctest_t *t) {
    start(t);
    CHECK_EQ_I64(t, conn("127.0.0.1", K_T0), PNET_E_TIMEOUT); /* now >= deadline */
    KIT_SEQ(t, K_NOW);
    CHECK(t, !pnet_is_open(&P));
    posix_net_kit_reset();
    CHECK(t, pnet_init(&P, &k_sys, &k_token));
    CHECK_EQ_I64(t, conn("127.0.0.1", K_T0 - 1u), PNET_E_TIMEOUT);
    CHECK_EQ_I64(t, conn("127.0.0.1", 1), PNET_E_TIMEOUT);
    KIT_SEQ(t, K_NOW, K_NOW);
    CHECK_EQ_I64(t, conn("127.0.0.1", K_T0 + 1u), PNET_OK); /* one ms ahead is not passed */
}

static void t_einprogress_then_writable_then_so_error_ok(ctest_t *t) {
    start(t);
    KIT_SET(conn, -EINPROGRESS);
    CHECK_EQ_I64(t, conn("127.0.0.1", K_T0 + 300u), PNET_OK);
    KIT_SEQ(t, K_NOW, K_RESOLVE, K_SOCKET, K_CONNECT, K_NOW, K_POLL, K_SOERR);
    size_t p = kit_nth(K_POLL, 0);
    CHECK_EQ_I64(t, K.ev[p].a, K_FD);
    CHECK_EQ_I64(t, K.ev[p].b, PNET_POLL_OUT);
    CHECK_EQ_I64(t, K.ev[p].c, 300);
    CHECK_EQ_I64(t, K.ev[kit_nth(K_SOERR, 0)].a, K_FD);
    CHECK(t, pnet_is_open(&P));
    CHECK_EQ_I64(t, pnet_fd(&P), K_FD);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 0);
}

static void t_no_deadline_polls_forever(ctest_t *t) {
    start(t);
    KIT_SET(conn, -EINPROGRESS);
    CHECK_EQ_I64(t, conn("127.0.0.1", PORTS_NO_DEADLINE), PNET_OK);
    KIT_SEQ(t, K_RESOLVE, K_SOCKET, K_CONNECT, K_POLL, K_SOERR);
    CHECK_EQ_I64(t, K.ev[3].c, -1);
}

static void t_huge_remaining_time_is_capped_for_poll(ctest_t *t) {
    start(t);
    KIT_SET(conn, -EINPROGRESS);
    CHECK_EQ_I64(t, conn("127.0.0.1", K_T0 + 10000000000ull), PNET_OK);
    CHECK_EQ_I64(t, K.ev[kit_nth(K_POLL, 0)].c, 2147483647);
}

static void t_connect_eintr_means_in_progress(ctest_t *t) {
    start(t);
    KIT_SET(conn, -EINTR);
    CHECK_EQ_I64(t, conn("127.0.0.1", PORTS_NO_DEADLINE), PNET_OK);
    KIT_SEQ(t, K_RESOLVE, K_SOCKET, K_CONNECT, K_POLL, K_SOERR);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CONNECT), 1); /* connect is not repeated */
}

static void t_einprogress_poll_timeout_closes_once(ctest_t *t) {
    start(t);
    K.naddrs = 2;
    K.addrs[1] = kit_v4(192, 0, 2, 2);
    KIT_SET(conn, -EINPROGRESS);
    KIT_SET(poll, 0);
    CHECK_EQ_I64(t, conn("127.0.0.1", K_T0 + 40u), PNET_E_TIMEOUT);
    KIT_SEQ(t, K_NOW, K_RESOLVE, K_SOCKET, K_CONNECT, K_NOW, K_POLL, K_CLOSE); /* no second address */
    CHECK_EQ_I64(t, K.ev[kit_nth(K_CLOSE, 0)].a, K_FD);
    CHECK(t, !pnet_is_open(&P));
    CHECK_EQ_I64(t, pnet_fd(&P), -1);
    CHECK_EQ_U64(t, K.t, K_T0 + 40u);
}

static void t_deadline_passing_before_the_wait_skips_the_poll(ctest_t *t) {
    start(t);
    KIT_SET(conn, -EINPROGRESS);
    K.conn_adv = 50;
    CHECK_EQ_I64(t, conn("127.0.0.1", K_T0 + 50u), PNET_E_TIMEOUT);
    KIT_SEQ(t, K_NOW, K_RESOLVE, K_SOCKET, K_CONNECT, K_NOW, K_CLOSE);
    CHECK(t, !pnet_is_open(&P));
}

static void t_so_error_failure_is_net_and_closes_once(ctest_t *t) {
    start(t);
    KIT_SET(conn, -EINPROGRESS);
    KIT_SET(soerr, ECONNREFUSED);
    CHECK_EQ_I64(t, conn("127.0.0.1", PORTS_NO_DEADLINE), PNET_E_NET);
    KIT_SEQ(t, K_RESOLVE, K_SOCKET, K_CONNECT, K_POLL, K_SOERR, K_CLOSE);
    CHECK(t, !pnet_is_open(&P));
}

static void t_os_timeout_in_so_error_is_net_not_timeout(ctest_t *t) {
    start(t);
    KIT_SET(conn, -EINPROGRESS);
    KIT_SET(soerr, ETIMEDOUT);
    CHECK_EQ_I64(t, conn("127.0.0.1", K_T0 + 900u), PNET_E_NET);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 1);
}

static void t_getsockopt_failure_is_net_and_closes_once(ctest_t *t) {
    start(t);
    KIT_SET(conn, -EINPROGRESS);
    KIT_SET(soerr, -EBADF);
    CHECK_EQ_I64(t, conn("127.0.0.1", PORTS_NO_DEADLINE), PNET_E_NET);
    KIT_SEQ(t, K_RESOLVE, K_SOCKET, K_CONNECT, K_POLL, K_SOERR, K_CLOSE);
}

static void t_refused_connect_closes_the_fd_once(ctest_t *t) {
    start(t);
    KIT_SET(conn, -ECONNREFUSED);
    CHECK_EQ_I64(t, conn("127.0.0.1", PORTS_NO_DEADLINE), PNET_E_NET);
    KIT_SEQ(t, K_RESOLVE, K_SOCKET, K_CONNECT, K_CLOSE);
    CHECK_EQ_I64(t, K.ev[3].a, K_FD);
    CHECK(t, !pnet_is_open(&P));
}

static void t_close_failure_on_an_error_path_is_ignored(ctest_t *t) {
    start(t);
    KIT_SET(conn, -ENETUNREACH);
    K.close_rc = -EIO;
    CHECK_EQ_I64(t, conn("127.0.0.1", PORTS_NO_DEADLINE), PNET_E_NET);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 1);
}

static void t_socket_failure_has_no_fd_to_close(ctest_t *t) {
    start(t);
    KIT_SET(sock, -EMFILE);
    CHECK_EQ_I64(t, conn("127.0.0.1", PORTS_NO_DEADLINE), PNET_E_NET);
    KIT_SEQ(t, K_RESOLVE, K_SOCKET);
    CHECK(t, !pnet_is_open(&P));
}

static void t_poll_eintr_restarts_the_wait_and_rereads_the_clock(ctest_t *t) {
    start(t);
    KIT_SET(conn, -EINPROGRESS);
    KIT_SET(poll, -EINTR, 1);
    K.poll_adv[0] = 30;
    CHECK_EQ_I64(t, conn("127.0.0.1", K_T0 + 100u), PNET_OK);
    KIT_SEQ(t, K_NOW, K_RESOLVE, K_SOCKET, K_CONNECT, K_NOW, K_POLL, K_NOW, K_POLL, K_SOERR);
    CHECK_EQ_I64(t, K.ev[kit_nth(K_POLL, 0)].c, 100);
    CHECK_EQ_I64(t, K.ev[kit_nth(K_POLL, 1)].c, 70);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 0);
}

static void t_poll_eintr_after_the_deadline_is_a_timeout(ctest_t *t) {
    start(t);
    KIT_SET(conn, -EINPROGRESS);
    KIT_SET(poll, -EINTR);
    K.poll_adv[0] = 100;
    CHECK_EQ_I64(t, conn("127.0.0.1", K_T0 + 100u), PNET_E_TIMEOUT);
    CHECK_EQ_U64(t, posix_net_kit_count(K_POLL), 1);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 1);
}

static void t_poll_failure_is_net_and_closes_once(ctest_t *t) {
    start(t);
    KIT_SET(conn, -EINPROGRESS);
    KIT_SET(poll, -EBADF);
    CHECK_EQ_I64(t, conn("127.0.0.1", PORTS_NO_DEADLINE), PNET_E_NET);
    KIT_SEQ(t, K_RESOLVE, K_SOCKET, K_CONNECT, K_POLL, K_CLOSE);
}

static void t_resolver_failure_is_net_and_creates_no_socket(ctest_t *t) {
    start(t);
    K.resolve_rc = -ENOENT;
    CHECK_EQ_I64(t, conn("example.invalid", PORTS_NO_DEADLINE), PNET_E_NET);
    KIT_SEQ(t, K_RESOLVE);
    CHECK_EQ_STR(t, K.host, "example.invalid");
    CHECK(t, !pnet_is_open(&P));
    posix_net_kit_reset();
    CHECK(t, pnet_init(&P, &k_sys, &k_token));
    K.naddrs = 0; /* success with no address is a failure too */
    CHECK_EQ_I64(t, conn("h", PORTS_NO_DEADLINE), PNET_E_NET);
    KIT_SEQ(t, K_RESOLVE);
}

static void t_next_address_is_tried_after_a_failure(ctest_t *t) {
    start(t);
    K.naddrs = 2;
    K.addrs[0] = kit_v6_last(1);
    K.addrs[1] = kit_v4(192, 0, 2, 9);
    KIT_SET(sock, 8, 9);
    KIT_SET(conn, -ECONNREFUSED, 0);
    CHECK_EQ_I64(t, conn("h", PORTS_NO_DEADLINE), PNET_OK);
    KIT_SEQ(t, K_RESOLVE, K_SOCKET, K_CONNECT, K_CLOSE, K_SOCKET, K_CONNECT);
    CHECK_EQ_I64(t, K.ev[1].a, PNET_V6);
    CHECK_EQ_I64(t, K.ev[3].a, 8); /* the failed fd is the one closed */
    CHECK_EQ_I64(t, K.ev[4].a, PNET_V4);
    CHECK(t, memcmp(&K.conn_addr[0], &K.addrs[0], sizeof K.addrs[0]) == 0);
    CHECK(t, memcmp(&K.conn_addr[1], &K.addrs[1], sizeof K.addrs[1]) == 0);
    CHECK_EQ_U64(t, K.conn_port[1], K_TOKEN_PORT);
    CHECK_EQ_I64(t, pnet_fd(&P), 9);
}

static void t_socket_failure_moves_to_the_next_address(ctest_t *t) {
    start(t);
    K.naddrs = 2;
    K.addrs[1] = kit_v6_last(2);
    KIT_SET(sock, -EAFNOSUPPORT, 9);
    CHECK_EQ_I64(t, conn("h", PORTS_NO_DEADLINE), PNET_OK);
    KIT_SEQ(t, K_RESOLVE, K_SOCKET, K_SOCKET, K_CONNECT);
    CHECK_EQ_I64(t, pnet_fd(&P), 9);
}

static void t_all_addresses_failing_is_net_and_each_fd_closes_once(ctest_t *t) {
    start(t);
    K.naddrs = 3;
    K.addrs[1] = kit_v4(192, 0, 2, 2);
    K.addrs[2] = kit_v6_last(3);
    KIT_SET(sock, 8, 9, 10);
    KIT_SET(conn, -ECONNREFUSED, -EINPROGRESS, -EHOSTUNREACH);
    KIT_SET(soerr, ECONNRESET);
    CHECK_EQ_I64(t, conn("h", PORTS_NO_DEADLINE), PNET_E_NET);
    KIT_SEQ(t, K_RESOLVE, K_SOCKET, K_CONNECT, K_CLOSE, K_SOCKET, K_CONNECT, K_POLL, K_SOERR, K_CLOSE, K_SOCKET,
            K_CONNECT, K_CLOSE);
    CHECK_EQ_I64(t, K.ev[3].a, 8);
    CHECK_EQ_I64(t, K.ev[8].a, 9);
    CHECK_EQ_I64(t, K.ev[11].a, 10);
    CHECK(t, !pnet_is_open(&P));
}

static void t_v6_address_reaches_the_seam(ctest_t *t) {
    start(t);
    K.addrs[0] = kit_v6_last(0x42);
    CHECK_EQ_I64(t, conn("2001:db8::42", PORTS_NO_DEADLINE), PNET_OK);
    CHECK_EQ_I64(t, K.ev[1].a, PNET_V6);
    CHECK(t, memcmp(&K.conn_addr[0], &K.addrs[0], sizeof K.addrs[0]) == 0);
    CHECK_EQ_STR(t, K.host, "2001:db8::42");
}

static void t_connect_while_open_is_open_error_without_seam_call(ctest_t *t) {
    start(t);
    CHECK_EQ_I64(t, conn("h", PORTS_NO_DEADLINE), PNET_OK);
    size_t before = K.nev;
    CHECK_EQ_I64(t, conn("h", PORTS_NO_DEADLINE), PNET_E_OPEN);
    CHECK_EQ_U64(t, K.nev, before);
    CHECK(t, pnet_is_open(&P));
    CHECK_EQ_I64(t, pnet_fd(&P), K_FD);
    CHECK_EQ_I64(t, pnet_connect(&P, kit_str(""), 80, 0), PNET_E_ARG); /* argument errors come first */
}

static void t_close_closes_once_and_allows_reconnect(ctest_t *t) {
    start(t);
    CHECK_EQ_I64(t, pnet_close(&P), PNET_E_CLOSED); /* nothing open */
    KIT_NOSEQ(t);
    CHECK_EQ_I64(t, conn("h", PORTS_NO_DEADLINE), PNET_OK);
    K.close_rc = -EIO;
    CHECK_EQ_I64(t, pnet_close(&P), PNET_OK); /* the close result is ignored */
    CHECK(t, !pnet_is_open(&P));
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 1);
    CHECK_EQ_I64(t, K.ev[kit_nth(K_CLOSE, 0)].a, K_FD);
    CHECK_EQ_I64(t, pnet_close(&P), PNET_E_CLOSED);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 1);
    CHECK_EQ_I64(t, pnet_close(NULL), PNET_E_ARG);
    CHECK_EQ_I64(t, conn("h", PORTS_NO_DEADLINE), PNET_OK);
    CHECK(t, pnet_is_open(&P));
}

static void t_failed_connect_leaves_the_object_reusable(ctest_t *t) {
    start(t);
    KIT_SET(conn, -ECONNREFUSED, 0);
    CHECK_EQ_I64(t, conn("h", PORTS_NO_DEADLINE), PNET_E_NET);
    CHECK_EQ_I64(t, conn("h", PORTS_NO_DEADLINE), PNET_OK);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 1);
    CHECK_EQ_I64(t, K.bad_ctx, 0);
}

CTEST_SUITE("posix_net_connect",
    {"init_validates_and_makes_no_seam_call", t_init_validates_and_makes_no_seam_call},
    {"fresh_object_is_not_open", t_fresh_object_is_not_open},
    {"bad_arguments_are_arg_errors_without_a_seam_call", t_bad_arguments_are_arg_errors_without_a_seam_call},
    {"host_is_copied_exactly_and_nul_terminated", t_host_is_copied_exactly_and_nul_terminated},
    {"immediate_connect_without_deadline", t_immediate_connect_without_deadline},
    {"immediate_connect_with_deadline_reads_the_clock_once", t_immediate_connect_with_deadline_reads_the_clock_once},
    {"passed_deadline_times_out_without_network_activity", t_passed_deadline_times_out_without_network_activity},
    {"einprogress_then_writable_then_so_error_ok", t_einprogress_then_writable_then_so_error_ok},
    {"no_deadline_polls_forever", t_no_deadline_polls_forever},
    {"huge_remaining_time_is_capped_for_poll", t_huge_remaining_time_is_capped_for_poll},
    {"connect_eintr_means_in_progress", t_connect_eintr_means_in_progress},
    {"einprogress_poll_timeout_closes_once", t_einprogress_poll_timeout_closes_once},
    {"deadline_passing_before_the_wait_skips_the_poll", t_deadline_passing_before_the_wait_skips_the_poll},
    {"so_error_failure_is_net_and_closes_once", t_so_error_failure_is_net_and_closes_once},
    {"os_timeout_in_so_error_is_net_not_timeout", t_os_timeout_in_so_error_is_net_not_timeout},
    {"getsockopt_failure_is_net_and_closes_once", t_getsockopt_failure_is_net_and_closes_once},
    {"refused_connect_closes_the_fd_once", t_refused_connect_closes_the_fd_once},
    {"close_failure_on_an_error_path_is_ignored", t_close_failure_on_an_error_path_is_ignored},
    {"socket_failure_has_no_fd_to_close", t_socket_failure_has_no_fd_to_close},
    {"poll_eintr_restarts_the_wait_and_rereads_the_clock", t_poll_eintr_restarts_the_wait_and_rereads_the_clock},
    {"poll_eintr_after_the_deadline_is_a_timeout", t_poll_eintr_after_the_deadline_is_a_timeout},
    {"poll_failure_is_net_and_closes_once", t_poll_failure_is_net_and_closes_once},
    {"resolver_failure_is_net_and_creates_no_socket", t_resolver_failure_is_net_and_creates_no_socket},
    {"next_address_is_tried_after_a_failure", t_next_address_is_tried_after_a_failure},
    {"socket_failure_moves_to_the_next_address", t_socket_failure_moves_to_the_next_address},
    {"all_addresses_failing_is_net_and_each_fd_closes_once", t_all_addresses_failing_is_net_and_each_fd_closes_once},
    {"v6_address_reaches_the_seam", t_v6_address_reaches_the_seam},
    {"connect_while_open_is_open_error_without_seam_call", t_connect_while_open_is_open_error_without_seam_call},
    {"close_closes_once_and_allows_reconnect", t_close_closes_once_and_allows_reconnect},
    {"failed_connect_leaves_the_object_reusable", t_failed_connect_leaves_the_object_reusable})

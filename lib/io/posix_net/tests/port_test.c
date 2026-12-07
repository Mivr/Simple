/* posix_net: the ports_stream_t view, through the port table only, over a scripted seam. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/ports/ports.h"
#include "lib/io/posix_net/posix_net.h"
#include "lib/io/posix_net/tests/kit.h"

static pnet_t P;
static unsigned char g_buf[64];

static ports_stream_t start(ctest_t *t) {
    posix_net_kit_reset();
    CHECK(t, pnet_init(&P, &k_sys, &k_token));
    return pnet_stream_port(&P);
}

static ports_stream_err_t pconn(ports_stream_t s, const char *host, uint16_t port, uint64_t dl) {
    return s.ops->connect(s.ctx, core_str_from_cstr(host), port, dl);
}

static ports_stream_err_t pwrite(ports_stream_t s, const void *b, size_t n) { return s.ops->write(s.ctx, b, n); }

static ports_stream_err_t pread(ports_stream_t s, size_t cap, size_t *n) {
    return s.ops->read(s.ctx, g_buf, cap, n);
}

static ports_stream_err_t pclose(ports_stream_t s) { return s.ops->close(s.ctx); }

static void t_port_view(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK(t, s.ctx == (void *)&P);
    CHECK(t, s.ops != NULL && s.ops->connect != NULL && s.ops->write != NULL && s.ops->read != NULL &&
                 s.ops->close != NULL);
    CHECK(t, pnet_stream_port(&P).ops == s.ops);
    KIT_NOSEQ(t);
}

static void t_null_pnet_port_is_arg_errors_without_calls(ctest_t *t) {
    posix_net_kit_reset();
    ports_stream_t s = pnet_stream_port(NULL);
    size_t n = 99;
    CHECK(t, s.ops != NULL && s.ops->connect != NULL && s.ops->write != NULL && s.ops->read != NULL &&
                 s.ops->close != NULL);
    CHECK_EQ_I64(t, pconn(s, "h", 80, 0), PORTS_STREAM_E_ARG);
    CHECK_EQ_I64(t, pwrite(s, "x", 1), PORTS_STREAM_E_ARG);
    CHECK_EQ_I64(t, pread(s, 8, &n), PORTS_STREAM_E_ARG);
    CHECK_EQ_I64(t, pclose(s), PORTS_STREAM_E_ARG);
    CHECK_EQ_U64(t, n, 99);
    KIT_NOSEQ(t);
}

static void t_connect_argument_errors(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK_EQ_I64(t, pconn(s, "", 80, 0), PORTS_STREAM_E_ARG);
    CHECK_EQ_I64(t, pconn(s, "h", 0, 0), PORTS_STREAM_E_ARG);
    CHECK_EQ_I64(t, s.ops->connect(s.ctx, (core_str_t){NULL, 2}, 80, 0), PORTS_STREAM_E_ARG);
    KIT_NOSEQ(t);
    CHECK(t, !pnet_is_open(&P));
}

static void t_connect_ok_then_again_is_net(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK_EQ_I64(t, pconn(s, "h", 80, 0), PORTS_STREAM_OK);
    CHECK(t, pnet_is_open(&P));
    size_t before = K.nev;
    CHECK_EQ_I64(t, pconn(s, "h", 80, 0), PORTS_STREAM_E_NET); /* already open */
    CHECK_EQ_U64(t, K.nev, before);
    CHECK(t, pnet_is_open(&P));
}

static void t_connect_failures_map_to_net_and_timeout(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK_EQ_I64(t, pconn(s, "h", 80, K_T0), PORTS_STREAM_E_TIMEOUT); /* deadline already passed */
    KIT_SEQ(t, K_NOW);
    posix_net_kit_reset();
    KIT_SET(conn, -ECONNREFUSED);
    CHECK_EQ_I64(t, pconn(s, "h", 80, 0), PORTS_STREAM_E_NET);
    posix_net_kit_reset();
    K.resolve_rc = -ENOENT;
    CHECK_EQ_I64(t, pconn(s, "h", 80, 0), PORTS_STREAM_E_NET);
    posix_net_kit_reset();
    KIT_SET(conn, -EINPROGRESS);
    KIT_SET(poll, 0);
    CHECK_EQ_I64(t, pconn(s, "h", 80, K_T0 + 20u), PORTS_STREAM_E_TIMEOUT);
    CHECK(t, !pnet_is_open(&P));
    size_t n = 0;
    CHECK_EQ_I64(t, pread(s, 8, &n), PORTS_STREAM_E_CLOSED); /* a failed connect leaves it not open */
    CHECK_EQ_I64(t, pwrite(s, "x", 1), PORTS_STREAM_E_CLOSED);
    CHECK_EQ_I64(t, pclose(s), PORTS_STREAM_E_CLOSED);
}

static void t_write_arguments_and_state(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK_EQ_I64(t, pwrite(s, "abc", 3), PORTS_STREAM_E_CLOSED);
    CHECK_EQ_I64(t, pwrite(s, NULL, 0), PORTS_STREAM_OK); /* empty is an OK no-op even when not open */
    CHECK_EQ_I64(t, pwrite(s, "abc", 0), PORTS_STREAM_OK);
    CHECK_EQ_I64(t, pwrite(s, NULL, 3), PORTS_STREAM_E_ARG);
    KIT_NOSEQ(t);
}

static void t_write_sends_everything(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK_EQ_I64(t, pconn(s, "h", 80, 0), PORTS_STREAM_OK);
    K.nev = 0;
    KIT_SET(send, 4, INT64_MAX);
    CHECK_EQ_I64(t, pwrite(s, "0123456789", 10), PORTS_STREAM_OK);
    CHECK_EQ_MEM(t, K.sent, K.nsent, "0123456789", 10);
    KIT_SEQ(t, K_SEND, K_POLL, K_SEND);
}

static void t_connect_deadline_bounds_later_writes(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK_EQ_I64(t, pconn(s, "h", 80, K_T0 + 700u), PORTS_STREAM_OK);
    K.nev = 0;
    KIT_SET(send, -EAGAIN, INT64_MAX);
    CHECK_EQ_I64(t, pwrite(s, "ab", 2), PORTS_STREAM_OK);
    KIT_SEQ(t, K_SEND, K_NOW, K_POLL, K_SEND);
    CHECK_EQ_I64(t, K.ev[2].b, PNET_POLL_OUT);
    CHECK_EQ_I64(t, K.ev[2].c, 700);
    K.nev = 0;
    K.send.calls = 0;
    KIT_SET(poll, 0);
    KIT_SET(send, -EAGAIN);
    K.t = K_T0 + 100u;
    CHECK_EQ_I64(t, pwrite(s, "ab", 2), PORTS_STREAM_E_TIMEOUT);
    CHECK_EQ_I64(t, K.ev[kit_nth(K_POLL, 0)].c, 600);
    K.t = K_T0 + 700u;
    CHECK_EQ_I64(t, pwrite(s, "ab", 2), PORTS_STREAM_E_TIMEOUT); /* passed: one attempt only */
}

static void t_write_errors_map_to_net(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK_EQ_I64(t, pconn(s, "h", 80, 0), PORTS_STREAM_OK);
    KIT_SET(send, -EPIPE);
    CHECK_EQ_I64(t, pwrite(s, "ab", 2), PORTS_STREAM_E_NET);
    CHECK(t, pnet_is_open(&P)); /* the caller closes */
    CHECK_EQ_I64(t, pclose(s), PORTS_STREAM_OK);
}

static void t_read_arguments_and_state(ctest_t *t) {
    ports_stream_t s = start(t);
    size_t n = 99;
    CHECK_EQ_I64(t, pread(s, 8, &n), PORTS_STREAM_E_CLOSED);
    CHECK_EQ_I64(t, pread(s, 0, &n), PORTS_STREAM_E_ARG);
    CHECK_EQ_I64(t, s.ops->read(s.ctx, NULL, 8, &n), PORTS_STREAM_E_ARG);
    CHECK_EQ_I64(t, pread(s, 8, NULL), PORTS_STREAM_E_ARG);
    CHECK_EQ_U64(t, n, 99);
    KIT_NOSEQ(t);
}

static void t_read_returns_bytes_and_end_of_stream_as_ok(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK_EQ_I64(t, pconn(s, "h", 80, 0), PORTS_STREAM_OK);
    size_t n = 99;
    KIT_SET(recv, 5, 0);
    CHECK_EQ_I64(t, pread(s, 8, &n), PORTS_STREAM_OK);
    CHECK_EQ_U64(t, n, 5);
    n = 99;
    CHECK_EQ_I64(t, pread(s, 8, &n), PORTS_STREAM_OK); /* EOF: OK with n == 0 */
    CHECK_EQ_U64(t, n, 0);
    n = 99;
    CHECK_EQ_I64(t, pread(s, 8, &n), PORTS_STREAM_OK); /* and again */
    CHECK_EQ_U64(t, n, 0);
    CHECK(t, pnet_is_open(&P));
}

static void t_read_timeout_and_error_mapping(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK_EQ_I64(t, pconn(s, "h", 80, K_T0 + 50u), PORTS_STREAM_OK);
    size_t n = 99;
    K.nev = 0;
    KIT_SET(recv, -EAGAIN, 3);
    KIT_SET(poll, 0);
    CHECK_EQ_I64(t, pread(s, 8, &n), PORTS_STREAM_E_TIMEOUT);
    CHECK_EQ_U64(t, n, 99);
    CHECK_EQ_I64(t, K.ev[kit_nth(K_POLL, 0)].c, 50);
    CHECK_EQ_I64(t, K.ev[kit_nth(K_POLL, 0)].b, PNET_POLL_IN);
    CHECK_EQ_I64(t, pread(s, 8, &n), PORTS_STREAM_OK); /* a timeout consumed nothing; still usable */
    CHECK_EQ_U64(t, n, 3);
    KIT_SET(recv, -ECONNRESET);
    CHECK_EQ_I64(t, pread(s, 8, &n), PORTS_STREAM_E_NET);
    CHECK_EQ_U64(t, n, 3);
}

static void t_close_once_then_closed(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK_EQ_I64(t, pclose(s), PORTS_STREAM_E_CLOSED);
    KIT_NOSEQ(t);
    CHECK_EQ_I64(t, pconn(s, "h", 80, 0), PORTS_STREAM_OK);
    K.nev = 0;
    K.close_rc = -EIO;
    CHECK_EQ_I64(t, pclose(s), PORTS_STREAM_OK); /* even if the OS close fails */
    KIT_SEQ(t, K_CLOSE);
    CHECK_EQ_I64(t, K.ev[0].a, K_FD);
    CHECK(t, !pnet_is_open(&P));
    CHECK_EQ_I64(t, pclose(s), PORTS_STREAM_E_CLOSED);
    CHECK_EQ_U64(t, posix_net_kit_count(K_CLOSE), 1);
}

static void t_close_forgets_the_deadline(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK_EQ_I64(t, pconn(s, "h", 80, K_T0 + 300u), PORTS_STREAM_OK);
    CHECK_EQ_I64(t, pclose(s), PORTS_STREAM_OK);
    CHECK_EQ_I64(t, pconn(s, "h", 80, PORTS_NO_DEADLINE), PORTS_STREAM_OK);
    K.nev = 0;
    KIT_SET(send, -EAGAIN, INT64_MAX);
    CHECK_EQ_I64(t, pwrite(s, "ab", 2), PORTS_STREAM_OK);
    KIT_SEQ(t, K_SEND, K_POLL, K_SEND); /* no clock read: no deadline */
    CHECK_EQ_I64(t, K.ev[1].c, -1);
}

static void t_new_connect_replaces_the_remembered_deadline(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK_EQ_I64(t, pconn(s, "h", 80, K_T0 + 300u), PORTS_STREAM_OK);
    CHECK_EQ_I64(t, pclose(s), PORTS_STREAM_OK);
    CHECK_EQ_I64(t, pconn(s, "h", 80, K_T0 + 900u), PORTS_STREAM_OK);
    K.nev = 0;
    KIT_SET(recv, -EAGAIN, 1);
    CHECK_EQ_I64(t, pread(s, 8, &(size_t){0}), PORTS_STREAM_OK);
    CHECK_EQ_I64(t, K.ev[kit_nth(K_POLL, 0)].c, 900);
}

static void t_close_forgets_the_deadline_for_a_pnet_connect(ctest_t *t) {
    ports_stream_t s = start(t);
    CHECK_EQ_I64(t, pconn(s, "h", 80, K_T0 + 300u), PORTS_STREAM_OK);
    CHECK_EQ_I64(t, pclose(s), PORTS_STREAM_OK);
    CHECK_EQ_I64(t, pnet_connect(&P, kit_str("h"), 80, PORTS_NO_DEADLINE), PNET_OK); /* not via the port */
    K.nev = 0;
    KIT_SET(recv, -EAGAIN, 1);
    CHECK_EQ_I64(t, pread(s, 8, &(size_t){0}), PORTS_STREAM_OK);
    KIT_SEQ(t, K_RECV, K_POLL, K_RECV); /* no remembered deadline: no clock read */
    CHECK_EQ_I64(t, K.ev[1].c, -1);
}

CTEST_SUITE("posix_net_port",
    {"port_view", t_port_view},
    {"null_pnet_port_is_arg_errors_without_calls", t_null_pnet_port_is_arg_errors_without_calls},
    {"connect_argument_errors", t_connect_argument_errors},
    {"connect_ok_then_again_is_net", t_connect_ok_then_again_is_net},
    {"connect_failures_map_to_net_and_timeout", t_connect_failures_map_to_net_and_timeout},
    {"write_arguments_and_state", t_write_arguments_and_state},
    {"write_sends_everything", t_write_sends_everything},
    {"connect_deadline_bounds_later_writes", t_connect_deadline_bounds_later_writes},
    {"write_errors_map_to_net", t_write_errors_map_to_net},
    {"read_arguments_and_state", t_read_arguments_and_state},
    {"read_returns_bytes_and_end_of_stream_as_ok", t_read_returns_bytes_and_end_of_stream_as_ok},
    {"read_timeout_and_error_mapping", t_read_timeout_and_error_mapping},
    {"close_once_then_closed", t_close_once_then_closed},
    {"close_forgets_the_deadline", t_close_forgets_the_deadline},
    {"close_forgets_the_deadline_for_a_pnet_connect", t_close_forgets_the_deadline_for_a_pnet_connect},
    {"new_connect_replaces_the_remembered_deadline", t_new_connect_replaces_the_remembered_deadline})

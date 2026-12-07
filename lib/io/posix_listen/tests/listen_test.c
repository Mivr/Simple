/* posix_listen: init, listen, close over a scripted seam. Public header only. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "lib/io/posix_listen/tests/kit.h"

enum { STEP_SOCKET, STEP_REUSE, STEP_BIND, STEP_LISTEN, STEP_GSN, STEPS };

static void start(ctest_t *t, plis_t *p) {
    posix_listen_kit_reset();
    CHECK(t, plis_init(p, &posix_listen_k_sys, &k_token));
}

static void start_listening(ctest_t *t, plis_t *p) {
    start(t, p);
    uint16_t port = 0;
    CHECK_EQ_I64(t, plis_listen(p, &port), PLIS_OK);
    K.nev = 0;
}

static kscript_t *script_of(int step) {
    switch (step) {
    case STEP_SOCKET: return &K.sock;
    case STEP_REUSE: return &K.reuse;
    case STEP_BIND: return &K.bind;
    case STEP_LISTEN: return &K.listen;
    default: return &K.gsn;
    }
}

static const int KINDS[STEPS] = {K_SOCKET, K_REUSE, K_BIND, K_LISTEN, K_GSN};

/* ---- init ---------------------------------------------------------------------------------------------- */

/* A copy of the kit table with function number `i` (0..10) set to NULL. */
static plis_sys_t table_without(int i) {
    plis_sys_t s = posix_listen_k_sys;
    switch (i) {
    case 0: s.socket = NULL; break;
    case 1: s.reuse_addr = NULL; break;
    case 2: s.bind = NULL; break;
    case 3: s.listen = NULL; break;
    case 4: s.getsockname = NULL; break;
    case 5: s.accept = NULL; break;
    case 6: s.recv = NULL; break;
    case 7: s.send = NULL; break;
    case 8: s.close = NULL; break;
    case 9: s.wait_readable = NULL; break;
    default: s.wait_fd = NULL; break;
    }
    return s;
}

static void t_init_rules(ctest_t *t) {
    posix_listen_kit_reset();
    plis_t p;
    CHECK(t, !plis_init(NULL, &posix_listen_k_sys, &k_token));
    memset(&p, 0xA5, sizeof p);
    plis_t before = p;
    CHECK(t, !plis_init(&p, NULL, &k_token));
    CHECK_EQ_MEM(t, &p, sizeof p, &before, sizeof before);
    for (int i = 0; i < 11; i++) {
        plis_sys_t bad = table_without(i);
        CHECK(t, !plis_init(&p, &bad, &k_token));
        CHECK_EQ_MEM(t, &p, sizeof p, &before, sizeof before);
    }
    KIT_NOSEQ(t);
    CHECK(t, plis_init(&p, &posix_listen_k_sys, &k_token)); /* control: the full table is accepted, ctx may be anything */
    CHECK(t, !plis_is_listening(&p));
    for (uint32_t c = 0; c <= PLIS_MAX_CONN; c++) {
        CHECK(t, !plis_conn_open(&p, c));
    }
    CHECK(t, plis_init(&p, &posix_listen_k_sys, NULL));
    KIT_NOSEQ(t);
    CHECK(t, sizeof(plis_t) <= 128u);
}

static void t_accessors_and_real_init(ctest_t *t) {
    plis_t p;
    CHECK(t, !plis_is_listening(NULL));
    CHECK(t, !plis_conn_open(NULL, 0));
    CHECK(t, !plis_init_real(NULL));
    CHECK(t, plis_init_real(&p));
    CHECK(t, !plis_is_listening(&p));
    CHECK(t, !plis_conn_open(&p, 0));
    CHECK(t, plis_sys_libc.socket && plis_sys_libc.reuse_addr && plis_sys_libc.bind && plis_sys_libc.listen &&
                 plis_sys_libc.getsockname && plis_sys_libc.accept && plis_sys_libc.recv && plis_sys_libc.send &&
                 plis_sys_libc.close && plis_sys_libc.wait_readable);
}

/* ---- listen -------------------------------------------------------------------------------------------- */

static void t_listen_success_sequence_and_loopback_bind(ctest_t *t) {
    plis_t p;
    start(t, &p);
    uint16_t port = 0;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
    CHECK_EQ_U64(t, port, K_PORT);
    KIT_SEQ(t, K_SOCKET, K_REUSE, K_BIND, K_LISTEN, K_GSN);
    CHECK_EQ_I64(t, K.ev[1].a, K_LFD);
    CHECK_EQ_I64(t, K.ev[2].a, K_LFD);
    CHECK_EQ_I64(t, K.ev[3].a, K_LFD);
    CHECK_EQ_I64(t, K.ev[4].a, K_LFD);
    CHECK_EQ_I64(t, K.ev[2].b, 0); /* port 0: the kernel picks */
    CHECK_EQ_I64(t, K.bind_calls, 1);
    CHECK_EQ_U64(t, K.bind_ip[0], 127);
    CHECK_EQ_U64(t, K.bind_ip[1], 0);
    CHECK_EQ_U64(t, K.bind_ip[2], 0);
    CHECK_EQ_U64(t, K.bind_ip[3], 1);
    CHECK_EQ_I64(t, K.ev[3].b, PLIS_BACKLOG);
    CHECK_EQ_I64(t, PLIS_BACKLOG, 4);
    CHECK_EQ_I64(t, K.bad_ctx, 0);
    CHECK(t, plis_is_listening(&p));
    for (uint32_t c = 0; c <= PLIS_MAX_CONN; c++) {
        CHECK(t, !plis_conn_open(&p, c));
    }
}

static void t_listen_reads_the_port_back(ctest_t *t) {
    static const int64_t ports[] = {1, 80, 40123, 65535};
    for (size_t i = 0; i < sizeof ports / sizeof ports[0]; i++) {
        plis_t p;
        start(t, &p);
        posix_listen_kit_set(&K.gsn, &ports[i], 1);
        uint16_t port = 0;
        CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
        CHECK_EQ_U64(t, port, ports[i]);
    }
}

static void t_listen_failure_at_each_step_closes_once(ctest_t *t) {
    static const int64_t errs[] = {EACCES, EADDRINUSE, EAGAIN, EINTR};
    for (int step = 0; step < STEPS; step++) {
        for (size_t e = 0; e < sizeof errs / sizeof errs[0]; e++) {
            plis_t p;
            start(t, &p);
            int64_t v = -errs[e];
            posix_listen_kit_set(script_of(step), &v, 1);
            uint16_t port = 0;
            CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_NET);
            CHECK_EQ_U64(t, port, 0);
            CHECK(t, !plis_is_listening(&p));
            size_t want = (size_t)step + 1u + (step == STEP_SOCKET ? 0u : 1u);
            CHECK_EQ_U64(t, K.nev, want);
            for (int k = 0; k <= step; k++) {
                CHECK_EQ_I64(t, K.ev[k].kind, KINDS[k]);
            }
            CHECK_EQ_U64(t, posix_listen_kit_count(K_CLOSE), step == STEP_SOCKET ? 0u : 1u);
            if (step == STEP_SOCKET) {
                CHECK(t, posix_listen_kit_matches(KINDS, 1u));
            } else {
                CHECK_EQ_I64(t, K.ev[step + 1].kind, K_CLOSE);
                CHECK_EQ_I64(t, K.ev[step + 1].a, K_LFD);
            }
            posix_listen_kit_reset(); /* control: the same object listens once the seam works */
            CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
            CHECK_EQ_U64(t, port, K_PORT);
            CHECK(t, plis_is_listening(&p));
        }
    }
}

static void t_listen_port_zero_is_a_failure(ctest_t *t) {
    plis_t p;
    start(t, &p);
    KIT_SET(gsn, 0);
    uint16_t port = 0;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_NET);
    CHECK_EQ_U64(t, port, 0);
    CHECK(t, !plis_is_listening(&p));
    KIT_SEQ(t, K_SOCKET, K_REUSE, K_BIND, K_LISTEN, K_GSN, K_CLOSE);
    CHECK_EQ_I64(t, K.ev[5].a, K_LFD);
    KIT_SET(gsn, 1); /* control: port 1 is fine */
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
    CHECK_EQ_U64(t, port, 1);
}

static void t_listen_arguments_and_state(ctest_t *t) {
    plis_t p;
    start(t, &p);
    uint16_t port = 0;
    CHECK_EQ_I64(t, plis_listen(NULL, &port), PLIS_ARG);
    CHECK_EQ_I64(t, plis_listen(&p, NULL), PLIS_ARG);
    KIT_NOSEQ(t);
    CHECK(t, !plis_is_listening(&p));
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK); /* control */
    CHECK_EQ_U64(t, port, K_PORT);
    K.nev = 0;
    port = 777;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_ARG); /* already listening */
    CHECK_EQ_U64(t, port, 777);
    KIT_NOSEQ(t);
    CHECK(t, plis_is_listening(&p));
}

static void t_fd_zero_is_a_valid_descriptor(ctest_t *t) {
    plis_t p;
    start(t, &p);
    KIT_SET(sock, 0);
    KIT_SET(accept, 0, 1);
    uint16_t port = 0;
    uint32_t c = 9;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
    CHECK(t, plis_is_listening(&p));
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK);
    CHECK_EQ_U64(t, c, 0);
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK);
    CHECK_EQ_U64(t, c, 1);
    CHECK(t, plis_conn_open(&p, 0));
    CHECK(t, plis_conn_open(&p, 1));
    CHECK_EQ_I64(t, K.ev[5].a, 0); /* accept on the listener fd 0 */
    K.nev = 0;
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
    int64_t fds[4];
    CHECK_EQ_U64(t, kit_closed(fds, 4), 3);
    CHECK_EQ_I64(t, fds[0], 0);
    CHECK_EQ_I64(t, fds[1], 1);
    CHECK_EQ_I64(t, fds[2], 0);
}

/* ---- close --------------------------------------------------------------------------------------------- */

static void t_close_closes_connections_then_the_listener(ctest_t *t) {
    plis_t p;
    start_listening(t, &p);
    uint32_t c = 0;
    for (int i = 0; i < 3; i++) {
        CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK); /* fds 20, 21, 22 in slots 0, 1, 2 */
    }
    CHECK_EQ_I64(t, plis_close_conn(&p, 1), PLIS_OK);
    K.nev = 0;
    KIT_SET(close, -EIO); /* a failing close changes nothing */
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
    int64_t fds[8];
    CHECK_EQ_U64(t, K.nev, 3);
    CHECK_EQ_U64(t, kit_closed(fds, 8), 3);
    CHECK_EQ_I64(t, fds[0], 20);
    CHECK_EQ_I64(t, fds[1], 22);
    CHECK_EQ_I64(t, fds[2], K_LFD);
    CHECK(t, !plis_is_listening(&p));
    for (uint32_t i = 0; i <= PLIS_MAX_CONN; i++) {
        CHECK(t, !plis_conn_open(&p, i));
    }
    K.nev = 0;
    CHECK_EQ_I64(t, plis_close(&p), PLIS_ARG); /* not listening any more */
    KIT_NOSEQ(t);
}

static void t_close_with_a_full_table_closes_every_slot(ctest_t *t) {
    plis_t p;
    start_listening(t, &p);
    uint32_t c = 0;
    for (uint32_t i = 0; i < PLIS_MAX_CONN; i++) {
        CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK); /* fds 20..23 in slots 0..3 */
        CHECK_EQ_U64(t, c, i);
    }
    K.nev = 0;
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
    int64_t fds[8];
    CHECK_EQ_U64(t, K.nev, PLIS_MAX_CONN + 1u);
    CHECK_EQ_U64(t, kit_closed(fds, 8), PLIS_MAX_CONN + 1u);
    for (uint32_t i = 0; i < PLIS_MAX_CONN; i++) {
        CHECK_EQ_I64(t, fds[i], 20 + (int64_t)i);
    }
    CHECK_EQ_I64(t, fds[PLIS_MAX_CONN], K_LFD);
    for (uint32_t i = 0; i < PLIS_MAX_CONN; i++) {
        CHECK(t, !plis_conn_open(&p, i));
    }
}

static void t_close_with_no_connections_and_relisten(ctest_t *t) {
    plis_t p;
    start_listening(t, &p);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
    KIT_SEQ(t, K_CLOSE);
    CHECK_EQ_I64(t, K.ev[0].a, K_LFD);
    uint32_t c = 0;
    K.nev = 0;
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_ARG);
    KIT_NOSEQ(t);
    KIT_SET(sock, 31);
    uint16_t port = 0;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK); /* the object listens again, with every slot free */
    CHECK(t, plis_is_listening(&p));
    CHECK(t, !plis_conn_open(&p, 0));
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK);
    CHECK_EQ_U64(t, c, 0);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
    int64_t fds[4];
    CHECK_EQ_U64(t, kit_closed(fds, 4), 2);
    CHECK_EQ_I64(t, fds[1], 31);
}

static void t_close_arguments(ctest_t *t) {
    plis_t p;
    start(t, &p);
    CHECK_EQ_I64(t, plis_close(NULL), PLIS_ARG);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_ARG); /* never listened */
    KIT_NOSEQ(t);
    uint16_t port = 0;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK); /* control */
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

/* ---- fixed port (in-out *port) --------------------------------------------------------------------------- */

static void t_listen_fixed_port_is_bound_and_returned(ctest_t *t) {
    plis_t p;
    start(t, &p);
    KIT_SET(gsn, 8080);
    uint16_t port = 8080;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
    CHECK_EQ_U64(t, port, 8080);
    KIT_SEQ(t, K_SOCKET, K_REUSE, K_BIND, K_LISTEN, K_GSN);
    CHECK_EQ_I64(t, K.ev[2].b, 8080); /* bind got the caller's port */
    CHECK_EQ_I64(t, K.bind_calls, 1);
    CHECK_EQ_U64(t, K.bind_ip[0], 127);
    CHECK_EQ_U64(t, K.bind_ip[3], 1);
    CHECK(t, plis_is_listening(&p));
    CHECK_EQ_U64(t, posix_listen_kit_count(K_CLOSE), 0);
}

static void t_listen_port_zero_still_lets_the_kernel_pick(ctest_t *t) {
    plis_t p;
    start(t, &p);
    uint16_t port = 0;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
    CHECK_EQ_I64(t, K.ev[2].b, 0);
    CHECK_EQ_U64(t, port, K_PORT); /* the getsockname port, not the entry value */
}

static void t_listen_port_in_use_is_its_own_error(ctest_t *t) {
    plis_t p;
    start(t, &p);
    KIT_SET(bind, -EADDRINUSE);
    uint16_t port = 8080;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_INUSE);
    CHECK_EQ_U64(t, port, 8080); /* untouched */
    CHECK(t, !plis_is_listening(&p));
    KIT_SEQ(t, K_SOCKET, K_REUSE, K_BIND, K_CLOSE); /* no listen, no getsockname; the fd is closed once */
    CHECK_EQ_I64(t, K.ev[2].b, 8080);
    CHECK_EQ_I64(t, K.ev[3].a, K_LFD);
    CHECK(t, !plis_conn_open(&p, 0));
    posix_listen_kit_reset(); /* the object is reusable: the same call succeeds once the port is free */
    KIT_SET(gsn, 8080);
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
    CHECK_EQ_U64(t, port, 8080);
    CHECK(t, plis_is_listening(&p));
    CHECK_EQ_I64(t, PLIS_INUSE, PLIS_ARG + 1); /* appended: PLIS_OK..PLIS_ARG keep their values */
}

static void t_listen_fixed_port_other_failures_are_net(ctest_t *t) {
    plis_t p;
    start(t, &p);
    KIT_SET(bind, -EACCES); /* a privileged port without the right */
    uint16_t port = 80;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_NET);
    CHECK_EQ_U64(t, port, 80);
    CHECK(t, !plis_is_listening(&p));
    KIT_SEQ(t, K_SOCKET, K_REUSE, K_BIND, K_CLOSE);
    posix_listen_kit_reset();
    KIT_SET(gsn, 8081); /* the OS reports a port other than the requested one */
    port = 8080;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_NET);
    CHECK_EQ_U64(t, port, 8080);
    CHECK(t, !plis_is_listening(&p));
    CHECK_EQ_U64(t, posix_listen_kit_count(K_CLOSE), 1);
}

CTEST_SUITE("posix_listen_listen",
    {"init_rules", t_init_rules},
    {"accessors_and_real_init", t_accessors_and_real_init},
    {"listen_success_sequence_and_loopback_bind", t_listen_success_sequence_and_loopback_bind},
    {"listen_reads_the_port_back", t_listen_reads_the_port_back},
    {"listen_failure_at_each_step_closes_once", t_listen_failure_at_each_step_closes_once},
    {"listen_port_zero_is_a_failure", t_listen_port_zero_is_a_failure},
    {"listen_arguments_and_state", t_listen_arguments_and_state},
    {"fd_zero_is_a_valid_descriptor", t_fd_zero_is_a_valid_descriptor},
    {"close_closes_connections_then_the_listener", t_close_closes_connections_then_the_listener},
    {"close_with_a_full_table_closes_every_slot", t_close_with_a_full_table_closes_every_slot},
    {"close_with_no_connections_and_relisten", t_close_with_no_connections_and_relisten},
    {"close_arguments", t_close_arguments},
    {"listen_fixed_port_is_bound_and_returned", t_listen_fixed_port_is_bound_and_returned},
    {"listen_port_zero_still_lets_the_kernel_pick", t_listen_port_zero_still_lets_the_kernel_pick},
    {"listen_port_in_use_is_its_own_error", t_listen_port_in_use_is_its_own_error},
    {"listen_fixed_port_other_failures_are_net", t_listen_fixed_port_other_failures_are_net})

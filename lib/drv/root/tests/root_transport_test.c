#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/src/root_production.h"
#include "lib/sim/simclock/simclock.h"

enum { START_MS = 9000, BUDGET_MS = 5000, WALL_SECONDS = 1800000000, ANSWER_BYTES = 4096, FIRST_HANDLE = 5 };

typedef struct net_script {
    int64_t socket;
    int64_t connect;
    int64_t recv;
    uint32_t sockets;
    uint32_t connects;
    uint32_t sends;
} net_script;

static net_script script;
static root_httpsx transport;
static simclock_t clock_now;
static unsigned char answer[ANSWER_BYTES];

static int64_t net_socket(void *context, uint8_t family) {
    (void)context;
    (void)family;
    script.sockets++;
    return script.socket;
}

static int64_t net_connect(void *context, int handle, const pnet_addr_t *addr, uint16_t port) {
    (void)context;
    (void)handle;
    (void)addr;
    (void)port;
    script.connects++;
    return script.connect;
}

static int64_t net_so_error(void *context, int handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t net_poll(void *context, int handle, uint32_t events, int64_t timeout_ms) {
    (void)context;
    (void)handle;
    (void)events;
    (void)timeout_ms;
    return 1;
}

static int64_t net_send(void *context, int handle, const void *buffer, size_t len) {
    (void)context;
    (void)handle;
    (void)buffer;
    script.sends++;
    return (int64_t)len;
}

static int64_t net_recv(void *context, int handle, void *buffer, size_t cap) {
    (void)context;
    (void)handle;
    (void)buffer;
    (void)cap;
    return script.recv;
}

static int64_t net_close(void *context, int handle) {
    (void)context;
    (void)handle;
    return 0;
}

static uint64_t net_now(void *context) {
    (void)context;
    return START_MS;
}

static pnet_sys_t scripted;

static root_exchanger begin(void) {
    memset(&script, 0, sizeof script);
    script.socket = FIRST_HANDLE;
    scripted = pnet_sys_libc;
    scripted.socket = net_socket;
    scripted.connect = net_connect;
    scripted.so_error = net_so_error;
    scripted.poll = net_poll;
    scripted.send = net_send;
    scripted.recv = net_recv;
    scripted.close = net_close;
    scripted.now_ms = net_now;
    simclock_init(&clock_now, START_MS);
    simclock_wall_set(&clock_now, WALL_SECONDS, 0);
    if (!root_httpsx_init(&transport, &scripted, simclock_port(&clock_now), simclock_wall_port(&clock_now))) {
        return (root_exchanger){NULL, NULL};
    }
    return root_httpsx_transport(&transport);
}

static https_outcome exchange_with(root_exchanger port, const char *path, uint64_t deadline_ms, https_reply *reply) {
    https_wire wire = {.method = core_str_from_cstr("GET"), .host = core_str_from_cstr("192.0.2.7"),
                       .path = core_str_from_cstr(path)};
    https_exchange call = {.wire = &wire, .deadline_ms = deadline_ms, .answer = answer, .capacity = sizeof answer};
    root_asked asked = {.exchange = &call, .reply = reply};
    memset(reply, 0x5A, sizeof *reply);
    return port.exchange(port.context, &asked);
}

static void t_a_failed_socket_exchanged_nothing(ctest_t *test) {
    root_exchanger port = begin();
    https_reply reply;
    CHECK(test, port.exchange != NULL);
    script.socket = -EMFILE;
    CHECK_EQ_I64(test, exchange_with(port, "/keys", START_MS + BUDGET_MS, &reply), HTTPS_UNREACHABLE);
    CHECK_EQ_U64(test, reply.exchanged, 0);
    CHECK_EQ_U64(test, script.sockets, 1);
    CHECK_EQ_U64(test, script.connects, 0);
}

static void t_a_refused_connect_counts_as_exchanged(ctest_t *test) {
    root_exchanger port = begin();
    https_reply reply;
    script.connect = -ECONNREFUSED;
    CHECK_EQ_I64(test, exchange_with(port, "/keys", START_MS + BUDGET_MS, &reply), HTTPS_UNREACHABLE);
    CHECK_EQ_U64(test, reply.exchanged, 1);
    CHECK_EQ_U64(test, script.connects, 1);
}

static void t_a_handshake_cut_short_counts_as_exchanged(ctest_t *test) {
    root_exchanger port = begin();
    https_reply reply;
    https_outcome outcome;
    script.recv = 0;
    outcome = exchange_with(port, "/keys", START_MS + BUDGET_MS, &reply);
    CHECK(test, outcome == HTTPS_UNREACHABLE || outcome == HTTPS_TLS);
    CHECK_EQ_U64(test, reply.exchanged, 1);
    CHECK(test, script.sends > 0);
    script.socket = -EMFILE;
    CHECK_EQ_I64(test, exchange_with(port, "/keys", START_MS + BUDGET_MS, &reply), HTTPS_UNREACHABLE);
    CHECK_EQ_U64(test, reply.exchanged, 0);
}

static void t_a_passed_deadline_touches_nothing(ctest_t *test) {
    root_exchanger port = begin();
    https_reply reply;
    CHECK_EQ_I64(test, exchange_with(port, "/keys", START_MS, &reply), HTTPS_TIMEOUT);
    CHECK_EQ_U64(test, reply.exchanged, 0);
    CHECK_EQ_U64(test, script.sockets, 0);
}

static void t_a_request_httpsx_refuses_is_a_bad_answer(ctest_t *test) {
    root_exchanger port = begin();
    https_reply reply;
    CHECK_EQ_I64(test, exchange_with(port, "keys", START_MS + BUDGET_MS, &reply), HTTPS_BAD_ANSWER);
    CHECK_EQ_U64(test, reply.exchanged, 0);
    CHECK_EQ_U64(test, script.sockets, 0);
}

static void t_a_missing_net_is_refused(ctest_t *test) {
    CHECK(test, !root_httpsx_init(&transport, NULL, simclock_port(&clock_now), simclock_wall_port(&clock_now)));
    CHECK(test, !root_httpsx_init(NULL, &scripted, simclock_port(&clock_now), simclock_wall_port(&clock_now)));
}

CTEST_SUITE("root_transport",
            {"a_failed_socket_exchanged_nothing", t_a_failed_socket_exchanged_nothing},
            {"a_refused_connect_counts_as_exchanged", t_a_refused_connect_counts_as_exchanged},
            {"a_handshake_cut_short_counts_as_exchanged", t_a_handshake_cut_short_counts_as_exchanged},
            {"a_passed_deadline_touches_nothing", t_a_passed_deadline_touches_nothing},
            {"a_request_httpsx_refuses_is_a_bad_answer", t_a_request_httpsx_refuses_is_a_bad_answer},
            {"a_missing_net_is_refused", t_a_missing_net_is_refused})

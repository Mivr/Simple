#include <errno.h>
#include <stdint.h>
#include <string.h>

#include "mbedtls/platform.h"
#include "tls_peer.h"

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/io/rs256/rs256.h"
#include "lib/io/rs256/tests/fixture.h"
#include "lib/io/rs256/tests/vectors.h"
#include "lib/io/tls_stream/tls_stream.h"

enum {
    PIPE_BYTES = 131072,
    CHUNK_BYTES = 4096,
    TLS_HEAP_BYTES = 393216,
    PAYLOAD_BYTES = 64,
    PEER_ROUNDS = 256,
    TLS_PORT = 443,
    CLOCK_MS = 1000,
    DEADLINE_MS = 60000
};

static uint8_t inbox[PIPE_BYTES];
static size_t inbox_len;
static uint8_t peer_received[PIPE_BYTES];
static size_t peer_received_len;
static uint8_t chunk[CHUNK_BYTES];
static _Alignas(16) uint8_t tls_heap[TLS_HEAP_BYTES];
static tls_stream_t stream;

static size_t drain_peer(void) {
    size_t moved = 0;
    size_t len;
    while ((len = tls_peer_take(chunk, sizeof chunk)) > 0 && len <= sizeof inbox - inbox_len) {
        memcpy(inbox + inbox_len, chunk, len);
        inbox_len += len;
        moved += len;
    }
    while ((len = tls_peer_received(chunk, sizeof chunk)) > 0 && len <= sizeof peer_received - peer_received_len) {
        memcpy(peer_received + peer_received_len, chunk, len);
        peer_received_len += len;
        moved += len;
    }
    return moved;
}

static int pipe_connect(tls_stream_tctx_t *ctx, core_str_t host, uint16_t port, uint64_t deadline_ms) {
    (void)ctx;
    (void)host;
    (void)port;
    (void)deadline_ms;
    return 0;
}

static long pipe_send(tls_stream_tctx_t *ctx, const void *buf, size_t len) {
    size_t round;
    size_t moved = 1;
    (void)ctx;
    if (tls_peer_put(buf, len) != 0) {
        return -(long)EIO;
    }
    for (round = 0; round < PEER_ROUNDS && moved > 0; round++) {
        (void)tls_peer_step();
        moved = drain_peer();
    }
    return (long)len;
}

static long pipe_recv(tls_stream_tctx_t *ctx, void *buf, size_t cap) {
    size_t len = cap < inbox_len ? cap : inbox_len;
    (void)ctx;
    if (len == 0) {
        return -(long)EAGAIN;
    }
    memcpy(buf, inbox, len);
    memmove(inbox, inbox + len, inbox_len - len);
    inbox_len -= len;
    return (long)len;
}

static int pipe_wait(tls_stream_tctx_t *ctx, bool for_write, uint64_t deadline_ms) {
    (void)ctx;
    (void)for_write;
    (void)deadline_ms;
    return ETIMEDOUT;
}

static void pipe_close(tls_stream_tctx_t *ctx) {
    (void)ctx;
}

static const tls_stream_transport_ops_t pipe_ops = {pipe_connect, pipe_send, pipe_recv, pipe_wait, pipe_close};

static uint64_t fixed_now_ms(void *ctx) {
    (void)ctx;
    return CLOCK_MS;
}

static const ports_clock_ops_t fixed_clock_ops = {fixed_now_ms};

static uint64_t valid_wall_seconds(void *ctx) {
    (void)ctx;
    return (uint64_t)TLS_PEER_TIME_VALID;
}

static tls_stream_config_t pipe_config(void) {
    tls_stream_config_t config;
    memset(&config, 0, sizeof config);
    config.transport.ops = &pipe_ops;
    config.clock.ops = &fixed_clock_ops;
    config.wall.unix_seconds = valid_wall_seconds;
    config.ca_pem.ptr = tls_peer_ca_pem();
    config.ca_pem.len = strlen(config.ca_pem.ptr) + 1;
    config.heap = tls_heap;
    config.heap_size = sizeof tls_heap;
    return config;
}

static bool read_exactly(ports_stream_t port, uint8_t *out, size_t want) {
    size_t got = 0;
    while (got < want) {
        size_t len = 0;
        if (port.ops->read(port.ctx, out + got, want - got, &len) != PORTS_STREAM_OK || len == 0) {
            return false;
        }
        got += len;
    }
    return true;
}

static bool exchange(ports_stream_t port) {
    uint8_t request[PAYLOAD_BYTES];
    uint8_t answer[PAYLOAD_BYTES];
    uint8_t got[PAYLOAD_BYTES];
    memset(request, 0x3C, sizeof request);
    memset(answer, 0xC3, sizeof answer);
    peer_received_len = 0;
    if (port.ops->write(port.ctx, request, sizeof request) != PORTS_STREAM_OK ||
        peer_received_len != sizeof request || memcmp(peer_received, request, sizeof request) != 0) {
        return false;
    }
    if (tls_peer_send(answer, sizeof answer) != 0) {
        return false;
    }
    (void)drain_peer();
    return read_exactly(port, got, sizeof got) && memcmp(got, answer, sizeof answer) == 0;
}

static void tls_round_trip(ctest_t *t) {
    tls_stream_config_t config = pipe_config();
    ports_stream_t port;
    inbox_len = 0;
    CHECK_EQ_I64(t, tls_peer_start(TLS_PEER_RSA_VALID, TLS_PEER_BOTH_VERSIONS), 0);
    CHECK(t, tls_stream_init(&stream, &config));
    port = tls_stream_port(&stream);
    CHECK_EQ_I64(t, port.ops->connect(port.ctx, core_str_from_cstr(TLS_PEER_HOST), TLS_PORT, DEADLINE_MS),
                 PORTS_STREAM_OK);
    CHECK(t, exchange(port));
    CHECK(t, tls_stream_heap_used(&stream) > 0);
    CHECK_EQ_I64(t, port.ops->close(port.ctx), PORTS_STREAM_OK);
    CHECK_EQ_U64(t, tls_stream_heap_used(&stream), 0);
    tls_stream_deinit(&stream);
    tls_peer_stop();
}

static const vec_sig_t *valid_of(vec_key_id_t key) {
    size_t index;
    for (index = 0; index < vec_valid_count(); index++) {
        if (vec_valid(index)->key == key) {
            return vec_valid(index);
        }
    }
    return vec_valid(0);
}

static void verify_both_sizes(ctest_t *t) {
    CHECK_EQ_I64(t, fixture_verify_vec(valid_of(VEC_KEY_2048)), RS256_OK);
    CHECK_EQ_I64(t, fixture_verify_vec(valid_of(VEC_KEY_4096)), RS256_OK);
    CHECK_EQ_I64(t, fixture_verify_vec(vec_forged(VEC_FORGED_NO_NULL)), RS256_E_BAD);
}

static void t_a_tls_exchange_works_after_verify(ctest_t *t) {
    verify_both_sizes(t);
    tls_round_trip(t);
}

static void t_verify_works_after_a_tls_exchange(ctest_t *t) {
    tls_round_trip(t);
    CHECK(t, mbedtls_calloc(1, 16) == NULL);
    verify_both_sizes(t);
}

static void t_verify_and_tls_exchanges_alternate_in_one_process(ctest_t *t) {
    size_t round;
    for (round = 0; round < 3; round++) {
        verify_both_sizes(t);
        tls_round_trip(t);
    }
    verify_both_sizes(t);
    CHECK(t, mbedtls_calloc(1, 16) == NULL);
}

CTEST_SUITE("rs256_tls_mix", {"a_tls_exchange_works_after_verify", t_a_tls_exchange_works_after_verify},
            {"verify_works_after_a_tls_exchange", t_verify_works_after_a_tls_exchange},
            {"verify_and_tls_exchanges_alternate_in_one_process",
             t_verify_and_tls_exchanges_alternate_in_one_process})

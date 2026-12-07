/* Behaviour pinned through the header that the other suites leave open: the transport's error classes when they
 * arrive before the deadline, trust anchors and arena exhaustion failing before any transport connection, storage
 * that is not clean, the const accessors on objects that are not valid, and the port view. */
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tls_peer.h"
#include "lib/io/tls_stream/tests/kit.h"

static tls_stream_t g_s;

static ports_stream_err_t open_ec(ports_stream_t *p)
{
    return tls_stream_kit_open(&g_s, p, (kit_dial){TLS_PEER_EC_VALID, false, kit_ca_root(), TLS_PEER_HOST, KIT_DEADLINE});
}

/* ---- transport errors before the deadline ---- */

static void connect_fails_with(ctest_t *t, int err, ports_stream_err_t want)
{
    ports_stream_t p;
    tls_stream_kit_reset();
    kit()->fail_op = KIT_OP_CONNECT;
    kit()->fail_nth = 1;
    kit()->fail_err = err;
    CHECK_EQ_I64(t, open_ec(&p), want);
    CHECK(t, tls_stream_kit_now() < KIT_DEADLINE);
    CHECK_EQ_U64(t, kit()->calls[KIT_OP_CONNECT], 1);
    CHECK_EQ_U64(t, kit()->calls[KIT_OP_CLOSE], 0);
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_E_CLOSED);
    kit_done(&g_s);
}

static void t_transport_connect_etimedout_before_the_deadline_is_timeout(ctest_t *t)
{
    connect_fails_with(t, ETIMEDOUT, PORTS_STREAM_E_TIMEOUT);
}

/* An EINTR is retried, unless the deadline passed meanwhile: then it is a TIMEOUT and the transport is not called again. */
static void t_an_interrupted_connect_is_retried_only_while_the_deadline_has_not_passed(ctest_t *t)
{
    ports_stream_t p;
    tls_stream_kit_reset();
    kit()->fail_op = KIT_OP_CONNECT;
    kit()->fail_nth = 1;
    kit()->fail_err = EINTR;
    CHECK_EQ_I64(t, open_ec(&p), PORTS_STREAM_OK); /* retried at once: the second connect works */
    CHECK_EQ_U64(t, kit()->calls[KIT_OP_CONNECT], 2);
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_OK);
    kit_done(&g_s);
    tls_stream_kit_reset();
    kit()->fail_op = KIT_OP_CONNECT;
    kit()->fail_nth = 1;
    kit()->fail_err = EINTR;
    kit()->connect_advance_ms = KIT_DEADLINE; /* the interrupted attempt took until the deadline */
    CHECK_EQ_I64(t, open_ec(&p), PORTS_STREAM_E_TIMEOUT);
    CHECK_EQ_U64(t, kit()->calls[KIT_OP_CONNECT], 1);
    CHECK_EQ_U64(t, kit()->calls[KIT_OP_CLOSE], 0);
    kit_done(&g_s);
}

static void t_transport_connect_other_errno_is_net(ctest_t *t)
{
    connect_fails_with(t, ECONNREFUSED, PORTS_STREAM_E_NET);
    connect_fails_with(t, EHOSTUNREACH, PORTS_STREAM_E_NET);
}

static void t_a_failed_wait_for_reading_ends_the_read(ctest_t *t)
{
    ports_stream_t p;
    unsigned char b[8];
    size_t n = 0;
    tls_stream_kit_reset();
    CHECK_EQ_I64(t, open_ec(&p), PORTS_STREAM_OK);
    kit()->fail_op = KIT_OP_WAIT;
    kit()->fail_nth = kit()->calls[KIT_OP_WAIT] + 1u;
    kit()->fail_err = ECONNRESET;
    /* nothing to read: the transport says EAGAIN, the adapter waits, the wait fails */
    CHECK_EQ_I64(t, p.ops->read(p.ctx, b, sizeof b, &n), PORTS_STREAM_E_NET);
    CHECK_EQ_U64(t, kit()->calls[KIT_OP_WAIT], kit()->fail_nth);
    CHECK_EQ_I64(t, p.ops->read(p.ctx, b, sizeof b, &n), PORTS_STREAM_E_NET); /* sticky */
    CHECK_EQ_U64(t, kit()->calls[KIT_OP_WAIT], kit()->fail_nth);
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_OK);
    kit_done(&g_s);
}

static void t_a_failed_wait_for_writing_ends_the_write(ctest_t *t)
{
    ports_stream_t p;
    unsigned char b[64];
    tls_stream_kit_reset();
    CHECK_EQ_I64(t, open_ec(&p), PORTS_STREAM_OK);
    kit_fill(b, sizeof b, 1);
    kit()->fail_op = KIT_OP_SEND;
    kit()->fail_nth = kit()->calls[KIT_OP_SEND] + 1u;
    kit()->fail_err = EAGAIN; /* the buffer is full: the adapter waits */
    kit()->wait_timeout = true;
    CHECK_EQ_I64(t, p.ops->write(p.ctx, b, sizeof b), PORTS_STREAM_E_TIMEOUT);
    CHECK_EQ_U64(t, kit()->wait_write_calls, 1);
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_OK);
    kit_done(&g_s);
}

/* ---- trust anchors and the arena fail before any transport connection ---- */

static void ca_fails_early(ctest_t *t, core_str_t ca, ports_stream_err_t want)
{
    ports_stream_t p;
    CHECK_EQ_I64(t, tls_stream_kit_open(&g_s, &p, (kit_dial){TLS_PEER_EC_VALID, false, ca, TLS_PEER_HOST, KIT_DEADLINE}), want);
    CHECK_EQ_U64(t, kit()->calls[KIT_OP_CONNECT], 0);
    CHECK_EQ_U64(t, tls_stream_heap_used(&g_s), 0);
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_E_CLOSED);
    kit_done(&g_s);
}

static void t_unparsable_and_blank_bundles_make_no_connection(ctest_t *t)
{
    tls_stream_kit_reset();
    ca_fails_early(t, kit_ca_garbage(), PORTS_STREAM_E_TLS);
    tls_stream_kit_reset();
    ca_fails_early(t, kit_ca_blank(), PORTS_STREAM_E_TLS);
}

static void t_a_bundle_that_does_not_fit_the_arena_makes_no_connection(ctest_t *t)
{
    tls_stream_kit_reset();
    kit()->heap_size = TLS_STREAM_HEAP_MIN;
    ca_fails_early(t, kit_ca_repeated(300), PORTS_STREAM_E_NET);
}

/* One trust-anchor block bigger than the whole arena: the arena ran out, which is NET, not a bad bundle (TLS). */
#define HUGE_BODY 140000u
static char g_huge[HUGE_BODY + HUGE_BODY / 64u + 128u];

static core_str_t huge_block(void)
{
    static const char head[] = "-----BEGIN CERTIFICATE-----\n";
    static const char tail[] = "-----END CERTIFICATE-----\n";
    size_t n = sizeof head - 1u;
    size_t i;
    core_str_t r;
    memcpy(g_huge, head, n);
    for (i = 0; i < HUGE_BODY; i++) {
        g_huge[n++] = 'A';
        if (i % 64u == 63u) {
            g_huge[n++] = '\n';
        }
    }
    g_huge[n++] = '\n';
    memcpy(g_huge + n, tail, sizeof tail - 1u);
    n += sizeof tail - 1u;
    g_huge[n++] = '\0';
    r.ptr = g_huge;
    r.len = n;
    return r;
}

static void t_a_trust_anchor_bigger_than_the_arena_is_net(ctest_t *t)
{
    tls_stream_kit_reset();
    kit()->heap_size = TLS_STREAM_HEAP_MIN;
    ca_fails_early(t, huge_block(), PORTS_STREAM_E_NET);
}

/* A bundle that is parsed but leaves too little of the arena for the session's buffers: the failure is NET and comes
 * before the transport connects (the arena measured with mbedTLS 3.6.7: 40 certificates already leave too little). */
static void t_an_arena_that_runs_out_after_the_bundle_makes_no_connection(ctest_t *t)
{
    size_t copies;
    for (copies = 40; copies <= 50; copies += 5) {
        tls_stream_kit_reset();
        kit()->heap_size = TLS_STREAM_HEAP_MIN;
        ca_fails_early(t, kit_ca_repeated(copies), PORTS_STREAM_E_NET);
    }
}

/* ---- storage ---- */

static void t_init_accepts_dirty_storage(ctest_t *t)
{
    ports_stream_t p;
    tls_stream_kit_reset();
    memset(&g_s, 0xFF, sizeof g_s);
    CHECK_EQ_I64(t, open_ec(&p), PORTS_STREAM_OK);
    CHECK(t, tls_stream_kit_exchange(p, 100, 100, 100));
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_OK);
    kit_done(&g_s);
}

static void t_a_failed_init_leaves_a_used_object_unusable(ctest_t *t)
{
    ports_stream_t p;
    tls_stream_config_t bad;
    unsigned char b[4];
    size_t n = 0;
    tls_stream_kit_reset();
    CHECK_EQ_I64(t, open_ec(&p), PORTS_STREAM_OK);
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_OK);
    bad = tls_stream_kit_config(kit_ca_root());
    bad.heap_size = TLS_STREAM_HEAP_MIN - 1u;
    CHECK(t, !tls_stream_init(&g_s, &bad));
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_E_ARG);
    CHECK_EQ_I64(t, p.ops->read(p.ctx, b, sizeof b, &n), PORTS_STREAM_E_ARG);
    CHECK_EQ_I64(t, p.ops->connect(p.ctx, core_str_from_cstr(TLS_PEER_HOST), 443, 0), PORTS_STREAM_E_ARG);
    CHECK(t, !tls_stream_init(&g_s, NULL));
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_E_ARG);
    kit_done(&g_s);
}

static void t_deinit_wipes_the_object(ctest_t *t)
{
    ports_stream_t p;
    size_t i;
    size_t nonzero = 0;
    tls_stream_kit_reset();
    CHECK_EQ_I64(t, open_ec(&p), PORTS_STREAM_OK);
    CHECK(t, tls_stream_kit_exchange(p, 100, 100, 100));
    tls_stream_deinit(&g_s); /* closes the open connection, then wipes */
    for (i = 0; i < sizeof g_s.opaque.bytes; i++) {
        nonzero += g_s.opaque.bytes[i] != 0u ? 1u : 0u;
    }
    CHECK_EQ_U64(t, nonzero, 0);
    CHECK_EQ_U64(t, kit()->calls[KIT_OP_CLOSE], 1);
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_E_ARG);
    kit_peer_stop();
}

static void t_const_accessors_ignore_objects_that_are_not_valid(ctest_t *t)
{
    memset(&g_s, 0xFF, sizeof g_s);
    CHECK(t, tls_stream_version(&g_s) == NULL);
    CHECK_EQ_U64(t, tls_stream_heap_used(&g_s), 0);
    CHECK_EQ_U64(t, tls_stream_heap_peak(&g_s), 0);
    memset(&g_s, 0, sizeof g_s);
    CHECK(t, tls_stream_version(&g_s) == NULL);
    CHECK_EQ_U64(t, tls_stream_heap_peak(&g_s), 0);
    CHECK(t, tls_stream_version(NULL) == NULL);
    CHECK_EQ_U64(t, tls_stream_heap_used(NULL), 0);
    CHECK_EQ_U64(t, tls_stream_heap_peak(NULL), 0);
}

static void t_the_port_view_names_the_object_and_survives_null(ctest_t *t)
{
    ports_stream_t p = tls_stream_port(&g_s);
    ports_stream_t q = tls_stream_port(NULL);
    unsigned char b[4];
    size_t n = 0;
    CHECK(t, p.ctx == &g_s);
    CHECK(t, q.ctx == NULL);
    CHECK(t, p.ops != NULL && p.ops == q.ops);
    if (q.ops == NULL) {
        return;
    }
    CHECK(t, q.ops->connect != NULL && q.ops->write != NULL && q.ops->read != NULL && q.ops->close != NULL);
    CHECK_EQ_I64(t, q.ops->connect(q.ctx, core_str_from_cstr("h"), 443, 0), PORTS_STREAM_E_ARG);
    CHECK_EQ_I64(t, q.ops->write(q.ctx, b, sizeof b), PORTS_STREAM_E_ARG);
    CHECK_EQ_I64(t, q.ops->read(q.ctx, b, sizeof b, &n), PORTS_STREAM_E_ARG);
    CHECK_EQ_I64(t, q.ops->close(q.ctx), PORTS_STREAM_E_ARG);
}

CTEST_SUITE("tls_stream_gap",
    { "transport_connect_etimedout_before_the_deadline_is_timeout", t_transport_connect_etimedout_before_the_deadline_is_timeout },
    { "interrupted_connect_retries_until_the_deadline", t_an_interrupted_connect_is_retried_only_while_the_deadline_has_not_passed },
    { "a_trust_anchor_bigger_than_the_arena_is_net", t_a_trust_anchor_bigger_than_the_arena_is_net },
    { "transport_connect_other_errno_is_net", t_transport_connect_other_errno_is_net },
    { "a_failed_wait_for_reading_ends_the_read", t_a_failed_wait_for_reading_ends_the_read },
    { "a_failed_wait_for_writing_ends_the_write", t_a_failed_wait_for_writing_ends_the_write },
    { "unparsable_and_blank_bundles_make_no_connection", t_unparsable_and_blank_bundles_make_no_connection },
    { "a_bundle_that_does_not_fit_the_arena_makes_no_connection", t_a_bundle_that_does_not_fit_the_arena_makes_no_connection },
    { "an_arena_that_runs_out_after_the_bundle_makes_no_connection", t_an_arena_that_runs_out_after_the_bundle_makes_no_connection },
    { "init_accepts_dirty_storage", t_init_accepts_dirty_storage },
    { "a_failed_init_leaves_a_used_object_unusable", t_a_failed_init_leaves_a_used_object_unusable },
    { "deinit_wipes_the_object", t_deinit_wipes_the_object },
    { "const_accessors_ignore_objects_that_are_not_valid", t_const_accessors_ignore_objects_that_are_not_valid },
    { "the_port_view_names_the_object_and_survives_null", t_the_port_view_names_the_object_and_survives_null })

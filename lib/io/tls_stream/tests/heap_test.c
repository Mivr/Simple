/* The arena allocator, observed through the header only: what fits in an arena of a given size and alignment
 * (connect works or fails with NET, and the arena is whole again afterwards), the accounting tls_stream_heap_used()
 * and tls_stream_heap_peak() expose, and the allocator hooks mbedTLS calls (mbedtls_calloc / mbedtls_free), which
 * are the module's documented process-global hooks. A tight arena is sized from a measured peak. */
#include <stdalign.h>
#include <stdint.h>
#include <string.h>

#include "mbedtls/platform.h"

#include "ctest/ctest.h"
#include "tls_peer.h"
#include "lib/io/tls_stream/tests/kit.h"

#define ARENA_MAX 300000u
#define BUNDLE_COPIES 40u
#define PTR_MAX 256u

static tls_stream_t g_s;
static alignas(16) unsigned char g_arena[ARENA_MAX + 32u];
static void *g_ptr[PTR_MAX];

static ports_stream_err_t open_on(void *arena, size_t size, ports_stream_t *p)
{
    tls_stream_config_t c;
    tls_stream_kit_reset();
    c = tls_stream_kit_config(kit_ca_repeated(BUNDLE_COPIES));
    c.heap = arena;
    c.heap_size = size;
    if (kit_peer_start(TLS_PEER_EC_VALID, false) != 0 || !tls_stream_init(&g_s, &c)) {
        return PORTS_STREAM_E_ARG;
    }
    *p = tls_stream_port(&g_s);
    return p->ops->connect(p->ctx, core_str_from_cstr(TLS_PEER_HOST), (uint16_t) KIT_PORT, KIT_DEADLINE);
}

/* Connect on the arena and exchange 16 bytes each way; false when connect failed (then it must have failed with NET
 * and returned everything it took). *peak is the arena peak of a session that worked. */
static bool run_on(ctest_t *t, void *arena, size_t size, size_t *peak)
{
    ports_stream_t p;
    ports_stream_err_t e = open_on(arena, size, &p);
    bool ok = e == PORTS_STREAM_OK;
    if (ok) {
        CHECK(t, tls_stream_kit_exchange(p, 16, 16, 16));
        if (peak != NULL) {
            *peak = tls_stream_heap_peak(&g_s);
        }
        CHECK(t, tls_stream_heap_used(&g_s) > 0);
        CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_OK);
    } else {
        CHECK_EQ_I64(t, e, PORTS_STREAM_E_NET);
    }
    CHECK_EQ_U64(t, tls_stream_heap_used(&g_s), 0);
    kit_done(&g_s);
    return ok;
}

/* The smallest working arena: the peak of a roomy session plus what fragmentation costs (measured, mbedTLS 3.6.7,
 * deterministic). */
#define FRAGMENTATION 128u

static size_t measure_least(ctest_t *t)
{
    size_t peak = 0;
    CHECK(t, run_on(t, g_arena, ARENA_MAX, &peak));
    CHECK(t, peak >= TLS_STREAM_HEAP_MIN + 64u && peak < ARENA_MAX);
    CHECK_EQ_U64(t, peak % 16u, 0);
    return peak + FRAGMENTATION;
}

static void t_every_offset_of_an_unaligned_arena_works(ctest_t *t)
{
    size_t off;
    size_t peak = 0;
    for (off = 1; off < 16; off++) {
        CHECK(t, run_on(t, g_arena + off, ARENA_MAX - off, &peak));
        CHECK(t, peak >= TLS_STREAM_HEAP_MIN && peak <= ARENA_MAX - off);
    }
}

static void t_the_least_arena_works_and_one_block_less_fails(ctest_t *t)
{
    size_t least = measure_least(t);
    CHECK(t, run_on(t, g_arena, least, NULL));
    CHECK(t, !run_on(t, g_arena, least - 16u, NULL));
}

static void t_the_usable_size_is_the_aligned_size_minus_the_skew(ctest_t *t)
{
    size_t least = measure_least(t);
    /* offset 15: skew 1, usable (least + 1 - 1); offset 1: skew 15, usable least - 16 */
    CHECK(t, run_on(t, g_arena + 15, least + 1u, NULL));
    CHECK(t, !run_on(t, g_arena + 1, least + 1u, NULL));
    CHECK(t, run_on(t, g_arena + 1, least + 16u, NULL));
    CHECK(t, !run_on(t, g_arena + 8, least + 7u, NULL));
    CHECK(t, run_on(t, g_arena + 8, least + 8u, NULL));
}

static void t_arena_sizes_around_the_least_switch_once(ctest_t *t)
{
    size_t least = measure_least(t);
    size_t s;
    for (s = least - 64u; s <= least + 64u; s += 16u) {
        CHECK_EQ_U64(t, run_on(t, g_arena, s, NULL) ? 1u : 0u, s >= least ? 1u : 0u);
    }
}

/* ---- the hooks, while a connection is open ---- */

static void t_hooks_after_the_connection_is_released_give_nothing(ctest_t *t)
{
    ports_stream_t p;
    CHECK_EQ_I64(t, open_on(g_arena, ARENA_MAX, &p), PORTS_STREAM_OK);
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_OK);
    CHECK(t, mbedtls_calloc(1, 8) == NULL); /* installed by the connect, but nothing is connected now */
    kit_done(&g_s);
}

static void t_overflowing_and_unfittable_requests_give_null(ctest_t *t)
{
    ports_stream_t p;
    size_t used;
    CHECK_EQ_I64(t, open_on(g_arena, ARENA_MAX, &p), PORTS_STREAM_OK);
    used = tls_stream_heap_used(&g_s);
    CHECK(t, mbedtls_calloc(SIZE_MAX / 2u, 4u) == NULL);  /* count * size overflows */
    CHECK(t, mbedtls_calloc(1u, SIZE_MAX - 20u) == NULL); /* the rounding overflows */
    CHECK(t, mbedtls_calloc(1u, SIZE_MAX - 31u) == NULL);
    CHECK(t, mbedtls_calloc(1u, ARENA_MAX) == NULL);      /* does not fit */
    CHECK_EQ_U64(t, tls_stream_heap_used(&g_s), used);
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_OK);
    kit_done(&g_s);
}

static size_t delta_of(size_t before)
{
    return tls_stream_heap_used(&g_s) - before;
}

static void t_a_block_costs_its_payload_rounded_up_plus_a_header(ctest_t *t)
{
    ports_stream_t p;
    size_t u;
    void *a;
    CHECK_EQ_I64(t, open_on(g_arena, ARENA_MAX, &p), PORTS_STREAM_OK);
    u = tls_stream_heap_used(&g_s);
    a = mbedtls_calloc(1, 16);
    CHECK(t, a != NULL);
    CHECK_EQ_U64(t, delta_of(u), 32);
    mbedtls_free(a);
    CHECK_EQ_U64(t, delta_of(u), 0);
    a = mbedtls_calloc(1, 17);
    CHECK_EQ_U64(t, delta_of(u), 48);
    mbedtls_free(a);
    a = mbedtls_calloc(1, 1);
    CHECK_EQ_U64(t, delta_of(u), 32);
    mbedtls_free(a);
    a = mbedtls_calloc(4, 8);
    CHECK_EQ_U64(t, delta_of(u), 48);
    mbedtls_free(a);
    CHECK(t, tls_stream_heap_peak(&g_s) >= tls_stream_heap_used(&g_s) + 48u);
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_OK);
    kit_done(&g_s);
}

/* Take 16-byte blocks until four of them sit next to each other (32 bytes apart); returns the index of the first,
 * or PTR_MAX when it never happened. */
static size_t four_in_a_row(size_t *count)
{
    size_t n;
    size_t run = 1;
    for (n = 0; n < PTR_MAX; n++) {
        g_ptr[n] = mbedtls_calloc(1, 16);
        if (g_ptr[n] == NULL) {
            break;
        }
        run = n > 0 && (unsigned char *) g_ptr[n] == (unsigned char *) g_ptr[n - 1] + 32 ? run + 1u : 1u;
        if (run == 4u) {
            *count = n + 1u;
            return n - 3u;
        }
    }
    *count = n;
    return PTR_MAX;
}

static void release_all(size_t count)
{
    size_t i;
    for (i = 0; i < count; i++) {
        mbedtls_free(g_ptr[i]);
    }
}

static void t_neighbouring_free_blocks_merge_and_an_exact_fit_is_reused(ctest_t *t)
{
    ports_stream_t p;
    size_t count = 0;
    size_t a;
    unsigned char *pa;
    void *big;
    void *again;
    CHECK_EQ_I64(t, open_on(g_arena, ARENA_MAX, &p), PORTS_STREAM_OK);
    a = four_in_a_row(&count);
    CHECK(t, a < PTR_MAX);
    if (a == PTR_MAX) {
        release_all(count);
        CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_OK);
        kit_done(&g_s);
        return;
    }
    pa = g_ptr[a];
    /* a hole of exactly one block is reused by a request of exactly its size */
    mbedtls_free(g_ptr[a + 1]);
    again = mbedtls_calloc(1, 16);
    CHECK(t, again == pa + 32);
    /* two neighbouring holes become one block: a request for both fits there, not elsewhere */
    mbedtls_free(again);
    mbedtls_free(g_ptr[a + 2]);
    big = mbedtls_calloc(1, 48);
    CHECK(t, big == pa + 32);
    mbedtls_free(big);
    /* the merged block is split again: a block of one size leaves the rest for the next one */
    again = mbedtls_calloc(1, 16);
    CHECK(t, again == pa + 32);
    big = mbedtls_calloc(1, 16);
    CHECK(t, big == pa + 64);
    mbedtls_free(again);
    mbedtls_free(big);
    g_ptr[a + 1] = NULL;
    g_ptr[a + 2] = NULL;
    release_all(count);
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_OK);
    CHECK_EQ_U64(t, tls_stream_heap_used(&g_s), 0);
    kit_done(&g_s);
}

static void t_a_hole_larger_than_the_request_is_split_and_accounted(ctest_t *t)
{
    ports_stream_t p;
    size_t count = 0;
    size_t a;
    size_t u;
    unsigned char *pa;
    void *x;
    CHECK_EQ_I64(t, open_on(g_arena, ARENA_MAX, &p), PORTS_STREAM_OK);
    a = four_in_a_row(&count);
    CHECK(t, a < PTR_MAX);
    if (a < PTR_MAX) {
        pa = g_ptr[a];
        mbedtls_free(g_ptr[a + 1]);
        mbedtls_free(g_ptr[a + 2]);
        g_ptr[a + 1] = NULL;
        g_ptr[a + 2] = NULL;
        u = tls_stream_heap_used(&g_s);
        x = mbedtls_calloc(1, 16); /* a 64-byte hole, 32 requested: the other 32 stay free */
        CHECK(t, x == pa + 32);
        CHECK_EQ_U64(t, delta_of(u), 32);
        mbedtls_free(x);
    }
    release_all(count);
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_OK);
    CHECK_EQ_U64(t, tls_stream_heap_used(&g_s), 0);
    kit_done(&g_s);
}

CTEST_SUITE("tls_stream_heap",
    { "every_offset_of_an_unaligned_arena_works", t_every_offset_of_an_unaligned_arena_works },
    { "the_least_arena_works_and_one_block_less_fails", t_the_least_arena_works_and_one_block_less_fails },
    { "the_usable_size_is_the_aligned_size_minus_the_skew", t_the_usable_size_is_the_aligned_size_minus_the_skew },
    { "arena_sizes_around_the_least_switch_once", t_arena_sizes_around_the_least_switch_once },
    { "hooks_after_the_connection_is_released_give_nothing", t_hooks_after_the_connection_is_released_give_nothing },
    { "overflowing_and_unfittable_requests_give_null", t_overflowing_and_unfittable_requests_give_null },
    { "a_block_costs_its_payload_rounded_up_plus_a_header", t_a_block_costs_its_payload_rounded_up_plus_a_header },
    { "neighbouring_free_blocks_merge_and_an_exact_fit_is_reused", t_neighbouring_free_blocks_merge_and_an_exact_fit_is_reused },
    { "a_hole_larger_than_the_request_is_split_and_accounted", t_a_hole_larger_than_the_request_is_split_and_accounted })

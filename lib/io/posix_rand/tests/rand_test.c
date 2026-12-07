/* posix_rand: the ports_random_t adapter, through its port tables, over a scripted getrandom seam and over the real
 * table. Public header only. */
#include <errno.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/ports/ports.h"
#include "lib/io/posix_rand/posix_rand.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))
#define MAXCALLS 64u
#define FILL 0xAAu
#define CANARY 0x5Cu
#define GUARD 16u

/* One scripted step: rc >= 0 is "return rc bytes" (the fake stores min(rc, len) pattern bytes and returns exactly rc,
 * even above len), rc < 0 is returned as the error and nothing is stored. After the script the fake returns `len`
 * (a full read). */
typedef struct fake_t {
    const int64_t *script;
    size_t n;
    size_t calls;
    size_t consumed; /* pattern bytes stored so far */
    bool sparse;     /* store only the first and last byte of a call (for the huge request) */
    void *seen_ctx;
    uintptr_t base;  /* start of the caller buffer, for offsets */
    size_t req_off[MAXCALLS];
    size_t req_len[MAXCALLS];
} fake_t;

static uint8_t pat(size_t i) { return (uint8_t)(i * 37u + 11u); }

static int64_t fake_get(void *ctx, uint8_t *buf, size_t len) {
    fake_t *f = ctx;
    size_t k = f->calls++;
    if (k < MAXCALLS) {
        f->req_off[k] = (size_t)((uintptr_t)buf - f->base);
        f->req_len[k] = len;
    }
    int64_t rc = k < f->n ? f->script[k] : (int64_t)len;
    if (rc < 0) {
        return rc;
    }
    size_t store = (size_t)rc < len ? (size_t)rc : len;
    uint8_t *b = buf;
    if (f->sparse) {
        if (store > 0) {
            b[0] = pat(f->consumed);
            b[store - 1u] = pat(f->consumed + store - 1u);
        }
    } else {
        for (size_t i = 0; i < store; i++) {
            b[i] = pat(f->consumed + i);
        }
    }
    f->consumed += store;
    return rc;
}

static const prand_sys_t k_fake = {fake_get};

static fake_t g_fake;
static prand_t g_rand;

static ports_random_t start(ctest_t *t, const int64_t *script, size_t n, const void *base) {
    memset(&g_fake, 0, sizeof g_fake);
    g_fake.script = script;
    g_fake.n = n;
    g_fake.base = (uintptr_t)base;
    CHECK(t, prand_init(&g_rand, &k_fake, &g_fake));
    return prand_port_over(&g_rand);
}

static ports_random_err_t fill(ports_random_t p, void *buf, size_t len) { return p.ops->fill(p.ctx, buf, len); }

/* A buffer with guard bytes on both sides, prefilled with FILL. */
typedef struct gbuf_t {
    uint8_t pre[GUARD];
    uint8_t data[300];
    uint8_t post[GUARD];
} gbuf_t;

static void gbuf_prepare(gbuf_t *g) {
    memset(g->pre, CANARY, sizeof g->pre);
    memset(g->data, FILL, sizeof g->data);
    memset(g->post, CANARY, sizeof g->post);
}

static bool guards_ok(const gbuf_t *g) {
    for (size_t i = 0; i < GUARD; i++) {
        if (g->pre[i] != CANARY || g->post[i] != CANARY) {
            return false;
        }
    }
    return true;
}

static bool pattern_ok(const uint8_t *b, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (b[i] != pat(i)) {
            return false;
        }
    }
    return true;
}

static bool all_eq(const uint8_t *b, size_t len, uint8_t v) {
    for (size_t i = 0; i < len; i++) {
        if (b[i] != v) {
            return false;
        }
    }
    return true;
}

static bool all_zero_or_untouched_tail(const gbuf_t *g, size_t len) {
    return all_eq(g->data, len, 0) && all_eq(g->data + len, sizeof g->data - len, FILL);
}

/* ---- init / port shape --------------------------------------------------------------------------------- */

static void t_init_validates_and_makes_no_seam_call(ctest_t *t) {
    prand_t r;
    prand_sys_t hole = {NULL};
    memset(&r, 0x77, sizeof r);
    memset(&g_fake, 0, sizeof g_fake);
    CHECK(t, !prand_init(NULL, &k_fake, &g_fake));
    CHECK(t, !prand_init(&r, NULL, &g_fake));
    CHECK(t, !prand_init(&r, &hole, &g_fake));
    CHECK_EQ_U64(t, ((unsigned char *)&r)[0], 0x77); /* untouched on failure */
    CHECK(t, prand_init(&r, &k_fake, &g_fake));
    CHECK(t, prand_init(&r, &k_fake, NULL)); /* a NULL context is fine */
    CHECK_EQ_U64(t, g_fake.calls, 0);
}

static void t_port_tables_are_complete_and_shared(ctest_t *t) {
    ports_random_t a = prand_port();
    ports_random_t b = prand_port();
    CHECK(t, a.ops != NULL && a.ops->fill != NULL);
    CHECK(t, a.ops == b.ops);
    prand_t r;
    CHECK(t, prand_init(&r, &k_fake, &g_fake));
    ports_random_t c = prand_port_over(&r);
    ports_random_t d = prand_port_over(&r);
    CHECK(t, c.ops != NULL && c.ops->fill != NULL);
    CHECK(t, c.ops == d.ops);
    CHECK(t, c.ctx == (void *)&r);
}

/* ---- argument handling --------------------------------------------------------------------------------- */

static void t_zero_length_is_ok_and_touches_nothing(ctest_t *t) {
    ports_random_t p = start(t, NULL, 0, NULL);
    CHECK_EQ_I64(t, fill(p, NULL, 0), PORTS_RANDOM_OK);
    gbuf_t g;
    gbuf_prepare(&g);
    CHECK_EQ_I64(t, fill(p, g.data, 0), PORTS_RANDOM_OK);
    CHECK_EQ_U64(t, g_fake.calls, 0);
    CHECK(t, guards_ok(&g) && all_eq(g.data, sizeof g.data, FILL));
    ports_random_t real = prand_port(); /* the real port too */
    CHECK_EQ_I64(t, fill(real, NULL, 0), PORTS_RANDOM_OK);
    CHECK_EQ_I64(t, fill(real, g.data, 0), PORTS_RANDOM_OK);
    CHECK(t, all_eq(g.data, sizeof g.data, FILL));
}

static void t_null_buffer_is_an_arg_error_without_a_seam_call(ctest_t *t) {
    ports_random_t p = start(t, NULL, 0, NULL);
    CHECK_EQ_I64(t, fill(p, NULL, 1), PORTS_RANDOM_E_ARG);
    CHECK_EQ_I64(t, fill(p, NULL, 4096), PORTS_RANDOM_E_ARG);
    CHECK_EQ_U64(t, g_fake.calls, 0);
    CHECK_EQ_I64(t, fill(prand_port(), NULL, 16), PORTS_RANDOM_E_ARG);
}

/* ---- the happy paths ----------------------------------------------------------------------------------- */

static void t_fills_exactly_len_bytes_in_order(ctest_t *t) {
    static const size_t lens[] = {1, 2, 31, 32, 100, 300};
    for (size_t i = 0; i < N(lens); i++) {
        gbuf_t g;
        gbuf_prepare(&g);
        ports_random_t p = start(t, NULL, 0, g.data);
        CHECK_EQ_I64(t, fill(p, g.data, lens[i]), PORTS_RANDOM_OK);
        CHECK(t, pattern_ok(g.data, lens[i]));
        CHECK(t, all_eq(g.data + lens[i], sizeof g.data - lens[i], FILL)); /* nothing past len */
        CHECK(t, guards_ok(&g));
        CHECK_EQ_U64(t, g_fake.consumed, lens[i]);
        CHECK_EQ_U64(t, g_fake.req_off[0], 0);
        CHECK_EQ_U64(t, g_fake.req_len[0], lens[i]);
    }
}

static void t_context_reaches_the_seam(ctest_t *t) {
    gbuf_t g;
    gbuf_prepare(&g);
    ports_random_t p = start(t, NULL, 0, g.data);
    CHECK(t, p.ctx == (void *)&g_rand);
    CHECK_EQ_I64(t, fill(p, g.data, 8), PORTS_RANDOM_OK); /* the fake dereferences its ctx: a wrong one crashes */
    CHECK_EQ_U64(t, g_fake.calls, 1);
}

static void t_eintr_is_retried(ctest_t *t) {
    static const int64_t s[] = {-EINTR, -EINTR, -EINTR, 40};
    gbuf_t g;
    gbuf_prepare(&g);
    ports_random_t p = start(t, s, N(s), g.data);
    CHECK_EQ_I64(t, fill(p, g.data, 40), PORTS_RANDOM_OK);
    CHECK(t, pattern_ok(g.data, 40));
    CHECK(t, guards_ok(&g));
    CHECK_EQ_U64(t, g_fake.calls, 4);
    for (size_t i = 0; i < 4; i++) {
        CHECK_EQ_U64(t, g_fake.req_off[i], 0); /* same arguments each time */
        CHECK_EQ_U64(t, g_fake.req_len[i], 40);
    }
}

static void t_eintr_amid_short_reads(ctest_t *t) {
    static const int64_t s[] = {10, -EINTR, 5, -EINTR, -EINTR, 25};
    gbuf_t g;
    gbuf_prepare(&g);
    ports_random_t p = start(t, s, N(s), g.data);
    CHECK_EQ_I64(t, fill(p, g.data, 40), PORTS_RANDOM_OK);
    CHECK(t, pattern_ok(g.data, 40));
    CHECK_EQ_U64(t, g_fake.calls, 6);
    CHECK_EQ_U64(t, g_fake.req_off[1], 10); /* an EINTR after progress retries at the same place */
    CHECK_EQ_U64(t, g_fake.req_off[2], 10);
    CHECK_EQ_U64(t, g_fake.req_off[5], 15);
}

static void t_short_reads_are_assembled_in_order(ctest_t *t) {
    static const int64_t s[] = {1, 7, 2, 1, 29};
    gbuf_t g;
    gbuf_prepare(&g);
    ports_random_t p = start(t, s, N(s), g.data);
    CHECK_EQ_I64(t, fill(p, g.data, 40), PORTS_RANDOM_OK);
    CHECK(t, pattern_ok(g.data, 40)); /* bytes sit in arrival order, no gaps, no overlap */
    CHECK(t, all_eq(g.data + 40, sizeof g.data - 40, FILL));
    CHECK(t, guards_ok(&g));
    CHECK_EQ_U64(t, g_fake.calls, 5);
    static const size_t off[] = {0, 1, 8, 10, 11};
    for (size_t i = 0; i < N(off); i++) {
        CHECK_EQ_U64(t, g_fake.req_off[i], off[i]); /* each call continues where the last one stopped */
        CHECK_EQ_U64(t, g_fake.req_len[i], 40 - off[i]);
    }
}

static void t_one_byte_at_a_time_works(ctest_t *t) {
    static int64_t s[100];
    for (size_t i = 0; i < N(s); i++) {
        s[i] = 1;
    }
    gbuf_t g;
    gbuf_prepare(&g);
    ports_random_t p = start(t, s, N(s), g.data);
    CHECK_EQ_I64(t, fill(p, g.data, 100), PORTS_RANDOM_OK);
    CHECK(t, pattern_ok(g.data, 100));
    CHECK_EQ_U64(t, g_fake.calls, 100);
}

/* ---- failures fail closed ------------------------------------------------------------------------------ */

static void t_enosys_fails_closed(ctest_t *t) {
    static const int64_t s[] = {-ENOSYS};
    gbuf_t g;
    gbuf_prepare(&g);
    ports_random_t p = start(t, s, N(s), g.data);
    CHECK_EQ_I64(t, fill(p, g.data, 64), PORTS_RANDOM_E_FAIL);
    CHECK_EQ_U64(t, g_fake.calls, 1); /* no retry and no fallback source */
    CHECK(t, guards_ok(&g));
    CHECK(t, all_zero_or_untouched_tail(&g, 64));
}

static void t_other_errors_fail_closed_at_once(ctest_t *t) {
    static const int errs[] = {EIO, EFAULT, EINVAL, EAGAIN, EPERM, ENOMEM, EBADF, ENOENT, 200};
    for (size_t i = 0; i < N(errs); i++) {
        const int64_t s[] = {-errs[i], 64, 64};
        gbuf_t g;
        gbuf_prepare(&g);
        ports_random_t p = start(t, s, N(s), g.data);
        CHECK_EQ_I64(t, fill(p, g.data, 64), PORTS_RANDOM_E_FAIL);
        CHECK_EQ_U64(t, g_fake.calls, 1);
        CHECK(t, guards_ok(&g));
        CHECK(t, all_zero_or_untouched_tail(&g, 64));
    }
}

static void t_error_after_progress_zeroes_the_whole_request(ctest_t *t) {
    static const int64_t s[] = {10, 20, -EIO, 64};
    gbuf_t g;
    gbuf_prepare(&g);
    ports_random_t p = start(t, s, N(s), g.data);
    CHECK_EQ_I64(t, fill(p, g.data, 64), PORTS_RANDOM_E_FAIL);
    CHECK_EQ_U64(t, g_fake.calls, 3);
    CHECK(t, guards_ok(&g));
    CHECK(t, all_zero_or_untouched_tail(&g, 64)); /* the 30 delivered bytes are gone too */
}

static void t_a_result_above_the_request_is_a_failure(ctest_t *t) {
    static const int64_t s[] = {41}; /* asked for at most 40 */
    gbuf_t g;
    gbuf_prepare(&g);
    ports_random_t p = start(t, s, N(s), g.data);
    CHECK_EQ_I64(t, fill(p, g.data, 40), PORTS_RANDOM_E_FAIL);
    CHECK(t, guards_ok(&g));
    CHECK(t, all_zero_or_untouched_tail(&g, 40));
    static const int64_t big[] = {INT64_MAX};
    p = start(t, big, N(big), g.data);
    gbuf_prepare(&g);
    CHECK_EQ_I64(t, fill(p, g.data, 40), PORTS_RANDOM_E_FAIL);
    CHECK(t, all_zero_or_untouched_tail(&g, 40));
}

static void t_recovers_after_a_failure(ctest_t *t) {
    static const int64_t s[] = {-EIO};
    gbuf_t g;
    gbuf_prepare(&g);
    ports_random_t p = start(t, s, N(s), g.data);
    CHECK_EQ_I64(t, fill(p, g.data, 16), PORTS_RANDOM_E_FAIL);
    g_fake.consumed = 0;
    CHECK_EQ_I64(t, fill(p, g.data, 16), PORTS_RANDOM_OK); /* script exhausted: full reads; no sticky state */
    CHECK(t, pattern_ok(g.data, 16));
}

/* ---- zero-progress bound ------------------------------------------------------------------------------- */

static void t_zero_reads_forever_fail_after_the_bound(ctest_t *t) {
    static int64_t s[MAXCALLS];
    memset(s, 0, sizeof s); /* every call (and all after) returns 0: the script is all zeros */
    gbuf_t g;
    gbuf_prepare(&g);
    ports_random_t p = start(t, s, N(s), g.data);
    CHECK_EQ_I64(t, fill(p, g.data, 64), PORTS_RANDOM_E_FAIL);
    CHECK_EQ_U64(t, g_fake.calls, PRAND_MAX_ZERO_READS);
    CHECK_EQ_U64(t, PRAND_MAX_ZERO_READS, 16);
    CHECK(t, guards_ok(&g));
    CHECK(t, all_zero_or_untouched_tail(&g, 64));
}

static void t_a_run_of_fewer_zero_reads_than_the_bound_is_tolerated(ctest_t *t) {
    static int64_t s[40];
    memset(s, 0, sizeof s);
    s[15] = 10; /* 15 zeros, then progress */
    s[31] = 5;  /* 15 more zeros, then progress: the run was reset */
    s[32] = 25;
    gbuf_t g;
    gbuf_prepare(&g);
    ports_random_t p = start(t, s, 33, g.data);
    CHECK_EQ_I64(t, fill(p, g.data, 40), PORTS_RANDOM_OK);
    CHECK(t, pattern_ok(g.data, 40));
    CHECK_EQ_U64(t, g_fake.calls, 33);
}

static void t_sixteen_zero_reads_in_a_row_after_progress_fail(ctest_t *t) {
    static int64_t s[40];
    memset(s, 0, sizeof s);
    s[0] = 8; /* progress, then zeros for good */
    gbuf_t g;
    gbuf_prepare(&g);
    ports_random_t p = start(t, s, N(s), g.data);
    CHECK_EQ_I64(t, fill(p, g.data, 64), PORTS_RANDOM_E_FAIL);
    CHECK_EQ_U64(t, g_fake.calls, 1u + PRAND_MAX_ZERO_READS);
    CHECK(t, guards_ok(&g));
    CHECK(t, all_zero_or_untouched_tail(&g, 64));
}

/* ---- large requests ------------------------------------------------------------------------------------ */

#define HUGE_LEN (2u * (size_t)33554431u + 5u)
static uint8_t g_huge[HUGE_LEN]; /* zero-initialised; the sparse fake only writes the ends of each chunk */

static void t_large_request_is_split_into_bounded_calls(ctest_t *t) {
    ports_random_t p = start(t, NULL, 0, g_huge);
    g_fake.sparse = true;
    CHECK_EQ_I64(t, fill(p, g_huge, HUGE_LEN), PORTS_RANDOM_OK);
    CHECK_EQ_U64(t, g_fake.calls, 3);
    static const size_t want_len[] = {33554431u, 33554431u, 5u};
    size_t expect_off = 0;
    for (size_t i = 0; i < 3 && i < g_fake.calls; i++) {
        CHECK_EQ_U64(t, g_fake.req_off[i], expect_off); /* contiguous, in order */
        CHECK_EQ_U64(t, g_fake.req_len[i], want_len[i]);
        expect_off += g_fake.req_len[i];
    }
    CHECK_EQ_U64(t, expect_off, HUGE_LEN);
    CHECK_EQ_U64(t, g_fake.consumed, HUGE_LEN);
    CHECK_EQ_U64(t, PRAND_MAX_CALL, 33554431);
}

static void t_exactly_one_call_limit_is_one_call(ctest_t *t) {
    ports_random_t p = start(t, NULL, 0, g_huge);
    g_fake.sparse = true;
    CHECK_EQ_I64(t, fill(p, g_huge, PRAND_MAX_CALL), PORTS_RANDOM_OK);
    CHECK_EQ_U64(t, g_fake.calls, 1);
    CHECK_EQ_U64(t, g_fake.req_off[0], 0);
    CHECK_EQ_U64(t, g_fake.req_len[0], PRAND_MAX_CALL);
}

/* ---- the real source ----------------------------------------------------------------------------------- */

static void t_real_table_returns_random_bytes(ctest_t *t) {
    uint8_t b[64];
    memset(b, 0, sizeof b);
    CHECK(t, prand_sys_libc.get != NULL);
    int64_t r = prand_sys_libc.get(NULL, b, sizeof b);
    CHECK(t, r >= 1 && r <= (int64_t)sizeof b);
}

static void t_real_port_fills_64_nonzero_bytes_that_differ_between_calls(ctest_t *t) {
    ports_random_t p = prand_port();
    uint8_t a[64];
    uint8_t b[64];
    memset(a, 0, sizeof a);
    memset(b, 0, sizeof b);
    CHECK_EQ_I64(t, fill(p, a, sizeof a), PORTS_RANDOM_OK);
    CHECK_EQ_I64(t, fill(p, b, sizeof b), PORTS_RANDOM_OK);
    CHECK(t, !all_eq(a, sizeof a, 0));
    CHECK(t, !all_eq(b, sizeof b, 0));
    CHECK(t, memcmp(a, b, sizeof a) != 0);
    uint8_t guard[GUARD + 10 + GUARD];
    memset(guard, CANARY, sizeof guard);
    CHECK_EQ_I64(t, fill(p, guard + GUARD, 10), PORTS_RANDOM_OK);
    CHECK(t, all_eq(guard, GUARD, CANARY) && all_eq(guard + GUARD + 10, GUARD, CANARY));
}

CTEST_SUITE("posix_rand",
    {"init_validates_and_makes_no_seam_call", t_init_validates_and_makes_no_seam_call},
    {"port_tables_are_complete_and_shared", t_port_tables_are_complete_and_shared},
    {"zero_length_is_ok_and_touches_nothing", t_zero_length_is_ok_and_touches_nothing},
    {"null_buffer_is_an_arg_error_without_a_seam_call", t_null_buffer_is_an_arg_error_without_a_seam_call},
    {"fills_exactly_len_bytes_in_order", t_fills_exactly_len_bytes_in_order},
    {"context_reaches_the_seam", t_context_reaches_the_seam},
    {"eintr_is_retried", t_eintr_is_retried},
    {"eintr_amid_short_reads", t_eintr_amid_short_reads},
    {"short_reads_are_assembled_in_order", t_short_reads_are_assembled_in_order},
    {"one_byte_at_a_time_works", t_one_byte_at_a_time_works},
    {"enosys_fails_closed", t_enosys_fails_closed},
    {"other_errors_fail_closed_at_once", t_other_errors_fail_closed_at_once},
    {"error_after_progress_zeroes_the_whole_request", t_error_after_progress_zeroes_the_whole_request},
    {"a_result_above_the_request_is_a_failure", t_a_result_above_the_request_is_a_failure},
    {"recovers_after_a_failure", t_recovers_after_a_failure},
    {"zero_reads_forever_fail_after_the_bound", t_zero_reads_forever_fail_after_the_bound},
    {"a_run_of_fewer_zero_reads_than_the_bound_is_tolerated", t_a_run_of_fewer_zero_reads_than_the_bound_is_tolerated},
    {"sixteen_zero_reads_in_a_row_after_progress_fail", t_sixteen_zero_reads_in_a_row_after_progress_fail},
    {"large_request_is_split_into_bounded_calls", t_large_request_is_split_into_bounded_calls},
    {"exactly_one_call_limit_is_one_call", t_exactly_one_call_limit_is_one_call},
    {"real_table_returns_random_bytes", t_real_table_returns_random_bytes},
    {"real_port_fills_64_nonzero_bytes_that_differ_between_calls", t_real_port_fills_64_nonzero_bytes_that_differ_between_calls})

/* posix_clock: the monotonic and wall ports, through their port tables, over scripted seam readings and over the
 * real table. Public header only. */
#include <errno.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/ports/ports.h"
#include "lib/io/posix_clock/posix_clock.h"

typedef struct reading_t {
    int64_t sec;
    int64_t nsec;
    int64_t rc; /* 0 = reading valid, else returned as the error */
} reading_t;

typedef struct chan_t {
    const reading_t *script;
    size_t n;
    size_t calls;
} chan_t;

typedef struct fake_t {
    chan_t ch[2]; /* indexed by clock id */
    size_t total;
    int bad_id; /* count of calls with an id that is neither clock */
} fake_t;

static int64_t fake_gettime(void *ctx, int clock_id, int64_t *sec, int64_t *nsec) {
    fake_t *f = ctx;
    f->total++;
    if (clock_id != POSIX_CLOCK_MONOTONIC && clock_id != POSIX_CLOCK_REALTIME) {
        f->bad_id++;
        return -EINVAL;
    }
    chan_t *c = &f->ch[clock_id];
    if (c->n == 0) {
        c->calls++;
        return -ENODEV;
    }
    const reading_t *r = &c->script[c->calls < c->n ? c->calls : c->n - 1u];
    c->calls++;
    if (r->rc != 0) {
        return r->rc;
    }
    *sec = r->sec;
    *nsec = r->nsec;
    return 0;
}

static const posix_clock_sys_t k_fake = {fake_gettime};

static posix_clock_t g_clk;
static fake_t g_fake;

#define N(a) (sizeof(a) / sizeof((a)[0]))

static void load(chan_t *c, const reading_t *s, size_t n) {
    c->script = s;
    c->n = n;
    c->calls = 0;
}

static void reset_fake(void) { memset(&g_fake, 0, sizeof g_fake); }

static ports_clock_t start_mono(ctest_t *t, const reading_t *s, size_t n) {
    reset_fake();
    load(&g_fake.ch[POSIX_CLOCK_MONOTONIC], s, n);
    CHECK(t, posix_clock_init(&g_clk, &k_fake, &g_fake));
    return posix_clock_port(&g_clk);
}

static ports_wall_t start_wall(ctest_t *t, const reading_t *s, size_t n, int64_t offset_ms) {
    reset_fake();
    load(&g_fake.ch[POSIX_CLOCK_REALTIME], s, n);
    CHECK(t, posix_clock_init(&g_clk, &k_fake, &g_fake));
    posix_clock_set_wall_offset(&g_clk, offset_ms);
    return posix_wall_port(&g_clk);
}

static uint64_t now(ports_clock_t c) { return c.ops->now_ms(c.ctx); }

static ports_wall_err_t utc(ports_wall_t w, ports_wall_time_t *out) { return w.ops->now_utc(w.ctx, out); }

#define SENT_SEC INT64_C(0x5EA15EA15EA1)
#define SENT_MS 0x7777u

static void sentinel(ports_wall_time_t *o) {
    o->sec = SENT_SEC;
    o->ms = SENT_MS;
}

static bool untouched(const ports_wall_time_t *o) { return o->sec == SENT_SEC && o->ms == SENT_MS; }

/* ---- init ---------------------------------------------------------------------------------------------- */

static void t_init_validates_and_makes_no_seam_call(ctest_t *t) {
    static const reading_t one[] = {{1, 0, 0}};
    posix_clock_t c;
    posix_clock_sys_t hole = {NULL};
    memset(&c, 0x77, sizeof c);
    reset_fake();
    load(&g_fake.ch[0], one, 1);
    load(&g_fake.ch[1], one, 1);
    CHECK(t, !posix_clock_init(NULL, &k_fake, &g_fake));
    CHECK(t, !posix_clock_init(&c, NULL, &g_fake));
    CHECK(t, !posix_clock_init(&c, &hole, &g_fake));
    CHECK(t, !posix_clock_init_real(NULL));
    CHECK_EQ_U64(t, ((unsigned char *)&c)[0], 0x77); /* untouched on failure */
    CHECK(t, posix_clock_init(&c, &k_fake, &g_fake));
    CHECK(t, posix_clock_init(&c, &k_fake, NULL)); /* a NULL context is fine */
    posix_clock_set_wall_offset(&c, 5);
    CHECK_EQ_U64(t, g_fake.total, 0);
    CHECK_EQ_U64(t, posix_clock_faults(&c), 0);
    CHECK_EQ_U64(t, posix_clock_faults(NULL), 0);
}

static void t_context_and_clock_id_reach_the_seam(ctest_t *t) {
    static const reading_t m[] = {{2, 0, 0}};
    static const reading_t w[] = {{1700000000, 250000000, 0}};
    reset_fake();
    load(&g_fake.ch[POSIX_CLOCK_MONOTONIC], m, 1);
    load(&g_fake.ch[POSIX_CLOCK_REALTIME], w, 1);
    CHECK(t, posix_clock_init(&g_clk, &k_fake, &g_fake)); /* the fake dereferences its ctx: a wrong ctx crashes */
    ports_clock_t c = posix_clock_port(&g_clk);
    ports_wall_t wc = posix_wall_port(&g_clk);
    CHECK(t, c.ctx == (void *)&g_clk);
    CHECK(t, wc.ctx == (void *)&g_clk);
    CHECK(t, c.ops != NULL && c.ops->now_ms != NULL);
    CHECK(t, wc.ops != NULL && wc.ops->now_utc != NULL);
    CHECK(t, posix_clock_port(&g_clk).ops == c.ops);
    CHECK(t, posix_wall_port(&g_clk).ops == wc.ops);
    CHECK_EQ_U64(t, now(c), 2000);
    CHECK_EQ_U64(t, g_fake.ch[POSIX_CLOCK_MONOTONIC].calls, 1); /* now_ms asked for the monotonic clock only */
    CHECK_EQ_U64(t, g_fake.ch[POSIX_CLOCK_REALTIME].calls, 0);
    ports_wall_time_t o;
    sentinel(&o);
    CHECK_EQ_I64(t, utc(wc, &o), PORTS_WALL_OK);
    CHECK_EQ_I64(t, o.sec, 1700000000);
    CHECK_EQ_U64(t, o.ms, 250);
    CHECK_EQ_U64(t, g_fake.ch[POSIX_CLOCK_MONOTONIC].calls, 1); /* now_utc asked for the realtime clock only */
    CHECK_EQ_U64(t, g_fake.ch[POSIX_CLOCK_REALTIME].calls, 1);
    CHECK_EQ_U64(t, g_fake.bad_id, 0);
}

/* ---- monotonic ----------------------------------------------------------------------------------------- */

static void t_converts_seconds_and_nanoseconds_to_floor_milliseconds(ctest_t *t) {
    static const reading_t s[] = {{0, 1000000, 0},   {0, 1999999, 0},     {5, 123456789, 0}, {5, 999999999, 0},
                                  {6, 0, 0},         {1000, 500000000, 0}, {86400, 1000000, 0}};
    static const uint64_t want[] = {1, 1, 5123, 5999, 6000, 1000500, 86400001};
    ports_clock_t c = start_mono(t, s, N(s));
    for (size_t i = 0; i < N(want); i++) {
        CHECK_EQ_U64(t, now(c), want[i]);
    }
    CHECK_EQ_U64(t, g_fake.total, N(want)); /* exactly one seam call per now_ms */
    CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 0);
}

static void t_never_returns_zero(ctest_t *t) {
    static const reading_t s[] = {{0, 0, 0}, {0, 999999, 0}, {0, 1000000, 0}, {0, 2000000, 0}};
    static const uint64_t want[] = {1, 1, 1, 2};
    ports_clock_t c = start_mono(t, s, N(s));
    for (size_t i = 0; i < N(want); i++) {
        CHECK_EQ_U64(t, now(c), want[i]);
    }
    CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 0);
    /* a fault before any valid reading also gives 1 */
    static const reading_t f[] = {{0, 0, -EINVAL}, {0, 0, -EIO}};
    ports_clock_t d = start_mono(t, f, N(f));
    CHECK_EQ_U64(t, now(d), 1);
    CHECK_EQ_U64(t, now(d), 1);
    CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 2);
    /* an invalid reading before any valid one too */
    static const reading_t v[] = {{-1, 0, 0}, {0, 1000000000, 0}};
    ports_clock_t e = start_mono(t, v, N(v));
    CHECK_EQ_U64(t, now(e), 1);
    CHECK_EQ_U64(t, now(e), 1);
}

static void t_never_decreases(ctest_t *t) {
    static const reading_t s[] = {{10, 0, 0}, {9, 999000000, 0}, {10, 0, 0}, {10, 1000000, 0}, {3, 0, 0}, {11, 0, 0}};
    static const uint64_t want[] = {10000, 10000, 10000, 10001, 10001, 11000};
    ports_clock_t c = start_mono(t, s, N(s));
    for (size_t i = 0; i < N(want); i++) {
        CHECK_EQ_U64(t, now(c), want[i]);
    }
    CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 0); /* going backwards is clamped, not a fault */
}

static void t_seam_error_returns_the_last_value_and_counts_a_fault(ctest_t *t) {
    static const int errs[] = {EINVAL, EFAULT, EPERM, EINTR};
    for (size_t i = 0; i < N(errs); i++) {
        const reading_t s[] = {{0, 0, -errs[i]}, {4, 0, 0}, {0, 0, -errs[i]}, {0, 0, -errs[i]}, {4, 5000000, 0}};
        ports_clock_t c = start_mono(t, s, N(s));
        CHECK_EQ_U64(t, now(c), 1); /* before any valid reading */
        CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 1);
        CHECK_EQ_U64(t, now(c), 4000); /* control: recovers */
        CHECK_EQ_U64(t, now(c), 4000);
        CHECK_EQ_U64(t, now(c), 4000);
        CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 3);
        CHECK_EQ_U64(t, now(c), 4005);
        CHECK_EQ_U64(t, g_fake.total, 5); /* no retry on a fault, even for EINTR */
    }
}

static void t_invalid_readings_are_faults(ctest_t *t) {
    static const reading_t s[] = {{7, 0, 0},         {-1, 0, 0},        {8, -1, 0},         {8, 1000000000, 0},
                                  {INT64_MIN, 0, 0}, {9, INT64_MAX, 0}, {8, 999999999, 0}, {-5, 500000000, 0}};
    static const uint64_t want[] = {7000, 7000, 7000, 7000, 7000, 7000, 8999, 8999};
    ports_clock_t c = start_mono(t, s, N(s));
    for (size_t i = 0; i < N(want); i++) {
        CHECK_EQ_U64(t, now(c), want[i]);
    }
    CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 6); /* -1 sec, -1 nsec, 1e9 nsec, INT64_MIN, huge nsec, -5 sec */
}

static void t_conversion_saturates_instead_of_wrapping(ctest_t *t) {
    /* UINT64_MAX ms = 18446744073709551 s + 615 ms */
    static const reading_t s[] = {{18446744073709550LL, 999000000, 0},
                                  {18446744073709551LL, 0, 0},
                                  {18446744073709551LL, 614999999, 0},
                                  {18446744073709551LL, 615000000, 0},
                                  {18446744073709551LL, 616000000, 0},
                                  {18446744073709551LL, 999999999, 0},
                                  {18446744073709552LL, 0, 0},
                                  {INT64_MAX, 999999999, 0}};
    static const uint64_t want[] = {UINT64_C(18446744073709550999), UINT64_C(18446744073709551000),
                                    UINT64_C(18446744073709551614), UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX,
                                    UINT64_MAX};
    ports_clock_t c = start_mono(t, s, N(s));
    for (size_t i = 0; i < N(want); i++) {
        CHECK_EQ_U64(t, now(c), want[i]);
    }
    CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 0);
}

static void t_saturated_clock_stays_saturated(ctest_t *t) {
    static const reading_t s[] = {{INT64_MAX, 0, 0}, {1, 0, 0}, {INT64_MAX, 0, 0}};
    ports_clock_t c = start_mono(t, s, N(s));
    CHECK_EQ_U64(t, now(c), UINT64_MAX);
    CHECK_EQ_U64(t, now(c), UINT64_MAX);
    CHECK_EQ_U64(t, now(c), UINT64_MAX);
}

static void t_null_clock_monotonic_port_returns_one(ctest_t *t) {
    ports_clock_t c = posix_clock_port(NULL);
    CHECK(t, c.ops != NULL && c.ops->now_ms != NULL);
    CHECK_EQ_U64(t, now(c), 1);
    CHECK_EQ_U64(t, now(c), 1);
    static const reading_t s[] = {{3, 0, 0}};
    ports_clock_t d = start_mono(t, s, 1); /* control: a real object reads */
    CHECK_EQ_U64(t, now(d), 3000);
}

static void t_two_clocks_are_independent(ctest_t *t) {
    static const reading_t sa[] = {{100, 0, 0}, {1, 0, 0}};
    static const reading_t sb[] = {{5, 0, 0}, {6, 0, 0}};
    fake_t fa;
    fake_t fb;
    memset(&fa, 0, sizeof fa);
    memset(&fb, 0, sizeof fb);
    load(&fa.ch[POSIX_CLOCK_MONOTONIC], sa, 2);
    load(&fb.ch[POSIX_CLOCK_MONOTONIC], sb, 2);
    posix_clock_t a;
    posix_clock_t b;
    CHECK(t, posix_clock_init(&a, &k_fake, &fa));
    CHECK(t, posix_clock_init(&b, &k_fake, &fb));
    ports_clock_t pa = posix_clock_port(&a);
    ports_clock_t pb = posix_clock_port(&b);
    CHECK_EQ_U64(t, now(pa), 100000);
    CHECK_EQ_U64(t, now(pb), 5000); /* b's clamp is not a's */
    CHECK_EQ_U64(t, now(pa), 100000);
    CHECK_EQ_U64(t, now(pb), 6000);
}

/* ---- wall ---------------------------------------------------------------------------------------------- */

typedef struct wcase_t {
    int64_t sec;
    int64_t nsec;
    int64_t offset_ms;
    int64_t want_sec;
    unsigned want_ms;
} wcase_t;

static void run_wall_cases(ctest_t *t, const wcase_t *cs, size_t n) {
    for (size_t i = 0; i < n; i++) {
        const reading_t r[] = {{cs[i].sec, cs[i].nsec, 0}};
        ports_wall_t w = start_wall(t, r, 1, cs[i].offset_ms);
        ports_wall_time_t o;
        sentinel(&o);
        CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_OK);
        CHECK_EQ_I64(t, o.sec, cs[i].want_sec);
        CHECK_EQ_U64(t, o.ms, cs[i].want_ms);
        CHECK_EQ_U64(t, g_fake.total, 1);
        CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 0);
    }
}

static void t_wall_converts_reading_with_zero_offset(ctest_t *t) {
    static const wcase_t cs[] = {
        {0, 0, 0, 0, 0},                          /* 1970 is a valid time */
        {0, 999999, 0, 0, 0},                     /* sub-millisecond part dropped */
        {0, 1000000, 0, 0, 1},                    {1700000000, 123456789, 0, 1700000000, 123},
        {1700000000, 999999999, 0, 1700000000, 999}, {1, 0, 0, 1, 0},
    };
    run_wall_cases(t, cs, N(cs));
}

static void t_wall_positive_offset(ctest_t *t) {
    static const wcase_t cs[] = {
        {100, 0, 1, 100, 1},
        {100, 0, 999, 100, 999},
        {100, 0, 1000, 101, 0},
        {100, 250000000, 750, 101, 0},           /* 250 + 750 carries exactly */
        {100, 250999999, 751, 101, 1},           /* 250 + 751 */
        {100, 999000000, 2, 101, 1},
        {100, 500000000, 3600000, 3700, 500},    /* one hour */
        {1700000000, 0, INT64_C(86400000) * 365, 1700000000 + 365 * 86400, 0},
    };
    run_wall_cases(t, cs, N(cs));
}

static void t_wall_negative_offset_floors(ctest_t *t) {
    static const wcase_t cs[] = {
        {100, 500000000, -1, 100, 499},
        {100, 500000000, -500, 100, 0},
        {100, 500000000, -501, 99, 999},           /* borrow */
        {100, 0, -1, 99, 999},
        {100, 0, -1000, 99, 0},
        {100, 0, -1001, 98, 999},
        {100, 0, -100000, 0, 0},                   /* lands exactly on 1970 */
    };
    run_wall_cases(t, cs, N(cs));
}

static void t_wall_before_1970_is_ok_with_floored_negative_seconds(ctest_t *t) {
    static const wcase_t cs[] = {
        {100, 0, -100001, -1, 999},
        {100, 0, -100500, -1, 500},               /* total -500 ms: sec -1, ms 500 */
        {100, 0, -101000, -1, 0},                 /* total -1000 ms */
        {100, 0, -101001, -2, 999},
        {0, 0, -1, -1, 999},
        {0, 0, -1000, -1, 0},
        {0, 0, -1500, -2, 500},
        {0, 0, -86400000, -86400, 0},
        {0, 999000000, -2000, -2, 999},           /* 999 - 2000 = -1001 */
        {1000, 123000000, INT64_C(-5000000), -4000, 123}, /* 1000123 - 5000000 = -3999877 ms */
    };
    run_wall_cases(t, cs, N(cs));
}

static void t_wall_offset_extremes(ctest_t *t) {
    static const wcase_t cs[] = {
        {0, 0, INT64_MIN, INT64_C(-9223372036854776), 192},     /* floor(-9223372036854775808 / 1000) */
        {0, 0, INT64_MAX, INT64_C(9223372036854775), 807},
        {INT64_MAX - 1, 0, 1000, INT64_MAX, 0},                  /* largest representable sec */
        {INT64_MAX, 999000000, 0, INT64_MAX, 999},
        {INT64_MAX, 0, -1000, INT64_MAX - 1, 0},
    };
    run_wall_cases(t, cs, N(cs));
}

static void t_wall_sec_overflow_is_unsynced(ctest_t *t) {
    static const struct {
        int64_t sec, nsec, off;
    } cs[] = {
        {INT64_MAX, 0, 1000},
        {INT64_MAX, 999000000, 1},                  /* 999 + 1 carries into sec */
        {INT64_MAX - 1, 0, 2000},
        {INT64_MAX, 0, INT64_MAX},
    };
    for (size_t i = 0; i < N(cs); i++) {
        const reading_t r[] = {{cs[i].sec, cs[i].nsec, 0}};
        ports_wall_t w = start_wall(t, r, 1, cs[i].off);
        ports_wall_time_t o;
        sentinel(&o);
        CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_E_UNSYNCED);
        CHECK(t, untouched(&o));
        CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 1);
        CHECK_EQ_U64(t, g_fake.total, 1);
    }
}

static void t_wall_offset_can_change_and_reinit_resets_it(ctest_t *t) {
    static const reading_t r[] = {{100, 0, 0}};
    ports_wall_t w = start_wall(t, r, 1, 2500);
    ports_wall_time_t o;
    CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_OK);
    CHECK_EQ_I64(t, o.sec, 102);
    CHECK_EQ_U64(t, o.ms, 500);
    posix_clock_set_wall_offset(&g_clk, -500);
    CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_OK);
    CHECK_EQ_I64(t, o.sec, 99);
    CHECK_EQ_U64(t, o.ms, 500);
    posix_clock_set_wall_offset(&g_clk, 0);
    CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_OK);
    CHECK_EQ_I64(t, o.sec, 100);
    CHECK_EQ_U64(t, o.ms, 0);
    posix_clock_set_wall_offset(&g_clk, 7000);
    CHECK(t, posix_clock_init(&g_clk, &k_fake, &g_fake)); /* re-init: the offset is 0 again */
    CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_OK);
    CHECK_EQ_I64(t, o.sec, 100);
    CHECK_EQ_U64(t, o.ms, 0);
    posix_clock_set_wall_offset(NULL, 5); /* a NULL clock is a no-op, not a crash */
}

static void t_wall_offset_does_not_touch_the_monotonic_port(ctest_t *t) {
    static const reading_t m[] = {{10, 0, 0}, {11, 0, 0}};
    reset_fake();
    load(&g_fake.ch[POSIX_CLOCK_MONOTONIC], m, 2);
    CHECK(t, posix_clock_init(&g_clk, &k_fake, &g_fake));
    posix_clock_set_wall_offset(&g_clk, -INT64_C(5000000));
    ports_clock_t c = posix_clock_port(&g_clk);
    CHECK_EQ_U64(t, now(c), 10000);
    posix_clock_set_wall_offset(&g_clk, INT64_C(5000000));
    CHECK_EQ_U64(t, now(c), 11000);
}

static void t_wall_is_not_clamped(ctest_t *t) {
    static const reading_t r[] = {{1000, 0, 0}, {10, 0, 0}, {1000, 500000000, 0}, {0, 0, 0}};
    static const int64_t want_sec[] = {1000, 10, 1000, 0};
    static const unsigned want_ms[] = {0, 0, 500, 0};
    ports_wall_t w = start_wall(t, r, N(r), 0);
    for (size_t i = 0; i < N(r); i++) {
        ports_wall_time_t o;
        sentinel(&o);
        CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_OK);
        CHECK_EQ_I64(t, o.sec, want_sec[i]);
        CHECK_EQ_U64(t, o.ms, want_ms[i]);
    }
    CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 0);
}

static void t_wall_fault_is_unsynced_leaves_out_untouched_and_counts(ctest_t *t) {
    static const int errs[] = {EINVAL, EIO, EINTR, ENOSYS};
    for (size_t i = 0; i < N(errs); i++) {
        const reading_t r[] = {{0, 0, -errs[i]}, {50, 0, 0}, {0, 0, -errs[i]}};
        ports_wall_t w = start_wall(t, r, N(r), 1);
        ports_wall_time_t o;
        sentinel(&o);
        CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_E_UNSYNCED);
        CHECK(t, untouched(&o));
        CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 1);
        CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_OK); /* control: recovers, no sticky state */
        CHECK_EQ_I64(t, o.sec, 50);
        CHECK_EQ_U64(t, o.ms, 1);
        sentinel(&o);
        CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_E_UNSYNCED);
        CHECK(t, untouched(&o));
        CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 2);
        CHECK_EQ_U64(t, g_fake.total, 3); /* one seam call each, no retry */
    }
}

static void t_wall_invalid_readings_are_unsynced(ctest_t *t) {
    static const reading_t r[] = {{-1, 0, 0}, {5, -1, 0}, {5, 1000000000, 0}, {INT64_MIN, 0, 0}, {5, INT64_MAX, 0},
                                  {-5, 500000000, 0}};
    /* even an offset that would bring a negative reading back to a plausible time does not rescue it */
    ports_wall_t w = start_wall(t, r, N(r), 100000);
    for (size_t i = 0; i < N(r); i++) {
        ports_wall_time_t o;
        sentinel(&o);
        CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_E_UNSYNCED);
        CHECK(t, untouched(&o));
    }
    CHECK_EQ_U64(t, posix_clock_faults(&g_clk), N(r));
}

static void t_faults_counter_is_shared_by_both_ports(ctest_t *t) {
    static const reading_t bad[] = {{0, 0, -EIO}};
    reset_fake();
    load(&g_fake.ch[POSIX_CLOCK_MONOTONIC], bad, 1);
    load(&g_fake.ch[POSIX_CLOCK_REALTIME], bad, 1);
    CHECK(t, posix_clock_init(&g_clk, &k_fake, &g_fake));
    ports_clock_t c = posix_clock_port(&g_clk);
    ports_wall_t w = posix_wall_port(&g_clk);
    ports_wall_time_t o;
    CHECK_EQ_U64(t, now(c), 1);
    CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 1);
    CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_E_UNSYNCED);
    CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 2);
    CHECK_EQ_U64(t, now(c), 1);
    CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 3);
}

static void t_wall_does_not_disturb_the_monotonic_clamp(ctest_t *t) {
    static const reading_t m[] = {{10, 0, 0}, {4, 0, 0}, {12, 0, 0}};
    static const reading_t w[] = {{99999, 0, 0}, {0, 0, -EIO}, {1, 0, 0}};
    reset_fake();
    load(&g_fake.ch[POSIX_CLOCK_MONOTONIC], m, 3);
    load(&g_fake.ch[POSIX_CLOCK_REALTIME], w, 3);
    CHECK(t, posix_clock_init(&g_clk, &k_fake, &g_fake));
    ports_clock_t c = posix_clock_port(&g_clk);
    ports_wall_t wc = posix_wall_port(&g_clk);
    ports_wall_time_t o;
    CHECK_EQ_U64(t, now(c), 10000);
    CHECK_EQ_I64(t, utc(wc, &o), PORTS_WALL_OK);
    CHECK_EQ_U64(t, now(c), 10000);
    CHECK_EQ_I64(t, utc(wc, &o), PORTS_WALL_E_UNSYNCED);
    CHECK_EQ_I64(t, utc(wc, &o), PORTS_WALL_OK);
    CHECK_EQ_I64(t, o.sec, 1);
    CHECK_EQ_U64(t, now(c), 12000);
}

static void t_wall_null_out_is_an_arg_error_without_a_seam_call(ctest_t *t) {
    static const reading_t r[] = {{5, 0, 0}};
    ports_wall_t w = start_wall(t, r, 1, 0);
    CHECK_EQ_I64(t, utc(w, NULL), PORTS_WALL_E_ARG);
    CHECK_EQ_U64(t, g_fake.total, 0);
    CHECK_EQ_U64(t, posix_clock_faults(&g_clk), 0);
    ports_wall_time_t o;
    CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_OK); /* control */
    CHECK_EQ_I64(t, o.sec, 5);
}

static void t_wall_null_clock_is_unsynced(ctest_t *t) {
    ports_wall_t w = posix_wall_port(NULL);
    CHECK(t, w.ops != NULL && w.ops->now_utc != NULL);
    ports_wall_time_t o;
    sentinel(&o);
    CHECK_EQ_I64(t, utc(w, &o), PORTS_WALL_E_UNSYNCED);
    CHECK(t, untouched(&o));
    CHECK_EQ_I64(t, utc(w, NULL), PORTS_WALL_E_ARG);
}

/* ---- the real table ------------------------------------------------------------------------------------ */

static void t_real_table_reads_a_valid_monotonic_time(ctest_t *t) {
    int64_t sec = -1;
    int64_t nsec = -1;
    CHECK(t, posix_clock_sys_libc.gettime != NULL);
    CHECK_EQ_I64(t, posix_clock_sys_libc.gettime(NULL, POSIX_CLOCK_MONOTONIC, &sec, &nsec), 0);
    CHECK(t, sec >= 0);
    CHECK(t, nsec >= 0 && nsec <= 999999999);
    CHECK(t, sec < 1000000000); /* CLOCK_MONOTONIC counts from boot (< 31 years); CLOCK_REALTIME is ~1.7e9 s */
}

static void t_real_table_reads_a_valid_realtime_and_rejects_unknown_ids(ctest_t *t) {
    int64_t sec = -1;
    int64_t nsec = -1;
    int64_t rc = posix_clock_sys_libc.gettime(NULL, POSIX_CLOCK_REALTIME, &sec, &nsec);
    CHECK_EQ_I64(t, rc, 0);
    CHECK(t, nsec >= 0 && nsec <= 999999999);
    CHECK(t, sec >= 0);
    sec = 4242;
    nsec = 4243;
    CHECK(t, posix_clock_sys_libc.gettime(NULL, 12345, &sec, &nsec) < 0);
    CHECK(t, posix_clock_sys_libc.gettime(NULL, -1, &sec, &nsec) < 0);
    CHECK_EQ_I64(t, sec, 4242); /* nothing stored on error */
    CHECK_EQ_I64(t, nsec, 4243);
}

static void t_real_clock_is_at_least_one_and_never_decreases(ctest_t *t) {
    posix_clock_t c;
    CHECK(t, posix_clock_init_real(&c));
    ports_clock_t p = posix_clock_port(&c);
    uint64_t a = now(p);
    uint64_t b = now(p);
    CHECK(t, a >= 1);
    CHECK(t, b >= a);
    uint64_t prev = b;
    for (int i = 0; i < 10000; i++) {
        uint64_t v = now(p);
        CHECK(t, v >= prev);
        prev = v;
    }
    CHECK_EQ_U64(t, posix_clock_faults(&c), 0);
    CHECK(t, a < UINT64_C(1000000000000)); /* ms since boot, not since 1970 */
}

static void t_real_wall_returns_ok_or_unsynced(ctest_t *t) {
    posix_clock_t c;
    CHECK(t, posix_clock_init_real(&c));
    ports_wall_t w = posix_wall_port(&c);
    ports_wall_time_t o;
    sentinel(&o);
    ports_wall_err_t e = utc(w, &o);
    CHECK(t, e == PORTS_WALL_OK || e == PORTS_WALL_E_UNSYNCED);
    if (e == PORTS_WALL_OK) {
        CHECK(t, o.ms <= 999u);
        CHECK(t, o.sec >= 0);
        ports_wall_time_t o2;
        posix_clock_set_wall_offset(&c, 3600000);
        CHECK_EQ_I64(t, utc(w, &o2), PORTS_WALL_OK);
        CHECK(t, o2.sec >= o.sec + 3599 && o2.sec <= o.sec + 3601 + 5);
    } else {
        CHECK(t, untouched(&o));
    }
}

CTEST_SUITE("posix_clock",
    {"init_validates_and_makes_no_seam_call", t_init_validates_and_makes_no_seam_call},
    {"context_and_clock_id_reach_the_seam", t_context_and_clock_id_reach_the_seam},
    {"converts_seconds_and_nanoseconds_to_floor_milliseconds", t_converts_seconds_and_nanoseconds_to_floor_milliseconds},
    {"never_returns_zero", t_never_returns_zero},
    {"never_decreases", t_never_decreases},
    {"seam_error_returns_the_last_value_and_counts_a_fault", t_seam_error_returns_the_last_value_and_counts_a_fault},
    {"invalid_readings_are_faults", t_invalid_readings_are_faults},
    {"conversion_saturates_instead_of_wrapping", t_conversion_saturates_instead_of_wrapping},
    {"saturated_clock_stays_saturated", t_saturated_clock_stays_saturated},
    {"null_clock_monotonic_port_returns_one", t_null_clock_monotonic_port_returns_one},
    {"two_clocks_are_independent", t_two_clocks_are_independent},
    {"wall_converts_reading_with_zero_offset", t_wall_converts_reading_with_zero_offset},
    {"wall_positive_offset", t_wall_positive_offset},
    {"wall_negative_offset_floors", t_wall_negative_offset_floors},
    {"wall_before_1970_is_ok_with_floored_negative_seconds", t_wall_before_1970_is_ok_with_floored_negative_seconds},
    {"wall_offset_extremes", t_wall_offset_extremes},
    {"wall_sec_overflow_is_unsynced", t_wall_sec_overflow_is_unsynced},
    {"wall_offset_can_change_and_reinit_resets_it", t_wall_offset_can_change_and_reinit_resets_it},
    {"wall_offset_does_not_touch_the_monotonic_port", t_wall_offset_does_not_touch_the_monotonic_port},
    {"wall_is_not_clamped", t_wall_is_not_clamped},
    {"wall_fault_is_unsynced_leaves_out_untouched_and_counts", t_wall_fault_is_unsynced_leaves_out_untouched_and_counts},
    {"wall_invalid_readings_are_unsynced", t_wall_invalid_readings_are_unsynced},
    {"faults_counter_is_shared_by_both_ports", t_faults_counter_is_shared_by_both_ports},
    {"wall_does_not_disturb_the_monotonic_clamp", t_wall_does_not_disturb_the_monotonic_clamp},
    {"wall_null_out_is_an_arg_error_without_a_seam_call", t_wall_null_out_is_an_arg_error_without_a_seam_call},
    {"wall_null_clock_is_unsynced", t_wall_null_clock_is_unsynced},
    {"real_table_reads_a_valid_monotonic_time", t_real_table_reads_a_valid_monotonic_time},
    {"real_table_reads_a_valid_realtime_and_rejects_unknown_ids", t_real_table_reads_a_valid_realtime_and_rejects_unknown_ids},
    {"real_clock_is_at_least_one_and_never_decreases", t_real_clock_is_at_least_one_and_never_decreases},
    {"real_wall_returns_ok_or_unsynced", t_real_wall_returns_ok_or_unsynced})

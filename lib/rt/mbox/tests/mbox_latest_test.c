/* Tests for the latest-value slot (mbox_latest_*): init arguments, versions, newest-only reads, argument errors,
 * guard bytes, big copies outside the lock, and no torn snapshot when publishes or reads are interleaved at every
 * seam call of the other side. Public header and the scripted fake osal only. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/mbox/mbox.h"
#include "ctest/ctest.h"

/* The scripted fake osal seam (tests/mbox_fake.c); see the comment there. */
typedef void (*fk_hook_t)(void *arg);
enum { FK_LOCK, FK_UNLOCK, FK_WAIT, FK_SIGNAL, FK_BCAST, FK_MINIT, FK_CINIT, FK_MDESTROY, FK_CDESTROY, FK_VIOL,
       FK_OVERRUN, FK_NCOUNT, FK_TOTAL, FK_HELD };
const ports_osal_t *fk_reset(void);
const ports_osal_t *fk_port_nulled(unsigned entry);
unsigned fk_n(unsigned what);
void fk_wait_step(ports_os_err_t rc, fk_hook_t hook, void *arg);
uint64_t fk_wait_deadline(unsigned i);
void fk_fail_lock(unsigned nth);
void fk_fail_init(bool mutex, bool cond);
void fk_hook_at(unsigned what, unsigned nth, fk_hook_t hook, void *arg);
void fk_watch(const void *p, size_t n);

/* Mutex never held between calls, no protocol violation, every wait was scripted. */
#define CLEAN(t)                                  \
    do {                                          \
        CHECK_EQ_U64((t), fk_n(FK_HELD), 0);      \
        CHECK_EQ_U64((t), fk_n(FK_VIOL), 0);      \
        CHECK_EQ_U64((t), fk_n(FK_OVERRUN), 0);   \
    } while (0)

#define SIZE 64u
#define GUARD 16u
#define GB 0xC3u

typedef struct buf2_t {
    unsigned char pre[GUARD], b[2 * SIZE + 2], post[GUARD];
} buf2_t;
typedef struct out_t {
    unsigned char pre[GUARD], b[SIZE], post[GUARD];
} out_t;

static buf2_t g_buf;
static out_t g_o;
static unsigned char g_snap[SIZE], g_o2[SIZE];
static mbox_latest_t g_l;

static uint64_t mix(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

/* Snapshot v: word 0 is v, words 1..6 are a function of v, word 7 is a checksum of words 0..6. */
static void make_snap(unsigned char *dst, uint64_t v) {
    uint64_t w[8], sum = 0x5EED;
    unsigned i;
    w[0] = v;
    for (i = 1; i < 7; i++) {
        w[i] = mix(v * 8 + i);
    }
    for (i = 0; i < 7; i++) {
        sum = mix(sum ^ w[i]);
    }
    w[7] = sum;
    memcpy(dst, w, sizeof w);
}

/* True iff p[0..SIZE) is exactly snapshot `v`: neither torn nor mixed. */
static bool is_snap(const unsigned char *p, uint64_t v) {
    unsigned char want[SIZE];
    make_snap(want, v);
    return memcmp(p, want, SIZE) == 0;
}

static void pub(uint64_t v) {
    make_snap(g_snap, v);
    mbox_latest_publish(&g_l, g_snap);
}

static bool rd(uint64_t seen, uint64_t *ver) {
    return mbox_latest_read(&g_l, seen, g_o.b, ver);
}

/* Fresh fake, guarded buffers, slot initialised over g_buf.b + off. */
static void open_slot(ctest_t *t, size_t off) {
    fk_reset();
    memset(&g_buf, GB, sizeof g_buf);
    memset(&g_o, GB, sizeof g_o);
    memset(&g_l, 0, sizeof g_l);
    CHECK_EQ_I64(t, mbox_latest_init(&g_l, fk_reset(), g_buf.b + off, SIZE), MBOX_OK);
}

static bool guards_intact(size_t off) {
    unsigned i;
    for (i = 0; i < GUARD; i++) {
        if (g_buf.pre[i] != GB || g_buf.post[i] != GB || g_o.pre[i] != GB || g_o.post[i] != GB) {
            return false;
        }
    }
    for (i = 2 * SIZE + (unsigned)off; i < sizeof g_buf.b; i++) {
        if (g_buf.b[i] != GB) {
            return false;
        }
    }
    return off == 0 || g_buf.b[0] == GB;
}

static void t_init_ok(ctest_t *t) {
    open_slot(t, 0);
    CHECK_EQ_U64(t, fk_n(FK_MINIT), 1);
    CHECK_EQ_U64(t, fk_n(FK_CINIT), 0); /* the slot needs no condition */
    CHECK_EQ_U64(t, fk_n(FK_MDESTROY), 0);
    pub(1);
    CHECK(t, rd(0, NULL));
    CLEAN(t);
}

static void t_init_arg_errors(ctest_t *t) {
    const ports_osal_t *os;
    ports_osal_t no_ops = {NULL, NULL};
    unsigned before, entry;
    open_slot(t, 0);
    os = fk_reset();
    before = fk_n(FK_TOTAL);
    memset(&g_l, 0, sizeof g_l);
    CHECK_EQ_I64(t, mbox_latest_init(NULL, os, g_buf.b, SIZE), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_latest_init(&g_l, NULL, g_buf.b, SIZE), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_latest_init(&g_l, &no_ops, g_buf.b, SIZE), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_latest_init(&g_l, os, NULL, SIZE), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_latest_init(&g_l, os, g_buf.b, 0), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_latest_init(&g_l, os, g_buf.b, MBOX_LATEST_MAX_SIZE + 1), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_latest_init(&g_l, os, g_buf.b, SIZE_MAX), MBOX_ARG);
    for (entry = 0; entry < 4; entry++) { /* the four mutex entries are required */
        CHECK_EQ_I64(t, mbox_latest_init(&g_l, fk_port_nulled(entry), g_buf.b, SIZE), MBOX_ARG);
    }
    CHECK_EQ_U64(t, fk_n(FK_TOTAL), before); /* no seam call from a rejected init */
    CHECK(t, !rd(0, NULL));                  /* and the slot is still uninitialised */
    CLEAN(t);
}

static void t_init_mutex_failure(ctest_t *t) {
    const ports_osal_t *os;
    uint64_t ver = 0;
    open_slot(t, 0);
    mbox_latest_destroy(&g_l);
    memset(&g_l, 0, sizeof g_l);
    os = fk_reset();
    fk_fail_init(true, false);
    CHECK_EQ_I64(t, mbox_latest_init(&g_l, os, g_buf.b, SIZE), MBOX_OS);
    fk_fail_init(false, false);
    pub(1); /* the slot is uninitialised: no effect */
    CHECK(t, !rd(0, &ver));
    CHECK_EQ_U64(t, fk_n(FK_LOCK), 0);
    CLEAN(t);
}

static void t_nothing_published(ctest_t *t) {
    uint64_t ver = 12345;
    open_slot(t, 0);
    CHECK(t, !rd(0, &ver));
    CHECK(t, !rd(UINT64_MAX, &ver));
    CHECK_EQ_U64(t, ver, 12345); /* ver untouched */
    CHECK(t, guards_intact(0));
    CHECK_EQ_U64(t, g_o.b[0], GB); /* out untouched */
    CHECK_EQ_U64(t, g_o.b[SIZE - 1], GB);
    CLEAN(t);
}

static void t_versions_newest_only(ctest_t *t) {
    uint64_t ver = 0;
    open_slot(t, 0);
    pub(1);
    CHECK(t, rd(0, &ver));
    CHECK_EQ_U64(t, ver, 1); /* the first snapshot is version 1 */
    CHECK(t, is_snap(g_o.b, 1));
    pub(2);
    pub(3); /* two publishes with no read between: snapshot 2 is simply gone */
    CHECK(t, rd(0, &ver));
    CHECK_EQ_U64(t, ver, 3);
    CHECK(t, is_snap(g_o.b, 3));
    CHECK(t, !rd(3, &ver)); /* nothing newer than 3 */
    CHECK(t, rd(2, &ver));
    CHECK_EQ_U64(t, ver, 3);
    CHECK(t, !rd(4, &ver));
    CHECK(t, !rd(UINT64_MAX, &ver));
    CHECK(t, rd(0, &ver)); /* reading consumes nothing */
    CHECK_EQ_U64(t, ver, 3);
    pub(4);
    CHECK(t, rd(3, &ver));
    CHECK_EQ_U64(t, ver, 4);
    CHECK(t, is_snap(g_o.b, 4));
    CLEAN(t);
}

static void t_many_publishes(ctest_t *t) {
    uint64_t v, ver = 0;
    open_slot(t, 0);
    for (v = 1; v <= 200; v++) {
        pub(v);
        if (v % 7 == 0) {
            CHECK(t, rd(v - 1, &ver));
            CHECK_EQ_U64(t, ver, v);
            CHECK(t, is_snap(g_o.b, v));
            CHECK(t, !rd(v, &ver));
        }
    }
    CHECK(t, guards_intact(0));
    CLEAN(t);
}

static void t_read_arg_errors(ctest_t *t) {
    uint64_t ver = 0;
    mbox_latest_t zero;
    open_slot(t, 0);
    pub(1);
    memset(&zero, 0, sizeof zero);
    CHECK(t, !mbox_latest_read(NULL, 0, g_o.b, &ver));
    CHECK(t, !mbox_latest_read(&zero, 0, g_o.b, &ver));
    CHECK(t, !mbox_latest_read(&g_l, 0, NULL, &ver));
    CHECK_EQ_U64(t, ver, 0);
    CHECK_EQ_U64(t, g_o.b[0], GB);
    CHECK(t, mbox_latest_read(&g_l, 0, g_o.b, NULL)); /* ver is optional */
    CHECK(t, is_snap(g_o.b, 1));
    mbox_latest_publish(NULL, g_snap);
    mbox_latest_publish(&zero, g_snap);
    mbox_latest_publish(&g_l, NULL);
    CHECK(t, !rd(1, &ver)); /* none of them published anything */
    CLEAN(t);
}

static void t_guards_and_unaligned(ctest_t *t) {
    uint64_t ver = 0, v;
    size_t off;
    for (off = 0; off < 2; off++) {
        open_slot(t, off);
        for (v = 1; v <= 5; v++) {
            pub(v);
            CHECK(t, rd(v - 1, &ver));
            CHECK_EQ_U64(t, ver, v);
            CHECK(t, is_snap(g_o.b, v));
        }
        CHECK(t, guards_intact(off)); /* nothing outside buf2[0..2*size) and out[0..size) was written */
        CLEAN(t);
    }
}

static void t_no_copy_under_lock(ctest_t *t) {
    uint64_t ver = 0;
    open_slot(t, 0);
    fk_watch(g_buf.b, 2 * SIZE);
    fk_watch(g_o.b, SIZE);
    pub(1);
    pub(2);
    pub(3);
    CHECK(t, rd(0, &ver)); /* the big copies happen with the mutex released */
    CHECK(t, is_snap(g_o.b, 3));
    CHECK(t, rd(2, &ver));
    CHECK_EQ_U64(t, fk_n(FK_VIOL), 0);
    CLEAN(t);
}

typedef struct rig_t {
    ctest_t *t;
    uint64_t cur;
    unsigned npub;
    bool fired, ok, good;
    uint64_t ver;
} rig_t;

static rig_t g_r;

static void hook_publish(void *arg) {
    rig_t *r = arg;
    unsigned i;
    for (i = 0; i < r->npub; i++) {
        pub(++r->cur);
    }
    r->fired = true;
}

static void hook_read(void *arg) {
    rig_t *r = arg;
    r->ok = mbox_latest_read(&g_l, 0, g_o2, &r->ver);
    r->good = r->ok && is_snap(g_o2, r->ver);
    r->fired = true;
}

static void t_publish_during_read(ctest_t *t) {
    static const unsigned kinds[2] = {FK_LOCK, FK_UNLOCK};
    unsigned kind, k, npub, j;
    uint64_t ver = 0;
    for (kind = 0; kind < 2; kind++) {
        for (npub = 1; npub <= 3; npub++) {
            for (k = 1; k <= 6; k++) {
                open_slot(t, 0);
                pub(1);
                pub(2);
                memset(&g_r, 0, sizeof g_r);
                g_r.t = t;
                g_r.cur = 2;
                g_r.npub = npub;
                fk_hook_at(kinds[kind], k, hook_publish, &g_r);
                CHECK(t, rd(0, &ver)); /* publishes land at every seam call of the read */
                CHECK(t, is_snap(g_o.b, ver)); /* a whole snapshot, whichever one it is, with its own version */
                CHECK(t, ver >= 2 && ver <= g_r.cur);
                for (j = 0; j < 7; j++) { /* the hook may fire in a later read too (k beyond the first read) */
                    CHECK(t, rd(0, &ver));
                    CHECK(t, is_snap(g_o.b, ver) && ver <= g_r.cur);
                }
                CHECK(t, g_r.fired);
                CHECK(t, rd(0, &ver)); /* afterwards the newest is what a read returns */
                CHECK_EQ_U64(t, ver, g_r.cur);
                CHECK(t, is_snap(g_o.b, g_r.cur));
                CHECK_EQ_U64(t, fk_n(FK_VIOL), 0);
            }
        }
    }
}

static void t_read_during_publish(ctest_t *t) {
    static const unsigned kinds[2] = {FK_LOCK, FK_UNLOCK};
    unsigned kind, k, fired = 0;
    uint64_t ver = 0;
    for (kind = 0; kind < 2; kind++) {
        for (k = 1; k <= 6; k++) {
            open_slot(t, 0);
            pub(1);
            memset(&g_r, 0, sizeof g_r);
            fk_hook_at(kinds[kind], k, hook_read, &g_r);
            pub(2); /* a reader slips in at every seam call of the publish */
            if (g_r.fired) {
                fired++;
                CHECK(t, g_r.ok);
                CHECK(t, g_r.good); /* complete, and the version names what it holds */
                CHECK(t, g_r.ver == 1 || g_r.ver == 2);
            }
            CHECK(t, rd(0, &ver));
            CHECK_EQ_U64(t, ver, 2);
            CHECK(t, is_snap(g_o.b, 2));
            CHECK_EQ_U64(t, fk_n(FK_VIOL), 0);
        }
    }
    CHECK(t, fired >= 2); /* publish uses the lock: the hooks really ran */
}

static void t_destroy(ctest_t *t) {
    uint64_t ver = 0;
    open_slot(t, 0);
    pub(1);
    mbox_latest_destroy(&g_l);
    CHECK_EQ_U64(t, fk_n(FK_MDESTROY), 1);
    CHECK(t, !rd(0, &ver)); /* uninitialised again */
    mbox_latest_destroy(&g_l);
    mbox_latest_destroy(NULL);
    CHECK_EQ_U64(t, fk_n(FK_MDESTROY), 1);
    CHECK_EQ_I64(t, mbox_latest_init(&g_l, fk_reset(), g_buf.b, SIZE), MBOX_OK);
    CHECK(t, !rd(0, &ver)); /* a fresh slot: nothing published */
    CLEAN(t);
}

static void t_size_one(ctest_t *t) {
    unsigned char one = 0x11, got = 0;
    uint64_t ver = 0;
    fk_reset();
    memset(&g_buf, GB, sizeof g_buf);
    memset(&g_l, 0, sizeof g_l);
    CHECK_EQ_I64(t, mbox_latest_init(&g_l, fk_reset(), g_buf.b, 1), MBOX_OK);
    mbox_latest_publish(&g_l, &one);
    one = 0x22;
    mbox_latest_publish(&g_l, &one);
    CHECK(t, mbox_latest_read(&g_l, 0, &got, &ver));
    CHECK_EQ_U64(t, got, 0x22);
    CHECK_EQ_U64(t, ver, 2);
    CHECK_EQ_U64(t, g_buf.b[2], GB); /* only 2 * size = 2 bytes are used */
    CLEAN(t);
}

/* Init neither reads nor writes buf2 (header), so a small dummy buffer stands in for a huge one. */
static void t_size_at_limit(ctest_t *t) {
    const ports_osal_t *os = fk_reset();
    memset(&g_l, 0, sizeof g_l);
    CHECK_EQ_I64(t, mbox_latest_init(&g_l, os, g_buf.b, MBOX_LATEST_MAX_SIZE), MBOX_OK);
    memset(&g_l, 0, sizeof g_l);
    CHECK_EQ_I64(t, mbox_latest_init(&g_l, os, g_buf.b, MBOX_LATEST_MAX_SIZE + 1), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_latest_init(&g_l, os, g_buf.b, MBOX_LATEST_MAX_SIZE - 1), MBOX_OK);
    CLEAN(t);
}

/* A failed lock in a read gives false and breaks nothing: the next read returns the snapshot. */
static void t_read_lock_failures(ctest_t *t) {
    unsigned nth;
    uint64_t ver = 0;
    for (nth = 1; nth <= 2; nth++) {
        open_slot(t, 0);
        pub(1);
        pub(2);
        fk_fail_lock(nth);
        CHECK(t, !rd(0, &ver));
        CHECK_EQ_U64(t, fk_n(FK_HELD), 0);
        CHECK_EQ_U64(t, fk_n(FK_VIOL), 0);
        CHECK(t, rd(0, &ver));
        CHECK_EQ_U64(t, ver, 2);
        CHECK(t, is_snap(g_o.b, 2));
        pub(3);
        CHECK(t, rd(2, &ver));
        CHECK_EQ_U64(t, ver, 3);
        CLEAN(t);
    }
}

CTEST_SUITE("mbox_latest",
    {"init_ok", t_init_ok},
    {"init_arg_errors", t_init_arg_errors},
    {"init_mutex_failure", t_init_mutex_failure},
    {"nothing_published", t_nothing_published},
    {"versions_newest_only", t_versions_newest_only},
    {"many_publishes", t_many_publishes},
    {"read_arg_errors", t_read_arg_errors},
    {"guards_and_unaligned", t_guards_and_unaligned},
    {"no_copy_under_lock", t_no_copy_under_lock},
    {"publish_during_read", t_publish_during_read},
    {"read_during_publish", t_read_during_publish},
    {"destroy", t_destroy},
    {"size_one", t_size_one},
    {"size_at_limit", t_size_at_limit},
    {"read_lock_failures", t_read_lock_failures})

/* Tests for sel.h: init validation, argument errors, initial state, uninitialised selectors, mark/version/stamp
 * basics and re-init. Public header only. */
#include <stdint.h>
#include <string.h>

#include "lib/rt/sel/sel.h"
#include "ctest/ctest.h"

static uint32_t g_c[SEL_MAX_IN + 1];
static const uint32_t *g_in[SEL_MAX_IN + 1];

static void reset(void) {
    uint32_t i;
    for (i = 0; i <= SEL_MAX_IN; i++) {
        g_c[i] = 100u + i;
        g_in[i] = &g_c[i];
    }
}

static void t_constants(ctest_t *t) {
    sel_t s;
    reset();
    CHECK_EQ_U64(t, SEL_MAX_IN, 8);
    CHECK(t, sel_init(&s, g_in, 1));
}

static void t_init_valid_counts(ctest_t *t) {
    uint8_t n;
    reset();
    for (n = 1; n <= SEL_MAX_IN; n++) {
        sel_t s;
        memset(&s, 0xA5, sizeof s);
        CHECK(t, sel_init(&s, g_in, n));
        CHECK(t, sel_dirty(&s));
        CHECK_EQ_U64(t, sel_version(&s), 0);
    }
}

static void t_init_state_is_dirty_version_zero(ctest_t *t) {
    sel_t s;
    reset();
    memset(&s, 0xFF, sizeof s);
    CHECK(t, sel_init(&s, g_in, 3));
    CHECK(t, sel_dirty(&s));
    CHECK(t, sel_dirty(&s)); /* a read does not change anything */
    CHECK_EQ_U64(t, sel_version(&s), 0);
    CHECK(t, sel_stamp(&s) != NULL);
    CHECK_EQ_U64(t, *sel_stamp(&s), 0);
}

static void t_init_null_selector(ctest_t *t) {
    reset();
    CHECK(t, !sel_init(NULL, g_in, 1));
    {
        sel_t s;
        CHECK(t, sel_init(&s, g_in, 1)); /* the same arguments are fine with a selector */
    }
}

static void t_init_null_inputs(ctest_t *t) {
    sel_t s;
    reset();
    CHECK(t, !sel_init(&s, NULL, 1));
    CHECK(t, sel_init(&s, g_in, 1));
}

static void t_init_zero_inputs(ctest_t *t) {
    sel_t s;
    reset();
    CHECK(t, !sel_init(&s, g_in, 0));
    CHECK(t, sel_init(&s, g_in, 1));
}

static void t_init_too_many_inputs(ctest_t *t) {
    sel_t s;
    reset();
    CHECK(t, !sel_init(&s, g_in, (uint8_t)(SEL_MAX_IN + 1)));
    CHECK(t, !sel_init(&s, g_in, 255));
    CHECK(t, sel_init(&s, g_in, SEL_MAX_IN));
}

static void t_init_null_entry_each_index(ctest_t *t) {
    uint8_t n, k;
    reset();
    for (n = 1; n <= SEL_MAX_IN; n++) {
        for (k = 0; k < n; k++) {
            sel_t s;
            const uint32_t *save = g_in[k];
            g_in[k] = NULL;
            CHECK(t, !sel_init(&s, g_in, n));
            g_in[k] = save;
            CHECK(t, sel_init(&s, g_in, n));
        }
    }
}

static void t_init_ignores_entries_beyond_n(ctest_t *t) {
    sel_t s;
    reset();
    g_in[3] = NULL;
    g_in[SEL_MAX_IN] = NULL;
    CHECK(t, sel_init(&s, g_in, 3));
    CHECK(t, sel_dirty(&s));
}

static void t_failed_init_leaves_selector_unchanged(ctest_t *t) {
    sel_t s, before;
    reset();
    CHECK(t, sel_init(&s, g_in, 2));
    sel_mark(&s);
    sel_mark(&s);
    CHECK(t, !sel_dirty(&s));
    CHECK_EQ_U64(t, sel_version(&s), 2);
    memcpy(&before, &s, sizeof s);
    CHECK(t, !sel_init(&s, NULL, 2));
    CHECK(t, !sel_init(&s, g_in, 0));
    CHECK(t, !sel_init(&s, g_in, (uint8_t)(SEL_MAX_IN + 1)));
    {
        const uint32_t *bad[2]; /* the selector keeps pointing at g_in: do not touch that array */
        bad[0] = &g_c[0];
        bad[1] = NULL;
        CHECK(t, !sel_init(&s, bad, 2));
    }
    CHECK_EQ_MEM(t, &s, sizeof s, &before, sizeof before);
    CHECK(t, !sel_dirty(&s));
    CHECK_EQ_U64(t, sel_version(&s), 2);
}

static void t_zero_selector_is_uninitialised(ctest_t *t) {
    sel_t s;
    memset(&s, 0, sizeof s);
    CHECK(t, sel_dirty(&s));
    CHECK_EQ_U64(t, sel_version(&s), 0);
    CHECK(t, sel_stamp(&s) == NULL);
    sel_mark(&s);
    CHECK(t, sel_dirty(&s));
    CHECK_EQ_U64(t, sel_version(&s), 0);
    CHECK(t, sel_stamp(&s) == NULL);
    reset();
    CHECK(t, sel_init(&s, g_in, 1)); /* and it can still be initialised */
    sel_mark(&s);
    CHECK(t, !sel_dirty(&s));
}

static void t_null_selector_operations(ctest_t *t) {
    sel_t s;
    reset();
    CHECK(t, sel_dirty(NULL));
    CHECK_EQ_U64(t, sel_version(NULL), 0);
    CHECK(t, sel_stamp(NULL) == NULL);
    sel_mark(NULL);
    CHECK(t, sel_init(&s, g_in, 1)); /* a valid call still works afterwards */
}

static void t_mark_cleans_and_bumps(ctest_t *t) {
    sel_t s;
    reset();
    CHECK(t, sel_init(&s, g_in, 2));
    CHECK(t, sel_dirty(&s));
    sel_mark(&s);
    CHECK(t, !sel_dirty(&s));
    CHECK_EQ_U64(t, sel_version(&s), 1);
    CHECK(t, !sel_dirty(&s)); /* repeated reads stay clean */
    CHECK_EQ_U64(t, sel_version(&s), 1);
}

static void t_mark_always_bumps_even_if_clean(ctest_t *t) {
    sel_t s;
    uint32_t i;
    reset();
    CHECK(t, sel_init(&s, g_in, 1));
    for (i = 1; i <= 50; i++) {
        sel_mark(&s);
        CHECK_EQ_U64(t, sel_version(&s), i);
        CHECK(t, !sel_dirty(&s));
    }
}

static void t_stamp_pointer_tracks_version(ctest_t *t) {
    sel_t s;
    const uint32_t *p;
    reset();
    CHECK(t, sel_init(&s, g_in, 1));
    p = sel_stamp(&s);
    CHECK(t, p != NULL);
    if (p == NULL) return;
    CHECK_EQ_U64(t, *p, 0);
    sel_mark(&s);
    CHECK_EQ_U64(t, *p, 1);
    sel_mark(&s);
    sel_mark(&s);
    CHECK_EQ_U64(t, *p, 3);
    CHECK(t, sel_stamp(&s) == p);
    CHECK_EQ_U64(t, *p, sel_version(&s));
}

static void t_reinit_forgets_everything(ctest_t *t) {
    sel_t s;
    reset();
    CHECK(t, sel_init(&s, g_in, 2));
    sel_mark(&s);
    sel_mark(&s);
    sel_mark(&s);
    CHECK(t, !sel_dirty(&s));
    CHECK(t, sel_init(&s, g_in, 4)); /* a different count */
    CHECK(t, sel_dirty(&s));
    CHECK_EQ_U64(t, sel_version(&s), 0);
    sel_mark(&s);
    CHECK(t, !sel_dirty(&s));
    g_c[3] += 1; /* input 3 only exists after the re-init */
    CHECK(t, sel_dirty(&s));
}

static void t_selectors_are_independent(ctest_t *t) {
    sel_t a, b;
    reset();
    CHECK(t, sel_init(&a, g_in, 2));
    CHECK(t, sel_init(&b, g_in, 2));
    sel_mark(&a);
    CHECK(t, !sel_dirty(&a));
    CHECK(t, sel_dirty(&b));
    CHECK_EQ_U64(t, sel_version(&a), 1);
    CHECK_EQ_U64(t, sel_version(&b), 0);
    sel_mark(&b);
    g_c[0] += 1;
    CHECK(t, sel_dirty(&a));
    CHECK(t, sel_dirty(&b));
}

static void t_counters_are_only_read(ctest_t *t) {
    sel_t s;
    uint32_t i;
    reset();
    CHECK(t, sel_init(&s, g_in, SEL_MAX_IN));
    sel_mark(&s);
    (void)sel_dirty(&s);
    (void)sel_version(&s);
    CHECK(t, !sel_dirty(&s));
    for (i = 0; i < SEL_MAX_IN; i++) CHECK_EQ_U64(t, g_c[i], 100u + i);
}

CTEST_SUITE("sel_api",
    {"constants", t_constants},
    {"init_valid_counts", t_init_valid_counts},
    {"init_state_is_dirty_version_zero", t_init_state_is_dirty_version_zero},
    {"init_null_selector", t_init_null_selector},
    {"init_null_inputs", t_init_null_inputs},
    {"init_zero_inputs", t_init_zero_inputs},
    {"init_too_many_inputs", t_init_too_many_inputs},
    {"init_null_entry_each_index", t_init_null_entry_each_index},
    {"init_ignores_entries_beyond_n", t_init_ignores_entries_beyond_n},
    {"failed_init_leaves_selector_unchanged", t_failed_init_leaves_selector_unchanged},
    {"zero_selector_is_uninitialised", t_zero_selector_is_uninitialised},
    {"null_selector_operations", t_null_selector_operations},
    {"mark_cleans_and_bumps", t_mark_cleans_and_bumps},
    {"mark_always_bumps_even_if_clean", t_mark_always_bumps_even_if_clean},
    {"stamp_pointer_tracks_version", t_stamp_pointer_tracks_version},
    {"reinit_forgets_everything", t_reinit_forgets_everything},
    {"selectors_are_independent", t_selectors_are_independent},
    {"counters_are_only_read", t_counters_are_only_read})

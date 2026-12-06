/* Tests for sel.h behaviour: recompute counts under scripted bumps, every input index, stamp wrap-around,
 * SEL_MAX_IN inputs, chained selectors, and a randomised comparison with a plain model. Public header only. */
#include <stdint.h>
#include <string.h>

#include "lib/rt/sel/sel.h"
#include "ctest/ctest.h"

/* A selector plus the caller's reference counter: recomputes only when dirty, then marks. */
typedef struct node_t {
    sel_t s;
    uint32_t runs;
} node_t;

static bool node_get(node_t *nd) {
    if (!sel_dirty(&nd->s)) return false;
    nd->runs++;
    sel_mark(&nd->s);
    return true;
}

static uint32_t g_c[SEL_MAX_IN];
static const uint32_t *g_in[SEL_MAX_IN];

static void reset(void) {
    uint32_t i;
    for (i = 0; i < SEL_MAX_IN; i++) {
        g_c[i] = 10u * (i + 1);
        g_in[i] = &g_c[i];
    }
}

static bool open_node(node_t *nd, uint8_t n) {
    memset(nd, 0, sizeof *nd);
    return sel_init(&nd->s, g_in, n);
}

static void t_first_get_computes_once(ctest_t *t) {
    node_t nd;
    uint32_t i;
    reset();
    CHECK(t, open_node(&nd, 2));
    CHECK(t, node_get(&nd));
    CHECK_EQ_U64(t, nd.runs, 1);
    for (i = 0; i < 20; i++) CHECK(t, !node_get(&nd));
    CHECK_EQ_U64(t, nd.runs, 1);
}

static void t_scripted_bumps_recompute_counts(ctest_t *t) {
    /* step: which input to bump (-1: none), expected total recomputes after the get */
    static const int8_t step[] = {-1, 0, -1, 1, 1, -1, -1, 0, 1, 2, -1, 2, -1};
    static const uint32_t want[] = {1, 2, 2, 3, 4, 4, 4, 5, 6, 7, 7, 8, 8};
    node_t nd;
    size_t i;
    reset();
    CHECK(t, open_node(&nd, 3));
    for (i = 0; i < sizeof step; i++) {
        if (step[i] >= 0) g_c[step[i]]++;
        (void)node_get(&nd);
        CHECK_EQ_U64(t, nd.runs, want[i]);
        CHECK(t, !sel_dirty(&nd.s));
    }
}

static void t_every_input_index_triggers_dirty(ctest_t *t) {
    uint8_t n, k;
    reset();
    for (n = 1; n <= SEL_MAX_IN; n++) {
        for (k = 0; k < n; k++) {
            node_t nd;
            CHECK(t, open_node(&nd, n));
            CHECK(t, node_get(&nd));
            CHECK(t, !sel_dirty(&nd.s));
            g_c[k] += 1;
            CHECK(t, sel_dirty(&nd.s));
            CHECK(t, node_get(&nd));
            CHECK_EQ_U64(t, nd.runs, 2);
            CHECK(t, !sel_dirty(&nd.s));
            CHECK(t, !node_get(&nd));
        }
    }
}

static void t_inputs_beyond_n_are_ignored(ctest_t *t) {
    node_t nd;
    uint8_t k;
    reset();
    CHECK(t, open_node(&nd, 3));
    CHECK(t, node_get(&nd));
    for (k = 3; k < SEL_MAX_IN; k++) g_c[k] += 7;
    CHECK(t, !sel_dirty(&nd.s));
    g_c[2] += 1;
    CHECK(t, sel_dirty(&nd.s));
}

static void t_unchanged_inputs_stay_clean(ctest_t *t) {
    node_t nd;
    uint8_t k;
    reset();
    CHECK(t, open_node(&nd, SEL_MAX_IN));
    CHECK(t, node_get(&nd));
    for (k = 0; k < SEL_MAX_IN; k++) {
        uint32_t save = g_c[k];
        g_c[k] = save + 5; /* changed and restored before anyone looks: equal stamps are clean */
        g_c[k] = save;
        CHECK(t, !sel_dirty(&nd.s));
    }
    CHECK_EQ_U64(t, nd.runs, 1);
}

static void t_any_different_stamp_is_dirty(ctest_t *t) {
    /* equality, not ordering: going down, jumping up and flipping one bit all count */
    static const uint32_t to[] = {0, 1, 5, 9, 11, 0x80000000u, 0xFFFFFFFFu, 0x7FFFFFFFu, 15u};
    node_t nd;
    size_t i;
    reset();
    for (i = 0; i < sizeof to / sizeof to[0]; i++) {
        CHECK(t, open_node(&nd, 1));
        g_c[0] = 10;
        CHECK(t, node_get(&nd));
        CHECK(t, !sel_dirty(&nd.s));
        g_c[0] = to[i];
        CHECK(t, sel_dirty(&nd.s));
        CHECK(t, node_get(&nd));
        CHECK(t, !sel_dirty(&nd.s));
        g_c[0] = 10; /* back to the earlier value: still different from what was seen last */
        CHECK(t, sel_dirty(&nd.s));
    }
}

static void t_wraparound_input_near_max(ctest_t *t) {
    node_t nd;
    reset();
    g_c[0] = UINT32_MAX - 2u;
    CHECK(t, open_node(&nd, 1));
    CHECK(t, node_get(&nd));
    CHECK(t, !sel_dirty(&nd.s));
    g_c[0]++; /* UINT32_MAX - 1 */
    CHECK(t, node_get(&nd));
    g_c[0]++; /* UINT32_MAX */
    CHECK(t, node_get(&nd));
    CHECK(t, !node_get(&nd));
    g_c[0]++; /* wraps to 0 */
    CHECK_EQ_U64(t, g_c[0], 0);
    CHECK(t, sel_dirty(&nd.s));
    CHECK(t, node_get(&nd));
    CHECK(t, !node_get(&nd));
    g_c[0]++; /* 1 */
    CHECK(t, node_get(&nd));
    CHECK_EQ_U64(t, nd.runs, 5);
}

static void t_wraparound_seen_at_max_and_zero(ctest_t *t) {
    node_t nd;
    reset();
    g_c[0] = UINT32_MAX;
    g_c[1] = 0;
    CHECK(t, open_node(&nd, 2));
    CHECK(t, sel_dirty(&nd.s)); /* even though the stamps look "fresh", it was never computed */
    CHECK(t, node_get(&nd));
    CHECK(t, !sel_dirty(&nd.s));
    g_c[0] = 0; /* max -> 0 */
    CHECK(t, sel_dirty(&nd.s));
    (void)node_get(&nd);
    g_c[1] = UINT32_MAX; /* 0 -> max */
    CHECK(t, sel_dirty(&nd.s));
    (void)node_get(&nd);
    CHECK(t, !sel_dirty(&nd.s));
    CHECK_EQ_U64(t, nd.runs, 3);
}

static void t_max_inputs_all_bump_at_once(ctest_t *t) {
    node_t nd;
    uint8_t k;
    reset();
    CHECK(t, open_node(&nd, SEL_MAX_IN));
    CHECK(t, node_get(&nd));
    for (k = 0; k < SEL_MAX_IN; k++) g_c[k] += 1;
    CHECK(t, node_get(&nd));
    CHECK(t, !node_get(&nd));
    CHECK_EQ_U64(t, nd.runs, 2);
    CHECK_EQ_U64(t, sel_version(&nd.s), 2); /* several inputs changed, one recompute, one bump */
}

static void t_max_inputs_last_index_only(ctest_t *t) {
    node_t nd;
    reset();
    CHECK(t, open_node(&nd, SEL_MAX_IN));
    CHECK(t, node_get(&nd));
    g_c[SEL_MAX_IN - 1u] += 1;
    CHECK(t, node_get(&nd));
    g_c[0] += 1;
    CHECK(t, node_get(&nd));
    CHECK_EQ_U64(t, nd.runs, 3);
}

static void t_shared_and_duplicate_inputs(ctest_t *t) {
    static const uint32_t *dup[3];
    node_t a, b;
    reset();
    dup[0] = &g_c[0];
    dup[1] = &g_c[0];
    dup[2] = &g_c[1];
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    CHECK(t, sel_init(&a.s, dup, 3));
    CHECK(t, sel_init(&b.s, g_in, 1)); /* b also watches counter 0 */
    CHECK(t, node_get(&a));
    CHECK(t, node_get(&b));
    g_c[0] += 1;
    CHECK(t, node_get(&a));
    CHECK(t, node_get(&b));
    CHECK_EQ_U64(t, a.runs, 2);
    CHECK_EQ_U64(t, b.runs, 2);
    g_c[1] += 1;
    CHECK(t, node_get(&a));
    CHECK(t, !node_get(&b));
}

static void t_input_array_is_read_at_look_time(ctest_t *t) {
    /* the counters are read through the pointers each time, not copied at init */
    node_t nd;
    reset();
    CHECK(t, open_node(&nd, 2));
    g_c[0] = 500; /* changed after init, before the first look */
    CHECK(t, node_get(&nd));
    g_c[0] = 501;
    CHECK(t, sel_dirty(&nd.s));
    (void)node_get(&nd);
    g_c[0] = 500;
    CHECK(t, sel_dirty(&nd.s));
}

static void t_chain_a_b_c(ctest_t *t) {
    uint32_t src = 1;
    const uint32_t *src_in[1];
    const uint32_t *a_in[1], *b_in[1];
    node_t a, b, c;
    src_in[0] = &src;
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    memset(&c, 0, sizeof c);
    CHECK(t, sel_init(&a.s, src_in, 1));
    a_in[0] = sel_stamp(&a.s);
    CHECK(t, a_in[0] != NULL);
    if (a_in[0] == NULL) return;
    CHECK(t, sel_init(&b.s, a_in, 1));
    b_in[0] = sel_stamp(&b.s);
    CHECK(t, b_in[0] != NULL);
    if (b_in[0] == NULL) return;
    CHECK(t, sel_init(&c.s, b_in, 1));

    /* evaluate top-down, like a view model would: c needs b needs a */
    CHECK(t, node_get(&a));
    CHECK(t, node_get(&b));
    CHECK(t, node_get(&c));
    CHECK(t, !node_get(&a) && !node_get(&b) && !node_get(&c));

    src++; /* bump the root input: dirties a, and b and c only once a is marked */
    CHECK(t, sel_dirty(&a.s));
    CHECK(t, !sel_dirty(&b.s));
    CHECK(t, !sel_dirty(&c.s));
    CHECK(t, node_get(&a));
    CHECK(t, sel_dirty(&b.s));
    CHECK(t, !sel_dirty(&c.s));
    CHECK(t, node_get(&b));
    CHECK(t, sel_dirty(&c.s));
    CHECK(t, node_get(&c));
    CHECK(t, !sel_dirty(&a.s) && !sel_dirty(&b.s) && !sel_dirty(&c.s));
    CHECK_EQ_U64(t, a.runs, 2);
    CHECK_EQ_U64(t, b.runs, 2);
    CHECK_EQ_U64(t, c.runs, 2);

    /* marking a without a changed input still dirties b (a mark always bumps), and b dirties c */
    sel_mark(&a.s);
    CHECK(t, !sel_dirty(&a.s));
    CHECK(t, node_get(&b));
    CHECK(t, node_get(&c));
    CHECK_EQ_U64(t, a.runs, 2);
    CHECK_EQ_U64(t, b.runs, 3);
    CHECK_EQ_U64(t, c.runs, 3);

    /* marking only c changes nothing upstream */
    sel_mark(&c.s);
    CHECK(t, !sel_dirty(&a.s) && !sel_dirty(&b.s));
    CHECK_EQ_U64(t, sel_version(&a.s), 3);
    CHECK_EQ_U64(t, sel_version(&b.s), 3);
    CHECK_EQ_U64(t, sel_version(&c.s), 4);
}

static void t_chain_with_extra_direct_input(ctest_t *t) {
    /* b watches a's version and an independent counter */
    uint32_t src = 7, other = 3;
    const uint32_t *a_in[1];
    const uint32_t *b_in[2];
    node_t a, b;
    a_in[0] = &src;
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    CHECK(t, sel_init(&a.s, a_in, 1));
    b_in[0] = sel_stamp(&a.s);
    b_in[1] = &other;
    if (b_in[0] == NULL) { CHECK(t, b_in[0] != NULL); return; }
    CHECK(t, sel_init(&b.s, b_in, 2));
    CHECK(t, node_get(&a));
    CHECK(t, node_get(&b));
    other++;
    CHECK(t, !sel_dirty(&a.s));
    CHECK(t, node_get(&b));
    src++;
    CHECK(t, !sel_dirty(&b.s));
    CHECK(t, node_get(&a));
    CHECK(t, node_get(&b));
    CHECK(t, !node_get(&b));
    CHECK_EQ_U64(t, a.runs, 2);
    CHECK_EQ_U64(t, b.runs, 3);
}

static uint32_t g_src[SEL_MAX_IN];
static const uint32_t *g_src_in[SEL_MAX_IN][1];
static const uint32_t *g_top_in[SEL_MAX_IN];
static node_t g_up[SEL_MAX_IN], g_top;

static void t_chain_wide_fan_in(ctest_t *t) {
    /* SEL_MAX_IN upstream selectors feed one downstream selector */
    uint32_t *const src = g_src;
    const uint32_t *(*const src_in)[1] = g_src_in;
    const uint32_t **const top_in = g_top_in;
    node_t *const up = g_up;
    node_t *const topp = &g_top;
    uint8_t k, j;
    for (k = 0; k < SEL_MAX_IN; k++) {
        src[k] = 1;
        src_in[k][0] = &src[k];
        memset(&up[k], 0, sizeof up[k]);
        CHECK(t, sel_init(&up[k].s, src_in[k], 1));
        top_in[k] = sel_stamp(&up[k].s);
        CHECK(t, top_in[k] != NULL);
        if (top_in[k] == NULL) return;
        CHECK(t, node_get(&up[k]));
    }
    memset(topp, 0, sizeof *topp);
    CHECK(t, sel_init(&topp->s, top_in, SEL_MAX_IN));
    CHECK(t, node_get(topp));
    for (k = 0; k < SEL_MAX_IN; k++) {
        CHECK(t, !sel_dirty(&topp->s));
        src[k]++;
        CHECK(t, !sel_dirty(&topp->s)); /* top does not see the root counter */
        CHECK(t, node_get(&up[k]));
        for (j = 0; j < SEL_MAX_IN; j++) CHECK(t, !node_get(&up[j]));
        CHECK(t, sel_dirty(&topp->s));
        CHECK(t, node_get(topp));
    }
    CHECK_EQ_U64(t, topp->runs, 1u + SEL_MAX_IN);
}

/* xorshift32: deterministic script for the randomised comparison */
static uint32_t rnd(uint32_t *st) {
    uint32_t x = *st;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static void t_random_script_matches_model(ctest_t *t) {
    uint8_t n;
    for (n = 1; n <= SEL_MAX_IN; n++) {
        uint32_t st = 0x1234567u + n, seen[SEL_MAX_IN] = {0}, i, k, runs = 0, model_runs = 0, ver = 0;
        bool never = true;
        node_t nd;
        reset();
        CHECK(t, open_node(&nd, n));
        for (i = 0; i < 400; i++) {
            uint32_t r = rnd(&st);
            if (r % 3u == 0u) { /* maybe bump one input, sometimes by a wrapping amount */
                k = (r >> 8) % n;
                g_c[k] += ((r >> 16) % 4u == 0u) ? 0xFFFFFFFFu : 1u;
            }
            {
                bool want = never;
                for (k = 0; k < n; k++) want = want || g_c[k] != seen[k];
                CHECK(t, sel_dirty(&nd.s) == want);
                if (node_get(&nd) != want) return;
                if (want) {
                    model_runs++;
                    ver++;
                    never = false;
                    for (k = 0; k < n; k++) seen[k] = g_c[k];
                }
            }
            runs = nd.runs;
            CHECK_EQ_U64(t, runs, model_runs);
            CHECK_EQ_U64(t, sel_version(&nd.s), ver);
        }
    }
}

CTEST_SUITE("sel_model",
    {"first_get_computes_once", t_first_get_computes_once},
    {"scripted_bumps_recompute_counts", t_scripted_bumps_recompute_counts},
    {"every_input_index_triggers_dirty", t_every_input_index_triggers_dirty},
    {"inputs_beyond_n_are_ignored", t_inputs_beyond_n_are_ignored},
    {"unchanged_inputs_stay_clean", t_unchanged_inputs_stay_clean},
    {"any_different_stamp_is_dirty", t_any_different_stamp_is_dirty},
    {"wraparound_input_near_max", t_wraparound_input_near_max},
    {"wraparound_seen_at_max_and_zero", t_wraparound_seen_at_max_and_zero},
    {"max_inputs_all_bump_at_once", t_max_inputs_all_bump_at_once},
    {"max_inputs_last_index_only", t_max_inputs_last_index_only},
    {"shared_and_duplicate_inputs", t_shared_and_duplicate_inputs},
    {"input_array_is_read_at_look_time", t_input_array_is_read_at_look_time},
    {"chain_a_b_c", t_chain_a_b_c},
    {"chain_with_extra_direct_input", t_chain_with_extra_direct_input},
    {"chain_wide_fan_in", t_chain_wide_fan_in},
    {"random_script_matches_model", t_random_script_matches_model})

/* posix_fs: the per-key temp name of replace (posix_fs.h: "." + name + ".tmp"), on the fake seam. The exact seam
 * sequence with the names (letters and the "(name)" notation are in kit.h) on success and on a failure at each step,
 * two keys never sharing a temp name, and what list and the other operations do with temp-looking names.
 * Public header and the kfs table only. */
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/tests/kit.h"

#define TRN 512u
#define KEY64 "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_"

static kit_rig_t g_rig;
static char g_trace[TRN];
static char g_want[TRN];

static ports_kfs_err_t rep(const char *name, const void *p, size_t n) {
    return g_rig.port.ops->replace(g_rig.port.ctx, (core_str_t){name, strlen(name)}, p, n, 0600u);
}

static void trace_now(void) { kf_trace(&g_rig.kf, g_trace, sizeof g_trace); }

/* The expected trace when call `k` (1..7 of O W M S C N s) fails; k == 0: no failure. */
static void want_trace(const char *key, unsigned k) {
    static char tmp[80], c1[80], c6[160], lk[80]; /* scratch, kept off the frame */
    (void)snprintf(tmp, sizeof tmp, ".%s.tmp", key);
    (void)snprintf(c1, sizeof c1, "O(%s)", tmp);
    (void)snprintf(c6, sizeof c6, "N(%s>%s)", tmp, key);
    (void)snprintf(lk, sizeof lk, "L(%s)", tmp);
    const char *seq[7] = {c1, "W", "M", "S", "C", c6, "s"};
    size_t upto = k == 0u ? 7u : k;
    g_want[0] = '\0';
    for (size_t i = 0; i < upto; i++) {
        (void)strncat(g_want, seq[i], sizeof g_want - strlen(g_want) - 1u);
    }
    if (k >= 2u && k <= 4u) {
        (void)strncat(g_want, "C", sizeof g_want - strlen(g_want) - 1u);
    }
    if ((k >= 2u && k <= 4u) || k == 6u) {
        (void)strncat(g_want, lk, sizeof g_want - strlen(g_want) - 1u);
    }
}

static void t_success_sequence_names_the_per_key_temp(ctest_t *t) {
    static const char *const keys[] = {"k", KEY64};
    for (size_t i = 0; i < 2; i++) {
        kit_rig_open(t, &g_rig);
        CHECK_EQ_I64(t, rep(keys[i], "data", 4), PORTS_KFS_OK);
        trace_now();
        want_trace(keys[i], 0);
        CHECK_EQ_STR(t, g_trace, g_want);
        CHECK(t, kf_is(&g_rig.kf, keys[i], "data", 4));
        CHECK_EQ_U64(t, kf_dent_count(&g_rig.kf), 1);
    }
    CHECK_EQ_STR(t, g_trace,
                 "O(." KEY64 ".tmp)WMSCN(." KEY64 ".tmp>" KEY64 ")s"); /* literal check of the longest name */
}

static void t_longest_temp_name_is_name_max_plus_five(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK_EQ_U64(t, strlen(KEY64), PORTS_KFS_NAME_MAX);
    CHECK_EQ_U64(t, POSIX_FS_TEMP_NAME_MAX, 69);
    CHECK_EQ_STR(t, POSIX_FS_TEMP_PREFIX, ".");
    CHECK_EQ_STR(t, POSIX_FS_TEMP_SUFFIX, ".tmp");
    CHECK_EQ_I64(t, rep(KEY64, "x", 1), PORTS_KFS_OK);
    CHECK_EQ_U64(t, strlen(g_rig.kf.names[0][0]), POSIX_FS_TEMP_NAME_MAX); /* the temp the openat got */
    CHECK_EQ_U64(t, strlen(g_rig.kf.names[5][0]), POSIX_FS_TEMP_NAME_MAX); /* the temp the renameat got */
    CHECK_EQ_STR(t, g_rig.kf.names[5][1], KEY64);
    CHECK_EQ_U64(t, g_rig.kf.bad_calls, 0);
}

static void fail_at(ctest_t *t, const char *key, unsigned k) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, key, "old", 3));
    kf_fail(&g_rig.kf, k, 1u, EIO);
    CHECK_EQ_I64(t, rep(key, "NEW", 3), PORTS_KFS_E_IO);
    trace_now();
    want_trace(key, k);
    CHECK_EQ_STR(t, g_trace, g_want);
    CHECK(t, kf_is(&g_rig.kf, key, k == 7u ? "NEW" : "old", 3)); /* only a failed final fsync keeps the rename */
    CHECK_EQ_U64(t, kf_dent_count(&g_rig.kf), 1);                /* the per-key temp is gone */
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
    kf_fail(&g_rig.kf, 0, 0, 0);
    kf_log_reset(&g_rig.kf);
    CHECK_EQ_I64(t, rep(key, "again", 5), PORTS_KFS_OK); /* control: the same call without the fault */
    trace_now();
    want_trace(key, 0);
    CHECK_EQ_STR(t, g_trace, g_want);
    CHECK(t, kf_is(&g_rig.kf, key, "again", 5));
}

static void t_failure_at_each_step_cleans_the_per_key_temp(ctest_t *t) {
    static const char *const keys[] = {"k", KEY64};
    static const unsigned steps[] = {1, 2, 3, 4, 6, 7}; /* openat, write, fchmod, fsync, renameat, directory fsync */
    for (size_t i = 0; i < 2; i++) {
        for (size_t j = 0; j < sizeof steps / sizeof steps[0]; j++) {
            fail_at(t, keys[i], steps[j]);
        }
    }
}

static void t_two_keys_use_two_temp_names(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK_EQ_I64(t, rep("a", "AA", 2), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rep("b", "BBB", 3), PORTS_KFS_OK);
    trace_now();
    CHECK_EQ_STR(t, g_trace, "O(.a.tmp)WMSCN(.a.tmp>a)sO(.b.tmp)WMSCN(.b.tmp>b)s");
    CHECK(t, kf_is(&g_rig.kf, "a", "AA", 2) && kf_is(&g_rig.kf, "b", "BBB", 3));
    CHECK_EQ_U64(t, kf_dent_count(&g_rig.kf), 2);
    kf_log_reset(&g_rig.kf);
    CHECK_EQ_I64(t, rep("k", "1", 1), PORTS_KFS_OK); /* a key and the key "<key>.tmp": still two temp names */
    CHECK_EQ_I64(t, rep("k.tmp", "2", 1), PORTS_KFS_OK);
    trace_now();
    CHECK_EQ_STR(t, g_trace, "O(.k.tmp)WMSCN(.k.tmp>k)sO(.k.tmp.tmp)WMSCN(.k.tmp.tmp>k.tmp)s");
    CHECK(t, kf_is(&g_rig.kf, "k", "1", 1) && kf_is(&g_rig.kf, "k.tmp", "2", 1));
    CHECK_EQ_U64(t, kf_dent_count(&g_rig.kf), 4);
}

static void t_a_failed_replace_leaves_another_keys_temp_alone(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, ".b.tmp", "in flight elsewhere", 19));
    kf_fail(&g_rig.kf, 3, 1u, EIO); /* the fchmod of replace("a") fails: its cleanup unlinks ONLY ".a.tmp" */
    CHECK_EQ_I64(t, rep("a", "x", 1), PORTS_KFS_E_IO);
    trace_now();
    CHECK_EQ_STR(t, g_trace, "O(.a.tmp)WMCL(.a.tmp)");
    CHECK(t, kf_is(&g_rig.kf, ".b.tmp", "in flight elsewhere", 19));
    CHECK(t, !kf_has(&g_rig.kf, ".a.tmp"));
    kf_fail(&g_rig.kf, 0, 0, 0);
    CHECK_EQ_I64(t, rep("a", "x", 1), PORTS_KFS_OK); /* control: no fault, the other temp is still untouched */
    CHECK(t, kf_is(&g_rig.kf, ".b.tmp", "in flight elsewhere", 19));
    CHECK(t, kf_is(&g_rig.kf, "a", "x", 1));
}

static void t_list_skips_per_key_and_old_temp_names(ctest_t *t) {
    ports_kfs_dirent_t ent[4];
    uint32_t cnt = 99u;
    bool more = true;
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "a", "1", 1));
    CHECK(t, kf_put(&g_rig.kf, ".a.tmp", "t", 1));
    CHECK(t, kf_put(&g_rig.kf, ".posix_fs.tmp", "old", 3));
    CHECK(t, kf_put(&g_rig.kf, "k.tmp", "key", 3)); /* control: a valid key that merely ends in ".tmp" */
    CHECK(t, kf_put(&g_rig.kf, "z", "2", 1));
    CHECK(t, kf_put(&g_rig.kf, "." KEY64 ".tmp", "long", 4));
    CHECK_EQ_I64(t, g_rig.port.ops->list(g_rig.port.ctx, NM(""), ent, 4, &cnt, &more), PORTS_KFS_OK);
    CHECK_EQ_U64(t, cnt, 3);
    CHECK(t, !more);
    CHECK_EQ_STR(t, ent[0].name, "a");
    CHECK_EQ_STR(t, ent[1].name, "k.tmp");
    CHECK_EQ_STR(t, ent[2].name, "z");
}

static void t_old_fixed_leftover_is_left_alone_by_replace(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, ".posix_fs.tmp", "old crash leftover", 18));
    CHECK_EQ_I64(t, rep("k", "new", 3), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, ".posix_fs.tmp", "old crash leftover", 18)); /* not truncated, not renamed */
    CHECK(t, kf_is(&g_rig.kf, "k", "new", 3));
    CHECK(t, !kf_has(&g_rig.kf, ".k.tmp"));
    CHECK_EQ_U64(t, kf_dent_count(&g_rig.kf), 2);
    kf_log_reset(&g_rig.kf); /* and a failing replace (fsync of the data) leaves it alone as well */
    kf_fail(&g_rig.kf, 4, 1u, EIO);
    CHECK_EQ_I64(t, rep("j", "x", 1), PORTS_KFS_E_IO);
    trace_now();
    CHECK_EQ_STR(t, g_trace, "O(.j.tmp)WMSCL(.j.tmp)");
    CHECK(t, kf_is(&g_rig.kf, ".posix_fs.tmp", "old crash leftover", 18));
}

static void t_a_leftover_per_key_temp_is_truncated_by_the_next_replace(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, ".k.tmp", "stale bytes from a crash, longer than the new content", 52));
    CHECK(t, kf_put(&g_rig.kf, ".j.tmp", "another key's leftover", 22));
    CHECK_EQ_I64(t, rep("k", "new", 3), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "k", "new", 3));
    CHECK(t, !kf_has(&g_rig.kf, ".k.tmp"));
    CHECK(t, kf_is(&g_rig.kf, ".j.tmp", "another key's leftover", 22)); /* control: only its own key's temp is reused */
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "OWMSCNs");
}

CTEST_SUITE("posix_fs_tempname",
    {"success_sequence_names_the_per_key_temp", t_success_sequence_names_the_per_key_temp},
    {"longest_temp_name_is_name_max_plus_five", t_longest_temp_name_is_name_max_plus_five},
    {"failure_at_each_step_cleans_the_per_key_temp", t_failure_at_each_step_cleans_the_per_key_temp},
    {"two_keys_use_two_temp_names", t_two_keys_use_two_temp_names},
    {"a_failed_replace_leaves_another_keys_temp_alone", t_a_failed_replace_leaves_another_keys_temp_alone},
    {"list_skips_per_key_and_old_temp_names", t_list_skips_per_key_and_old_temp_names},
    {"old_fixed_leftover_is_left_alone_by_replace", t_old_fixed_leftover_is_left_alone_by_replace},
    {"a_leftover_per_key_temp_is_truncated_by_the_next_replace", t_a_leftover_per_key_temp_is_truncated_by_the_next_replace})

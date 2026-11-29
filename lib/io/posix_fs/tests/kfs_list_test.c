/* posix_fs: list. Bytewise ascending order, `after` as a strict bound, paging with `more`, the entries that are
 * never listed (temp files and every invalid name), sizes, and the seam sequence. Public header and the kfs table
 * only. */
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/tests/kit.h"

static kit_rig_t g_rig;
static ports_kfs_dirent_t g_ent[16];
static uint32_t g_cnt;
static bool g_more;

/* Ten valid names, created in a scrambled order; sorted bytewise (unsigned) they are k_sorted. */
static const char *const k_scrambled[] = {"b", "\xc3\xa9", "a", "~z", "ab", "B", "a-", "1", "a b", "A1"};
static const char *const k_sorted[] = {"1", "A1", "B", "a", "a b", "a-", "ab", "b", "~z", "\xc3\xa9"};
#define NNAMES 10u

static void seed_names(bool reverse) {
    for (size_t i = 0; i < NNAMES; i++) {
        const char *nm = k_scrambled[reverse ? NNAMES - 1u - i : i];
        (void)kf_put(&g_rig.kf, nm, "xy", strlen(nm) % 3u); /* sizes 0..2 */
    }
}

static ports_kfs_err_t ls(core_str_t after, uint32_t cap) {
    g_cnt = 99u;
    g_more = true;
    return g_rig.port.ops->list(g_rig.port.ctx, after, g_ent, cap, &g_cnt, &g_more);
}

static void expect_names(ctest_t *t, size_t from, uint32_t n) {
    CHECK_EQ_U64(t, g_cnt, n);
    for (uint32_t i = 0; i < n && i < 16u; i++) {
        const char *want = k_sorted[from + i];
        CHECK_EQ_STR(t, g_ent[i].name, want);
        CHECK_EQ_U64(t, g_ent[i].name_len, strlen(want));
        CHECK_EQ_U64(t, g_ent[i].size, strlen(want) % 3u);
    }
}

static void t_list_is_ascending_bytewise_whatever_the_directory_order(ctest_t *t) {
    for (int rev = 0; rev < 2; rev++) {
        kit_rig_open(t, &g_rig);
        seed_names(rev != 0);
        CHECK_EQ_I64(t, ls(NM(""), 16), PORTS_KFS_OK);
        expect_names(t, 0, NNAMES);
        CHECK(t, !g_more);
    }
}

static void t_list_paging_follows_the_last_name(ctest_t *t) {
    static const uint32_t caps[] = {1, 2, 3, 4, 9, 10};
    for (size_t c = 0; c < sizeof caps / sizeof caps[0]; c++) {
        size_t got = 0;
        char after[PORTS_KFS_NAME_MAX + 1u] = "";
        size_t after_len = 0;
        kit_rig_open(t, &g_rig);
        seed_names(false);
        for (int guard = 0; guard < 12 && got < NNAMES; guard++) {
            CHECK_EQ_I64(t, ls((core_str_t){after, after_len}, caps[c]), PORTS_KFS_OK);
            uint32_t want = (NNAMES - got < caps[c]) ? (uint32_t)(NNAMES - got) : caps[c];
            expect_names(t, got, want);
            CHECK_EQ_I64(t, g_more ? 1 : 0, (got + want < NNAMES) ? 1 : 0);
            got += want;
            memcpy(after, g_ent[want - 1u].name, g_ent[want - 1u].name_len + 1u);
            after_len = g_ent[want - 1u].name_len;
        }
        CHECK_EQ_U64(t, got, NNAMES);
    }
}

static void t_more_is_false_at_the_exact_cap_and_true_one_below(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    seed_names(false);
    CHECK_EQ_I64(t, ls(NM(""), 10), PORTS_KFS_OK);
    CHECK(t, !g_more);
    CHECK_EQ_I64(t, ls(NM(""), 9), PORTS_KFS_OK);
    CHECK(t, g_more);
    CHECK_EQ_U64(t, g_cnt, 9);
    CHECK_EQ_I64(t, ls(NM(""), 16), PORTS_KFS_OK);
    CHECK(t, !g_more);
}

static void t_after_is_a_strict_bytewise_bound(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    seed_names(false);
    CHECK_EQ_I64(t, ls(NM("a"), 16), PORTS_KFS_OK); /* "a" itself is excluded; "a b", "a-", "ab" follow it */
    expect_names(t, 4, 6);
    CHECK_EQ_I64(t, ls(NM("a c"), 16), PORTS_KFS_OK); /* a name that does not exist works as a bound */
    expect_names(t, 5, 5);
    CHECK_EQ_I64(t, ls(NM("zzzz"), 16), PORTS_KFS_OK);
    expect_names(t, 8, 2); /* '~' (0x7e) and 0xc3 are both above 'z' (0x7a) */
    CHECK_EQ_I64(t, ls(NM("\xc3\xa9"), 16), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_cnt, 0);
    CHECK(t, !g_more);
}

static void t_after_is_not_validated(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    seed_names(false);
    CHECK_EQ_I64(t, ls(NM(".zz"), 16), PORTS_KFS_OK); /* '.' (0x2e) is below '1' (0x31) */
    expect_names(t, 0, NNAMES);
    CHECK_EQ_I64(t, ls(NM("a/b"), 16), PORTS_KFS_OK); /* above "a b", "a-" ('-' < '/') and "a" */
    expect_names(t, 6, 4);
    CHECK_EQ_I64(t, ls(NM("0123456789012345678901234567890123456789012345678901234567890123456789"), 16), PORTS_KFS_OK);
    expect_names(t, 0, NNAMES); /* 70 bytes, longer than any name, below "1": still just a bound */
}

static void t_names_that_are_not_keys_are_never_listed(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    (void)kf_put(&g_rig.kf, ".k.tmp", "temp", 4);
    (void)kf_put(&g_rig.kf, ".hidden", "h", 1);
    (void)kf_put(&g_rig.kf, "a\tb", "c", 1);
    (void)kf_put(&g_rig.kf, "x/y", "s", 1);
    (void)kf_put(&g_rig.kf, "0123456789012345678901234567890123456789012345678901234567890123x", "L", 1); /* 65 */
    (void)kf_put(&g_rig.kf, "0123456789012345678901234567890123456789012345678901234567890123", "ok", 2); /* 64 */
    (void)kf_put(&g_rig.kf, "z", "", 0);
    CHECK_EQ_I64(t, ls(NM(""), 16), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_cnt, 2);
    CHECK_EQ_U64(t, g_ent[0].name_len, 64);
    CHECK_EQ_U64(t, g_ent[0].size, 2);
    CHECK_EQ_STR(t, g_ent[1].name, "z");
    CHECK(t, !g_more);
    CHECK_EQ_I64(t, ls(NM(""), 1), PORTS_KFS_OK); /* invalid names do not take a slot nor set `more` */
    CHECK_EQ_U64(t, g_cnt, 1);
    CHECK(t, g_more);
    CHECK_EQ_I64(t, ls(NM("z"), 1), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_cnt, 0);
    CHECK(t, !g_more);
}

static void put_all(const char *const *names, size_t n) {
    for (size_t i = 0; i < n; i++) {
        (void)kf_put(&g_rig.kf, names[i], "", 0);
    }
}

static void check_names(ctest_t *t, const char *const *want, uint32_t n) {
    CHECK_EQ_U64(t, g_cnt, n);
    for (uint32_t i = 0; i < n && i < 16u; i++) {
        CHECK_EQ_STR(t, g_ent[i].name, want[i]);
    }
}

static void t_entries_arriving_in_descending_order(ctest_t *t) {
    static const char *const desc[] = {"f", "e", "d", "c", "b", "a"};
    static const char *const asc[] = {"a", "b", "c", "d", "e", "f"};
    kit_rig_open(t, &g_rig);
    put_all(desc, 6);
    CHECK_EQ_I64(t, ls(NM(""), 16), PORTS_KFS_OK);
    check_names(t, asc, 6);
    CHECK(t, !g_more);
    CHECK_EQ_I64(t, ls(NM(""), 3), PORTS_KFS_OK); /* every new candidate is smaller than all stored */
    check_names(t, asc, 3);
    CHECK(t, g_more);
}

static void t_a_full_out_drops_a_larger_candidate_and_sets_more(ctest_t *t) {
    static const char *const asc[] = {"a", "b", "c", "d", "e"};
    static const char *const mixed[] = {"d", "a", "e", "c", "b"};
    kit_rig_open(t, &g_rig);
    put_all(asc, 5);
    CHECK_EQ_I64(t, ls(NM(""), 2), PORTS_KFS_OK); /* "c", "d", "e" arrive after the page is full */
    check_names(t, asc, 2);
    CHECK(t, g_more);
    kit_rig_open(t, &g_rig);
    put_all(mixed, 5);
    CHECK_EQ_I64(t, ls(NM(""), 3), PORTS_KFS_OK); /* inserts in the middle, evicts the largest */
    check_names(t, asc, 3);
    CHECK(t, g_more);
    CHECK_EQ_I64(t, ls(NM("c"), 2), PORTS_KFS_OK);
    check_names(t, asc + 3, 2);
    CHECK(t, !g_more);
}

static void t_after_is_read_within_its_length_only(ctest_t *t) {
    static const char *const names[] = {"ab", "abc", "b", "a"};
    static const char *const want[] = {"abc", "b"};
    static const char buf_ff[] = {'a', 'b', (char)0xFF};
    static const char buf_nul[] = {'a', 'b', '\0', 'c'};
    kit_rig_open(t, &g_rig);
    put_all(names, 4);
    CHECK_EQ_I64(t, ls((core_str_t){buf_ff, 2}, 16), PORTS_KFS_OK); /* the byte after "ab" is not part of it */
    check_names(t, want, 2);
    CHECK(t, !g_more);
    CHECK_EQ_I64(t, ls((core_str_t){buf_nul, 3}, 16), PORTS_KFS_OK); /* "ab" + NUL byte: not a C string */
    check_names(t, want, 2);
    CHECK_EQ_I64(t, ls((core_str_t){buf_nul, 2}, 1), PORTS_KFS_OK);
    check_names(t, want, 1);
    CHECK(t, g_more);
}

static void t_an_empty_directory_and_a_temp_only_directory(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK_EQ_I64(t, ls(NM(""), 1), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_cnt, 0);
    CHECK(t, !g_more);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "BXXXE");
    (void)kf_put(&g_rig.kf, ".k.tmp", "temp", 4);
    CHECK_EQ_I64(t, ls(NM(""), 1), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_cnt, 0);
    CHECK(t, !g_more);
}

static void t_list_sequence_is_one_scan_then_one_stat_per_entry(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    (void)kf_put(&g_rig.kf, "c", "3", 1);
    (void)kf_put(&g_rig.kf, "a", "1", 1);
    (void)kf_put(&g_rig.kf, "b", "2", 1);
    CHECK_EQ_I64(t, ls(NM(""), 2), PORTS_KFS_OK);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "BXXXXXXEQQ"); /* ".", "..", 3 names, end; stats only for the 2 returned */
    CHECK(t, g_more);
    CHECK_EQ_U64(t, g_rig.kf.iters, 0);
}

static void t_list_sees_changes_made_between_calls(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK_EQ_I64(t, g_rig.port.ops->replace(g_rig.port.ctx, NM("k"), "12345", 5, 0600u), PORTS_KFS_OK);
    CHECK_EQ_I64(t, ls(NM(""), 4), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_cnt, 1);
    CHECK_EQ_U64(t, g_ent[0].size, 5);
    CHECK_EQ_I64(t, g_rig.port.ops->append_sync(g_rig.port.ctx, NM("k"), "67", 2), PORTS_KFS_OK);
    CHECK_EQ_I64(t, ls(NM(""), 4), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_ent[0].size, 7);
    CHECK_EQ_I64(t, g_rig.port.ops->remove(g_rig.port.ctx, NM("k")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, ls(NM(""), 4), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_cnt, 0);
}

CTEST_SUITE("posix_fs_list",
    {"list_is_ascending_bytewise_whatever_the_directory_order", t_list_is_ascending_bytewise_whatever_the_directory_order},
    {"list_paging_follows_the_last_name", t_list_paging_follows_the_last_name},
    {"more_is_false_at_the_exact_cap_and_true_one_below", t_more_is_false_at_the_exact_cap_and_true_one_below},
    {"after_is_a_strict_bytewise_bound", t_after_is_a_strict_bytewise_bound},
    {"after_is_not_validated", t_after_is_not_validated},
    {"names_that_are_not_keys_are_never_listed", t_names_that_are_not_keys_are_never_listed},
    {"entries_arriving_in_descending_order", t_entries_arriving_in_descending_order},
    {"a_full_out_drops_a_larger_candidate_and_sets_more", t_a_full_out_drops_a_larger_candidate_and_sets_more},
    {"after_is_read_within_its_length_only", t_after_is_read_within_its_length_only},
    {"an_empty_directory_and_a_temp_only_directory", t_an_empty_directory_and_a_temp_only_directory},
    {"list_sequence_is_one_scan_then_one_stat_per_entry", t_list_sequence_is_one_scan_then_one_stat_per_entry},
    {"list_sees_changes_made_between_calls", t_list_sees_changes_made_between_calls})

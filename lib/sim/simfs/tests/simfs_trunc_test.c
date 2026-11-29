/* Tests for simfs truncate (ports.h contract plus simfs.h): shrinking to 0, to the middle and to the same size, the
 * larger-size ARG (never extends), NOT_FOUND and NAME, the 2 steps / 1 fsync of every successful call, a read and
 * an append after a truncate, the FSYNC_IO fault, a crash after each of the two steps (old length after step 1,
 * the new one after step 2), and faults that must not touch truncate. Public headers only. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/sim/simfs/simfs.h"
#include "ctest/ctest.h"

#define NF 8u
#define DCAP 4096u
#define E_OK PORTS_KFS_OK
#define E_IO PORTS_KFS_E_IO
#define E_NF PORTS_KFS_E_NOT_FOUND
#define E_NAME PORTS_KFS_E_NAME
#define E_ARG PORTS_KFS_E_ARG

static _Alignas(16) unsigned char g_raw[NF * 128u + DCAP + 256u];
static simfs_t g_fs;
static ports_kfs_t g_k;
static unsigned char g_buf[256];

static core_str_t S(const char *c) {
    core_str_t s = {c, strlen(c)};
    return s;
}

static void rig(ctest_t *t) {
    size_t b = simfs_storage_bytes(NF, DCAP);
    CHECK(t, b > 0 && b <= sizeof g_raw);
    CHECK(t, simfs_init(&g_fs, g_raw, b, NF, DCAP));
    g_k = simfs_port(&g_fs);
}

static ports_kfs_err_t put(const char *nm, const char *d) {
    return g_k.ops->replace(g_k.ctx, S(nm), d, strlen(d), 0640);
}

static ports_kfs_err_t trn(const char *nm, uint64_t size) {
    return g_k.ops->truncate(g_k.ctx, S(nm), size);
}

/* The file exists and holds exactly `want` (checked through read_all, read_at and list). */
static void is(ctest_t *t, const char *nm, const char *want) {
    size_t n = 99u;
    size_t len = strlen(want);
    static ports_kfs_dirent_t e[NF];
    uint32_t cnt = 0;
    bool more = true, seen = false;
    memset(g_buf, 0xEE, sizeof g_buf);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S(nm), g_buf, sizeof g_buf, &n), E_OK);
    CHECK_EQ_U64(t, n, len);
    CHECK_EQ_MEM(t, g_buf, len, want, len);
    n = 99u;
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S(nm), 0, g_buf, sizeof g_buf, &n), E_OK);
    CHECK_EQ_U64(t, n, len);
    CHECK_EQ_I64(t, g_k.ops->list(g_k.ctx, S(""), e, NF, &cnt, &more), E_OK);
    for (uint32_t i = 0; i < cnt; i++) {
        if (strcmp(e[i].name, nm) == 0) {
            seen = true;
            CHECK_EQ_U64(t, e[i].size, len);
        }
    }
    CHECK(t, seen);
}

static void t_shrink_to_middle_zero_and_same(ctest_t *t) {
    uint16_t mode = 0;
    rig(t);
    CHECK_EQ_I64(t, put("k", "0123456789"), E_OK);
    CHECK_EQ_I64(t, put("other", "keep me"), E_OK);
    CHECK_EQ_I64(t, trn("k", 4), E_OK);
    is(t, "k", "0123");
    is(t, "other", "keep me");
    CHECK(t, simfs_mode(&g_fs, S("k"), &mode));
    CHECK_EQ_U64(t, mode, 0640);
    CHECK_EQ_I64(t, trn("k", 4), E_OK); /* the same size: an OK no-op */
    is(t, "k", "0123");
    CHECK_EQ_I64(t, trn("k", 3), E_OK); /* by one byte */
    is(t, "k", "012");
    CHECK_EQ_I64(t, trn("k", 1), E_OK);
    is(t, "k", "0");
    CHECK_EQ_I64(t, trn("k", 0), E_OK); /* to 0: empty but still there */
    is(t, "k", "");
    CHECK_EQ_I64(t, trn("k", 0), E_OK); /* 0 of 0 */
    is(t, "k", "");
    is(t, "other", "keep me");
}

static void t_larger_size_is_arg_and_never_extends(ctest_t *t) {
    rig(t);
    CHECK_EQ_I64(t, put("k", "0123456789"), E_OK);
    CHECK_EQ_I64(t, trn("k", 11), E_ARG); /* one past the size */
    is(t, "k", "0123456789");
    CHECK_EQ_I64(t, trn("k", 4096), E_ARG);
    CHECK_EQ_I64(t, trn("k", 0x100000000ull), E_ARG);
    CHECK_EQ_I64(t, trn("k", UINT64_MAX), E_ARG);
    is(t, "k", "0123456789");
    CHECK_EQ_I64(t, trn("k", 10), E_OK); /* control: the size itself passes */
    CHECK_EQ_I64(t, trn("k", 3), E_OK);
    CHECK_EQ_I64(t, trn("k", 4), E_ARG); /* the old bytes are gone: no way back up */
    CHECK_EQ_I64(t, trn("k", 10), E_ARG);
    is(t, "k", "012");
    CHECK_EQ_I64(t, trn("k", 0), E_OK);
    CHECK_EQ_I64(t, trn("k", 1), E_ARG);
    is(t, "k", "");
}

static void t_not_found_name_and_null_ctx(ctest_t *t) {
    static const char *const bad[] = {".", "..", ".hidden", "a/b", "/a", "", "a\x7f"};
    char long_name[PORTS_KFS_NAME_MAX + 2u];
    uint32_t cnt = 0;
    bool more = false;
    static ports_kfs_dirent_t e[NF];
    rig(t);
    CHECK_EQ_I64(t, put("k", "abc"), E_OK);
    CHECK_EQ_I64(t, trn("nope", 0), E_NF);
    CHECK_EQ_I64(t, trn("nope", 5), E_NF);
    CHECK_EQ_I64(t, g_k.ops->list(g_k.ctx, S(""), e, NF, &cnt, &more), E_OK);
    CHECK_EQ_U64(t, cnt, 1); /* nothing was created */
    CHECK_EQ_I64(t, trn("k", 3), E_OK); /* control */
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CHECK_EQ_I64(t, trn(bad[i], 0), E_NAME);
    }
    memset(long_name, 'n', sizeof long_name);
    long_name[PORTS_KFS_NAME_MAX + 1u] = '\0';
    CHECK_EQ_I64(t, trn(long_name, 0), E_NAME);
    long_name[PORTS_KFS_NAME_MAX] = '\0';
    CHECK_EQ_I64(t, trn(long_name, 0), E_NF); /* NAME_MAX bytes is a valid name */
    CHECK_EQ_I64(t, g_k.ops->truncate(NULL, S("k"), 0), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->truncate(g_k.ctx, (core_str_t){NULL, 1}, 0), E_ARG);
    is(t, "k", "abc");
}

static void t_two_steps_one_fsync_per_success(ctest_t *t) {
    uint64_t s0, f0;
    rig(t);
    CHECK_EQ_I64(t, put("k", "0123456789"), E_OK);
    s0 = simfs_steps(&g_fs);
    f0 = simfs_fsyncs(&g_fs);
    CHECK_EQ_I64(t, trn("k", 6), E_OK);
    CHECK_EQ_U64(t, simfs_steps(&g_fs) - s0, 2);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs) - f0, 1);
    CHECK_EQ_I64(t, trn("k", 6), E_OK); /* same size: still 2 steps and an fsync */
    CHECK_EQ_U64(t, simfs_steps(&g_fs) - s0, 4);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs) - f0, 2);
    CHECK_EQ_I64(t, trn("k", 0), E_OK);
    CHECK_EQ_U64(t, simfs_steps(&g_fs) - s0, 6);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs) - f0, 3);
    /* the failing calls walk nothing */
    CHECK_EQ_I64(t, trn("k", 1), E_ARG);
    CHECK_EQ_I64(t, trn("nope", 0), E_NF);
    CHECK_EQ_I64(t, trn("a/b", 0), E_NAME);
    CHECK_EQ_U64(t, simfs_steps(&g_fs) - s0, 6);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs) - f0, 3);
}

static void t_read_and_append_after_truncate(ctest_t *t) {
    size_t n = 99u;
    uint64_t before = 0, after = 0;
    rig(t);
    CHECK_EQ_I64(t, put("k", "0123456789"), E_OK);
    CHECK_EQ_I64(t, g_k.ops->free_bytes(g_k.ctx, &before), E_OK);
    CHECK_EQ_I64(t, trn("k", 4), E_OK);
    CHECK_EQ_I64(t, g_k.ops->free_bytes(g_k.ctx, &after), E_OK); /* the dropped bytes are free again */
    CHECK_EQ_U64(t, after, before + 6u);
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("k"), 2, g_buf, 8, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_MEM(t, g_buf, 2, "23", 2);
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("k"), 4, g_buf, 8, &n), E_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("k"), 6, g_buf, 8, &n), E_OK); /* old bytes do not come back */
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("k"), "XY", 2), E_OK);
    is(t, "k", "0123XY");
    CHECK_EQ_I64(t, trn("k", 0), E_OK);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("k"), "Z", 1), E_OK);
    is(t, "k", "Z");
    CHECK_EQ_I64(t, trn("k", 1), E_OK);
    CHECK_EQ_I64(t, put("k", "replaced"), E_OK); /* replace after truncate */
    is(t, "k", "replaced");
    CHECK_EQ_I64(t, trn("k", 3), E_OK);
    CHECK_EQ_I64(t, g_k.ops->remove(g_k.ctx, S("k")), E_OK); /* remove after truncate */
    CHECK_EQ_I64(t, trn("k", 0), E_NF);
}

static void t_truncate_frees_room_for_a_replace(ctest_t *t) {
    static char big[DCAP];
    rig(t);
    memset(big, 'b', sizeof big);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("k"), big, 3000, 0600), E_OK);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("j"), big, 2000, 0600), PORTS_KFS_E_NO_SPACE); /* control */
    CHECK_EQ_I64(t, trn("k", 100), E_OK);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("j"), big, 2000, 0600), E_OK);
}

static void t_fsync_fault_rolls_back(ctest_t *t) {
    simfs_fault_t f = {SIMFS_FAULT_FSYNC_IO, 1};
    uint64_t s0, f0;
    rig(t);
    CHECK_EQ_I64(t, put("k", "0123456789"), E_OK);
    s0 = simfs_steps(&g_fs);
    f0 = simfs_fsyncs(&g_fs);
    CHECK(t, simfs_fault(&g_fs, &f));
    CHECK_EQ_I64(t, trn("k", 4), E_IO);
    is(t, "k", "0123456789"); /* rolled back: the old length */
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs) - f0, 1);
    CHECK_EQ_U64(t, simfs_steps(&g_fs) - s0, 2);
    CHECK_EQ_I64(t, trn("k", 4), E_OK); /* one-shot: the retry works */
    is(t, "k", "0123");
    f.arg = 1;
    CHECK(t, simfs_fault(&g_fs, &f));
    CHECK_EQ_I64(t, trn("k", 4), E_IO); /* same size: it still fsyncs, so the fault still fires */
    is(t, "k", "0123");
    CHECK_EQ_I64(t, trn("k", 0), E_OK);
    f.arg = 3; /* the 3rd fsync after arming: a replace has two, so it is the truncate's */
    CHECK(t, simfs_fault(&g_fs, &f));
    CHECK_EQ_I64(t, put("k", "abcdef"), E_OK);
    CHECK_EQ_I64(t, trn("k", 2), E_IO);
    is(t, "k", "abcdef");
}

static void t_crash_after_each_step(ctest_t *t) {
    simfs_fault_t c = {SIMFS_FAULT_CRASH, 1};
    rig(t);
    CHECK_EQ_I64(t, put("k", "0123456789"), E_OK);
    CHECK(t, simfs_fault(&g_fs, &c));
    CHECK_EQ_I64(t, trn("k", 4), E_IO); /* crash after step 1: the truncation was not durable */
    is(t, "k", "0123456789");
    c.arg = 2;
    CHECK(t, simfs_fault(&g_fs, &c));
    CHECK_EQ_I64(t, trn("k", 4), E_IO); /* crash after step 2 (the last): the new length is durable */
    is(t, "k", "0123");
    c.arg = 3;
    CHECK(t, simfs_fault(&g_fs, &c));
    CHECK_EQ_I64(t, trn("k", 2), E_OK); /* control: only 2 steps, the 3rd step is the next call's */
    is(t, "k", "01");
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("k"), "Q", 1), E_IO); /* its step 1 is the 3rd: crash, not durable */
    is(t, "k", "01");
}

static void t_crash_with_nothing_to_drop_and_to_zero(ctest_t *t) {
    simfs_fault_t c = {SIMFS_FAULT_CRASH, 1};
    rig(t);
    CHECK_EQ_I64(t, put("k", "abc"), E_OK);
    CHECK(t, simfs_fault(&g_fs, &c));
    CHECK_EQ_I64(t, trn("k", 3), E_IO); /* same size: either point leaves the same content */
    is(t, "k", "abc");
    c.arg = 2;
    CHECK(t, simfs_fault(&g_fs, &c));
    CHECK_EQ_I64(t, trn("k", 3), E_IO);
    is(t, "k", "abc");
    CHECK(t, simfs_fault(&g_fs, &c));
    CHECK_EQ_I64(t, trn("k", 0), E_IO); /* to 0, durable after step 2 */
    is(t, "k", "");
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("k"), "z", 1), E_OK); /* usable after the crash */
    is(t, "k", "z");
}

static void t_argument_failures_leave_the_crash_armed(ctest_t *t) {
    simfs_fault_t c = {SIMFS_FAULT_CRASH, 1};
    rig(t);
    CHECK_EQ_I64(t, put("k", "abc"), E_OK);
    CHECK(t, simfs_fault(&g_fs, &c));
    CHECK_EQ_I64(t, trn("k", 9), E_ARG);   /* argument failures walk no step: the crash stays armed */
    CHECK_EQ_I64(t, trn("nope", 0), E_NF);
    is(t, "k", "abc");
    CHECK_EQ_I64(t, trn("k", 1), E_IO);    /* now it fires at step 1 of this call */
    is(t, "k", "abc");
}

static void t_other_faults_do_not_touch_truncate(ctest_t *t) {
    simfs_fault_t f = {SIMFS_FAULT_RENAME_IO, 1};
    rig(t);
    CHECK_EQ_I64(t, put("k", "0123456789"), E_OK);
    CHECK(t, simfs_fault(&g_fs, &f));
    CHECK_EQ_I64(t, trn("k", 8), E_OK); /* no rename step in a truncate */
    f.kind = SIMFS_FAULT_TORN_APPEND;
    f.arg = 0;
    CHECK(t, simfs_fault(&g_fs, &f));
    CHECK_EQ_I64(t, trn("k", 6), E_OK);
    is(t, "k", "012345");
    CHECK_EQ_I64(t, put("k", "x"), PORTS_KFS_E_IO); /* control: the rename fault was still armed for the replace */
    is(t, "k", "012345");
    f.kind = SIMFS_FAULT_NO_SPACE;
    f.arg = 0; /* the limit is below what is used: a truncate only frees, it never needs room */
    CHECK(t, simfs_fault(&g_fs, &f));
    CHECK_EQ_I64(t, trn("k", 2), E_OK);
    is(t, "k", "01");
    CHECK_EQ_I64(t, put("k", "x"), PORTS_KFS_E_NO_SPACE); /* control: the limit is armed */
}

CTEST_SUITE("simfs_truncate",
    {"shrink_to_middle_zero_and_same", t_shrink_to_middle_zero_and_same},
    {"larger_size_is_arg_and_never_extends", t_larger_size_is_arg_and_never_extends},
    {"not_found_name_and_null_ctx", t_not_found_name_and_null_ctx},
    {"two_steps_one_fsync_per_success", t_two_steps_one_fsync_per_success},
    {"read_and_append_after_truncate", t_read_and_append_after_truncate},
    {"truncate_frees_room_for_a_replace", t_truncate_frees_room_for_a_replace},
    {"fsync_fault_rolls_back", t_fsync_fault_rolls_back},
    {"crash_after_each_step", t_crash_after_each_step},
    {"crash_with_nothing_to_drop_and_to_zero", t_crash_with_nothing_to_drop_and_to_zero},
    {"argument_failures_leave_the_crash_armed", t_argument_failures_leave_the_crash_armed},
    {"other_faults_do_not_touch_truncate", t_other_faults_do_not_touch_truncate})

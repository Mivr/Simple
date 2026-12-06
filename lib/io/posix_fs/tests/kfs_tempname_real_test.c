/* posix_fs: per-key temp names on a REAL directory under $TMPDIR (the cwd when unset): two posix_fs objects on one
 * directory replace two different names from two threads at once; a leftover per-key temp is truncated;
 * an old ".posix_fs.tmp" is left alone and never listed. Threads come from the osal table; no sleeps, bounded loops.
 * Public header, the kfs table and the osal table only. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/osal/osal.h"
#include "lib/io/posix_fs/tests/kit.h"

#define ROUNDS 100u /* threaded case; every round is a replace with fsyncs, so it stays modest on a loaded machine */
#define CONTROL_ROUNDS 20u /* single-thread control case */
#define BODY 3000u
#define STACK_BYTES (256u * 1024u)

typedef struct worker_t {
    posix_fs_t fs;
    const char *key;
    unsigned char tag;
    unsigned char body[BODY];
    unsigned failures;
    size_t last_len;
} worker_t;

_Alignas(64) static unsigned char g_stack[2][STACK_BYTES];
static worker_t g_w[2];
static char g_dir[KIT_PATH_MAX];
static unsigned char g_got[BODY];

/* Distinct content per (tag, round): the length and every byte depend on both. */
static size_t content(worker_t *w, unsigned round) {
    size_t len = 1000u + (size_t)((round * 7u + w->tag) % 2000u);
    for (size_t i = 0; i < len; i++) {
        w->body[i] = (unsigned char)(w->tag + round * 13u + i * 3u);
    }
    return len;
}

static void run_rounds(worker_t *w, unsigned rounds) {
    ports_kfs_t k = posix_fs_port(&w->fs);
    for (unsigned r = 0; r < rounds; r++) {
        size_t len = content(w, r);
        ports_kfs_err_t st = k.ops->replace(k.ctx, (core_str_t){w->key, strlen(w->key)}, w->body, len, 0600u);
        w->failures += st == PORTS_KFS_OK ? 0u : 1u;
        w->last_len = len;
    }
}

static void worker_main(void *arg) { run_rounds((worker_t *)arg, ROUNDS); }

static void open_two(ctest_t *t) {
    memset(g_w, 0, sizeof g_w);
    g_w[0].key = "book";
    g_w[0].tag = 11;
    g_w[1].key = "index.cache";
    g_w[1].tag = 77;
    kit_tmpdir_make(t, g_dir);
    for (size_t i = 0; i < 2; i++) {
        CHECK_EQ_I64(t, posix_fs_open(&g_w[i].fs, &posix_fs_sys_libc, NULL, g_dir, 0700u), PORTS_KFS_OK);
    }
}

/* After the rounds: both keys read back their LAST content exactly, nothing else is in the directory. */
static void check_final(ctest_t *t, unsigned rounds) {
    for (size_t i = 0; i < 2; i++) {
        size_t n = 0;
        size_t want = content(&g_w[i], rounds - 1u);
        CHECK_EQ_U64(t, g_w[i].failures, 0);
        CHECK(t, kit_dir_read(g_dir, g_w[i].key, g_got, sizeof g_got, &n));
        CHECK_EQ_U64(t, n, want);
        CHECK(t, n == want && memcmp(g_got, g_w[i].body, want) == 0);
        posix_fs_close(&g_w[i].fs);
    }
    CHECK_EQ_U64(t, kit_dir_count(g_dir), 2); /* no temp file is left */
    CHECK_EQ_U64(t, kit_tmpdir_remove(t, g_dir), 2);
}

static void t_one_thread_two_objects_control(ctest_t *t) {
    size_t fds = kit_fd_count();
    open_two(t);
    run_rounds(&g_w[0], CONTROL_ROUNDS);
    run_rounds(&g_w[1], CONTROL_ROUNDS);
    check_final(t, CONTROL_ROUNDS);
    CHECK_EQ_U64(t, kit_fd_count(), fds);
}

static void t_two_threads_two_objects_one_directory(ctest_t *t) {
    const ports_osal_t *os = osal_port();
    ports_thread_t th[2];
    size_t fds = kit_fd_count();
    open_two(t);
    for (size_t i = 0; i < 2; i++) {
        CHECK_EQ_I64(t, os->ops->thread_start(os->ctx, &th[i], g_stack[i], STACK_BYTES, worker_main, &g_w[i]),
                     PORTS_OS_OK);
    }
    for (size_t i = 0; i < 2; i++) {
        CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, &th[i]), PORTS_OS_OK);
    }
    check_final(t, ROUNDS);
    CHECK_EQ_U64(t, kit_fd_count(), fds);
}

static void begin(ctest_t *t, posix_fs_t *fs) {
    kit_tmpdir_make(t, g_dir);
    CHECK_EQ_I64(t, posix_fs_open(fs, &posix_fs_sys_libc, NULL, g_dir, 0700u), PORTS_KFS_OK);
}

static void t_real_leftover_per_key_temp_is_truncated(ctest_t *t) {
    posix_fs_t fs;
    ports_kfs_t k;
    size_t n = 0;
    begin(t, &fs);
    k = posix_fs_port(&fs);
    CHECK(t, kit_dir_put(g_dir, ".k.tmp", "junk from a crash, much longer than the new content", 51));
    CHECK(t, kit_dir_put(g_dir, ".j.tmp", "another key's leftover", 22));
    CHECK(t, !kit_dir_read(g_dir, "k", g_got, sizeof g_got, &n)); /* control: "k" does not exist yet */
    CHECK_EQ_I64(t, k.ops->replace(k.ctx, NM("k"), "new", 3, 0600u), PORTS_KFS_OK);
    CHECK(t, kit_dir_read(g_dir, "k", g_got, sizeof g_got, &n) && n == 3u && memcmp(g_got, "new", 3) == 0);
    CHECK(t, !kit_dir_read(g_dir, ".k.tmp", g_got, sizeof g_got, &n)); /* truncated and renamed away */
    CHECK(t, kit_dir_read(g_dir, ".j.tmp", g_got, sizeof g_got, &n) && n == 22u); /* control: not its key's temp */
    CHECK_EQ_U64(t, kit_dir_count(g_dir), 2);
    posix_fs_close(&fs);
    CHECK_EQ_U64(t, kit_tmpdir_remove(t, g_dir), 2);
}

static void t_real_old_fixed_leftover_is_left_alone_and_unlisted(ctest_t *t) {
    posix_fs_t fs;
    ports_kfs_t k;
    ports_kfs_dirent_t ent[4];
    uint32_t cnt = 99u;
    bool more = true;
    size_t n = 0;
    begin(t, &fs);
    k = posix_fs_port(&fs);
    CHECK(t, kit_dir_put(g_dir, ".posix_fs.tmp", "old leftover", 12));
    CHECK_EQ_I64(t, k.ops->replace(k.ctx, NM("k"), "new", 3, 0600u), PORTS_KFS_OK);
    CHECK_EQ_I64(t, k.ops->list(k.ctx, NM(""), ent, 4, &cnt, &more), PORTS_KFS_OK);
    CHECK(t, cnt == 1u && !more && strcmp(ent[0].name, "k") == 0); /* control: the real key is listed */
    CHECK(t, kit_dir_read(g_dir, ".posix_fs.tmp", g_got, sizeof g_got, &n) && n == 12u);
    CHECK(t, memcmp(g_got, "old leftover", 12) == 0);
    CHECK_EQ_U64(t, kit_dir_count(g_dir), 2);
    posix_fs_close(&fs);
    CHECK_EQ_U64(t, kit_tmpdir_remove(t, g_dir), 2);
}

CTEST_SUITE("posix_fs_tempname_real",
    {"one_thread_two_objects_control", t_one_thread_two_objects_control},
    {"two_threads_two_objects_one_directory", t_two_threads_two_objects_one_directory},
    {"real_leftover_per_key_temp_is_truncated", t_real_leftover_per_key_temp_is_truncated},
    {"real_old_fixed_leftover_is_left_alone_and_unlisted", t_real_old_fixed_leftover_is_left_alone_and_unlisted})

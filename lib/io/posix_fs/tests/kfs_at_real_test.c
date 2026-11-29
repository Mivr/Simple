/* posix_fs: read_at and truncate on the real libc table in fresh directories under $TMPDIR (the cwd when unset).
 * Windows at, inside and past the end, cap 0, the last 4096 bytes of a file built by appends, truncate to 0, to the middle and to the same size, the larger-size ARG, NOT_FOUND, NAME, IO (a
 * subdirectory), a read and an append after a truncate, and no descriptor left open. Public header and the kfs
 * table only; bytes are checked through the port and on disk. */
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/tests/kit.h"

#define SENT 0xEEu
#define BIGN 10000u

static char g_dir[KIT_PATH_MAX];
static char g_path[KIT_PATH_MAX + 64u];
static posix_fs_t g_fs;
static unsigned char g_src[BIGN];
static unsigned char g_got[BIGN + 64u];

static core_str_t nm(const char *s) { return (core_str_t){s, strlen(s)}; }

static ports_kfs_err_t rep(const char *name, const void *p, size_t n) {
    ports_kfs_t k = posix_fs_port(&g_fs);
    return k.ops->replace(k.ctx, nm(name), p, n, 0640u);
}

static ports_kfs_err_t app(const char *name, const void *p, size_t n) {
    ports_kfs_t k = posix_fs_port(&g_fs);
    return k.ops->append_sync(k.ctx, nm(name), p, n);
}

static ports_kfs_err_t rd(const char *name, size_t *n) {
    ports_kfs_t k = posix_fs_port(&g_fs);
    return k.ops->read_all(k.ctx, nm(name), g_got, sizeof g_got, n);
}

static ports_kfs_err_t tr(const char *name, uint64_t size) {
    ports_kfs_t k = posix_fs_port(&g_fs);
    return k.ops->truncate(k.ctx, nm(name), size);
}

/* read_at into the sentinel-filled g_got; *n starts at 99. */
static ports_kfs_err_t at(const char *name, uint64_t off, size_t cap, size_t *n) {
    ports_kfs_t k = posix_fs_port(&g_fs);
    memset(g_got, SENT, sizeof g_got);
    *n = 99u;
    return k.ops->read_at(k.ctx, nm(name), off, g_got, cap, n);
}

static void begin(ctest_t *t) {
    kit_tmpdir_make(t, g_dir);
    CHECK_EQ_I64(t, posix_fs_open(&g_fs, &posix_fs_sys_libc, NULL, g_dir, 0700u), PORTS_KFS_OK);
}

static void end(ctest_t *t, size_t leftover) {
    posix_fs_close(&g_fs);
    CHECK_EQ_U64(t, kit_tmpdir_remove(t, g_dir), leftover);
}

static void pattern(void) {
    for (size_t i = 0; i < BIGN; i++) {
        g_src[i] = (unsigned char)(i * 7u + i / 251u);
    }
}

/* OK, n == want_n, the bytes equal src[off..off+want_n), and nothing after them was touched. */
static void window(ctest_t *t, const char *name, uint64_t off, size_t cap, size_t want_n) {
    size_t n = 0;
    CHECK_EQ_I64(t, at(name, off, cap, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, want_n);
    if (n == want_n && want_n > 0u) {
        CHECK_EQ_MEM(t, g_got, want_n, g_src + off, want_n);
    }
    for (size_t i = want_n; i < want_n + 8u; i++) {
        CHECK_EQ_U64(t, g_got[i], SENT);
    }
}

/* The file on disk holds exactly src[0..len). */
static void on_disk(ctest_t *t, const char *name, size_t len) {
    static unsigned char disk[BIGN + 64u];
    size_t n = 0;
    CHECK(t, kit_dir_read(g_dir, name, disk, sizeof disk, &n));
    CHECK_EQ_U64(t, n, len);
    CHECK_EQ_MEM(t, disk, len, g_src, len);
}

static void t_real_window_basics(ctest_t *t) {
    pattern();
    begin(t);
    CHECK_EQ_I64(t, rep("k", g_src, 3000), PORTS_KFS_OK);
    window(t, "k", 0, 4, 4);
    window(t, "k", 1000, 4, 4);
    window(t, "k", 0, 1, 1);
    window(t, "k", 2999, 1, 1);     /* the last byte (control for the next two) */
    window(t, "k", 2996, 100, 4);   /* cap larger than the remainder: short, OK */
    window(t, "k", 0, 3000, 3000);  /* cap == size */
    window(t, "k", 0, 3001, 3000);  /* cap == size + 1 */
    window(t, "k", 2990, 10, 10);   /* cap == remainder */
    window(t, "k", 2990, 9, 9);
    window(t, "k", 2990, 11, 10);
    window(t, "k", 3000, 4, 0);     /* at the size */
    window(t, "k", 3001, 4, 0);
    window(t, "k", 0x100000000ull, 4, 0);
    window(t, "k", UINT64_MAX, 4, 0);
    window(t, "k", UINT64_MAX, 1, 0);
    end(t, 1);
}

static void t_real_cap_zero_and_empty_file(ctest_t *t) {
    size_t n = 99u;
    ports_kfs_t k;
    pattern();
    begin(t);
    k = posix_fs_port(&g_fs);
    CHECK_EQ_I64(t, rep("k", g_src, 10), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rep("e", "", 0), PORTS_KFS_OK);
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, nm("k"), 0, NULL, 0, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 0);
    n = 99u;
    memset(g_got, SENT, sizeof g_got);
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, nm("k"), 3, g_got, 0, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, g_got[0], SENT);
    n = 99u;
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, nm("k"), 500, NULL, 0, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 0);
    n = 99u;
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, nm("nope"), 0, NULL, 0, &n), PORTS_KFS_E_NOT_FOUND); /* still checks */
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, nm("a/b"), 0, NULL, 0, &n), PORTS_KFS_E_NAME);
    window(t, "k", 0, 4, 4);   /* control: cap 4 reads */
    window(t, "e", 0, 4, 0);   /* an empty file */
    window(t, "e", 7, 4, 0);
    end(t, 2);
}

static void t_real_tail_window_of_a_file_built_by_appends(ctest_t *t) {
    pattern();
    begin(t);
    for (size_t i = 0; i < BIGN; i += 100u) {
        CHECK_EQ_I64(t, app("day", g_src + i, 100u), PORTS_KFS_OK);
    }
    window(t, "day", BIGN - 4096u, 4096, 4096);
    window(t, "day", BIGN - 4096u, 8192, 4096);
    window(t, "day", BIGN - 4095u, 4096, 4095);
    window(t, "day", BIGN - 4097u, 4096, 4096);
    window(t, "day", 0, 4096, 4096);
    window(t, "day", 4096, 4096, 4096);
    window(t, "day", 8192, 4096, BIGN - 8192u);
    window(t, "day", 0, BIGN, BIGN);         /* bigger than one block: no hidden cap */
    window(t, "day", 100, 9000, 9000);
    window(t, "day", 100, BIGN, BIGN - 100u);
    end(t, 1);
}

static void t_real_tail_window_of_a_file_over_1_mib(ctest_t *t) {
    static const size_t chunks = 110u; /* 110 * 10000 = 1,100,000 bytes, more than 1 MiB */
    const uint64_t total = (uint64_t)chunks * BIGN;
    size_t n = 0;
    pattern();
    begin(t);
    for (size_t i = 0; i < chunks; i++) {
        CHECK_EQ_I64(t, app("day", g_src, BIGN), PORTS_KFS_OK);
    }
    CHECK(t, total > 1048576u);
    for (size_t pass = 0; pass < 3u; pass++) {
        const uint64_t off = total - 4096u + (pass == 1u ? 1u : 0u) - (pass == 2u ? 1u : 0u);
        const size_t want = (size_t)(total - off);
        CHECK_EQ_I64(t, at("day", off, 4096, &n), PORTS_KFS_OK);
        CHECK_EQ_U64(t, n, want < 4096u ? want : 4096u);
        for (size_t i = 0; i < n; i++) {
            CHECK_EQ_U64(t, g_got[i], g_src[(off + i) % BIGN]);
        }
        CHECK_EQ_U64(t, g_got[n], SENT);
    }
    CHECK_EQ_I64(t, at("day", total - 4096u, 8192, &n), PORTS_KFS_OK); /* a bigger buffer: still only the tail */
    CHECK_EQ_U64(t, n, 4096);
    CHECK_EQ_MEM(t, g_got, 4096, g_src + 5904, 4096); /* (total - 4096) % BIGN == 5904 */
    CHECK_EQ_I64(t, at("day", 1000000u, 4096, &n), PORTS_KFS_OK); /* the middle, far from the start */
    CHECK_EQ_U64(t, n, 4096);
    CHECK_EQ_U64(t, g_got[0], g_src[0]);
    CHECK_EQ_U64(t, g_got[1], g_src[1]);
    end(t, 1);
}

static void t_real_read_at_errors_leave_outputs(ctest_t *t) {
    static const char *const bad[] = {"", ".", "..", ".hid", "a/b", "a\x01", "a\x7f"};
    size_t n = 99u;
    ports_kfs_t k;
    pattern();
    begin(t);
    k = posix_fs_port(&g_fs);
    CHECK_EQ_I64(t, rep("k", g_src, 10), PORTS_KFS_OK);
    CHECK_EQ_I64(t, at("nope", 0, 4, &n), PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_U64(t, g_got[0], SENT);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CHECK_EQ_I64(t, at(bad[i], 0, 4, &n), PORTS_KFS_E_NAME);
        CHECK_EQ_U64(t, n, 99u);
        CHECK_EQ_U64(t, g_got[0], SENT);
    }
    n = 99u;
    memset(g_got, SENT, sizeof g_got);
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, nm("k"), 0, g_got, 4, NULL), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, nm("k"), 0, NULL, 4, &n), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, nm("k"), 50, NULL, 4, &n), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, k.ops->read_at(NULL, nm("k"), 0, g_got, 4, &n), PORTS_KFS_E_ARG);
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_U64(t, g_got[0], SENT);
    window(t, "k", 0, 4, 4); /* control: valid arguments */
    posix_fs_close(&g_fs);
    n = 99u;
    CHECK_EQ_I64(t, at("k", 0, 4, &n), PORTS_KFS_E_IO); /* a closed object */
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_U64(t, kit_tmpdir_remove(t, g_dir), 1);
}

static void t_real_truncate_shrinks_and_keeps_the_prefix(ctest_t *t) {
    size_t n = 0;
    struct stat st;
    pattern();
    begin(t);
    CHECK_EQ_I64(t, rep("k", g_src, 3000), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rep("o", g_src, 50), PORTS_KFS_OK);
    CHECK_EQ_I64(t, tr("k", 1500), PORTS_KFS_OK);
    on_disk(t, "k", 1500);
    CHECK_EQ_I64(t, rd("k", &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 1500);
    CHECK_EQ_MEM(t, g_got, 1500, g_src, 1500);
    CHECK_EQ_I64(t, tr("k", 1500), PORTS_KFS_OK); /* the same size */
    on_disk(t, "k", 1500);
    CHECK_EQ_I64(t, tr("k", 1499), PORTS_KFS_OK); /* one byte */
    on_disk(t, "k", 1499);
    CHECK_EQ_I64(t, tr("k", 1), PORTS_KFS_OK);
    on_disk(t, "k", 1);
    CHECK_EQ_I64(t, tr("k", 0), PORTS_KFS_OK); /* to 0: empty, still there */
    on_disk(t, "k", 0);
    CHECK_EQ_I64(t, tr("k", 0), PORTS_KFS_OK);
    on_disk(t, "o", 50); /* another key is untouched */
    (void)snprintf(g_path, sizeof g_path, "%s/k", g_dir);
    CHECK_EQ_I64(t, stat(g_path, &st), 0);
    CHECK_EQ_U64(t, (unsigned)(st.st_mode & 0777u), 0640u); /* the mode is untouched */
    end(t, 2); /* nothing but the two keys: no temp file, no new name */
}

static void t_real_truncate_never_extends(ctest_t *t) {
    pattern();
    begin(t);
    CHECK_EQ_I64(t, rep("k", g_src, 100), PORTS_KFS_OK);
    CHECK_EQ_I64(t, tr("k", 101), PORTS_KFS_E_ARG);
    on_disk(t, "k", 100);
    CHECK_EQ_I64(t, tr("k", 4096), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, tr("k", 0x100000000ull), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, tr("k", UINT64_MAX), PORTS_KFS_E_ARG);
    on_disk(t, "k", 100);
    CHECK_EQ_I64(t, tr("k", 100), PORTS_KFS_OK); /* control: the size itself */
    CHECK_EQ_I64(t, tr("k", 40), PORTS_KFS_OK);
    CHECK_EQ_I64(t, tr("k", 41), PORTS_KFS_E_ARG); /* no way back up */
    CHECK_EQ_I64(t, tr("k", 100), PORTS_KFS_E_ARG);
    on_disk(t, "k", 40);
    CHECK_EQ_I64(t, tr("k", 0), PORTS_KFS_OK);
    CHECK_EQ_I64(t, tr("k", 1), PORTS_KFS_E_ARG);
    on_disk(t, "k", 0);
    end(t, 1);
}

static void t_real_truncate_not_found_name_and_io(ctest_t *t) {
    static const char *const bad[] = {"", ".", "..", ".hid", "a/b", "a\x01", "a\x7f"};
    ports_kfs_t k;
    pattern();
    begin(t);
    k = posix_fs_port(&g_fs);
    CHECK_EQ_I64(t, rep("k", g_src, 10), PORTS_KFS_OK);
    CHECK_EQ_I64(t, tr("nope", 0), PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_I64(t, tr("nope", 7), PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_U64(t, kit_dir_count(g_dir), 1); /* nothing was created */
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CHECK_EQ_I64(t, tr(bad[i], 0), PORTS_KFS_E_NAME);
    }
    CHECK_EQ_I64(t, k.ops->truncate(NULL, nm("k"), 0), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, tr("k", 5), PORTS_KFS_OK); /* control */
    on_disk(t, "k", 5);
    (void)snprintf(g_path, sizeof g_path, "%s/sub", g_dir);
    CHECK_EQ_I64(t, mkdir(g_path, 0700), 0);
    CHECK_EQ_I64(t, tr("sub", 0), PORTS_KFS_E_IO); /* a directory cannot be truncated */
    CHECK_EQ_U64(t, kit_dir_count(g_dir), 2);
    CHECK_EQ_I64(t, rmdir(g_path), 0);
    posix_fs_close(&g_fs);
    CHECK_EQ_I64(t, tr("k", 1), PORTS_KFS_E_IO); /* a closed object */
    CHECK_EQ_U64(t, kit_tmpdir_remove(t, g_dir), 1);
}

static void t_real_read_and_append_after_truncate(ctest_t *t) {
    size_t n = 0;
    pattern();
    begin(t);
    CHECK_EQ_I64(t, rep("k", g_src, 1000), PORTS_KFS_OK);
    CHECK_EQ_I64(t, tr("k", 600), PORTS_KFS_OK);
    window(t, "k", 590, 100, 10);   /* the cut shows */
    window(t, "k", 600, 100, 0);
    window(t, "k", 700, 100, 0);    /* old bytes do not come back */
    CHECK_EQ_I64(t, app("k", "XY", 2), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rd("k", &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 602);
    CHECK_EQ_MEM(t, g_got, 600, g_src, 600);
    CHECK_EQ_MEM(t, g_got + 600, 2, "XY", 2);
    CHECK_EQ_I64(t, at("k", 598, 8, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_MEM(t, g_got + 2, 2, "XY", 2);
    CHECK_EQ_I64(t, tr("k", 0), PORTS_KFS_OK);
    CHECK_EQ_I64(t, app("k", "Z", 1), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rd("k", &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_got[0], 'Z');
    CHECK_EQ_I64(t, tr("k", 1), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rep("k", g_src, 20), PORTS_KFS_OK);  /* replace after truncate */
    on_disk(t, "k", 20);
    CHECK_EQ_I64(t, tr("k", 7), PORTS_KFS_OK);
    on_disk(t, "k", 7);
    end(t, 1);
}

static void t_real_no_descriptor_is_left_open(ctest_t *t) {
    size_t before, n = 0;
    pattern();
    begin(t);
    CHECK_EQ_I64(t, rep("k", g_src, 100), PORTS_KFS_OK);
    before = kit_fd_count();
    for (unsigned i = 0; i < 20u; i++) {
        CHECK_EQ_I64(t, rep("k", g_src, 100), PORTS_KFS_OK);
        CHECK_EQ_I64(t, at("k", i, 8, &n), PORTS_KFS_OK);
        CHECK_EQ_I64(t, at("nope", 0, 8, &n), PORTS_KFS_E_NOT_FOUND);
        CHECK_EQ_I64(t, at("k", 500, 8, &n), PORTS_KFS_OK);
        CHECK_EQ_I64(t, tr("k", 90u), PORTS_KFS_OK);
        CHECK_EQ_I64(t, tr("k", 100u), PORTS_KFS_E_ARG);
        CHECK_EQ_I64(t, tr("nope", 0), PORTS_KFS_E_NOT_FOUND);
    }
    CHECK_EQ_U64(t, kit_fd_count(), before);
    end(t, 1);
}

CTEST_SUITE("posix_fs_at_real",
    {"real_window_basics", t_real_window_basics},
    {"real_cap_zero_and_empty_file", t_real_cap_zero_and_empty_file},
    {"real_tail_window_of_a_file_built_by_appends", t_real_tail_window_of_a_file_built_by_appends},
    {"real_tail_window_of_a_file_over_1_mib", t_real_tail_window_of_a_file_over_1_mib},
    {"real_read_at_errors_leave_outputs", t_real_read_at_errors_leave_outputs},
    {"real_truncate_shrinks_and_keeps_the_prefix", t_real_truncate_shrinks_and_keeps_the_prefix},
    {"real_truncate_never_extends", t_real_truncate_never_extends},
    {"real_truncate_not_found_name_and_io", t_real_truncate_not_found_name_and_io},
    {"real_read_and_append_after_truncate", t_real_read_and_append_after_truncate},
    {"real_no_descriptor_is_left_open", t_real_no_descriptor_is_left_open})

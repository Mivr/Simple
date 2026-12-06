/* posix_fs: argument checks (E_ARG), name validation (E_NAME), the order of checks, and the closed object. Every
 * rejected call makes NO seam call and leaves its out-parameters untouched. Public header and the kfs table only. */
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/tests/kit.h"

static kit_rig_t g_rig;
static unsigned char g_buf[80];
static size_t g_n;

static void reset_out(void) {
    memset(g_buf, 0xEE, sizeof g_buf);
    g_n = 99u;
}

/* Operation 0..3 take a name (read_all, replace, append_sync, remove); 4 is free_bytes. Arguments are valid. */
static ports_kfs_err_t call_named(ports_kfs_t p, int which, core_str_t name) {
    switch (which) {
    case 0: return p.ops->read_all(p.ctx, name, g_buf, 16, &g_n);
    case 1: return p.ops->replace(p.ctx, name, "x", 1, 0600u);
    case 2: return p.ops->append_sync(p.ctx, name, "x", 1);
    default: return p.ops->remove(p.ctx, name);
    }
}

static void check_untouched(ctest_t *t) {
    CHECK_EQ_U64(t, g_n, 99u);
    CHECK_EQ_U64(t, g_buf[0], 0xEEu);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "");
    CHECK_EQ_U64(t, kf_dent_count(&g_rig.kf), 0);
}

static void t_open_arguments(ctest_t *t) {
    static kf_t kf;
    static posix_fs_t fs;
    kf_init(&kf);
    CHECK_EQ_I64(t, posix_fs_open(NULL, kf_sys(), &kf, "/fake", 0700u), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, posix_fs_open(&fs, NULL, &kf, "/fake", 0700u), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, posix_fs_open(&fs, kf_sys(), &kf, NULL, 0700u), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, posix_fs_open(&fs, kf_sys(), &kf, "", 0700u), PORTS_KFS_E_ARG);
    CHECK_EQ_STR(t, kf_log(&kf), "");
    CHECK_EQ_I64(t, posix_fs_open(&fs, kf_sys(), &kf, "/fake", 0700u), PORTS_KFS_OK); /* the control */
    posix_fs_close(&fs);
}

static void t_open_rejects_a_table_with_a_null_entry(ctest_t *t) {
    static kf_t kf;
    static posix_fs_t fs;
    _Static_assert(sizeof(posix_fs_sys_t) % sizeof(void *) == 0, "a table of pointers");
    size_t entries = sizeof(posix_fs_sys_t) / sizeof(void *);
    kf_init(&kf);
    CHECK_EQ_I64(t, posix_fs_open(&fs, kf_sys(), &kf, "/fake", 0700u), PORTS_KFS_OK);
    posix_fs_close(&fs);
    CHECK_EQ_U64(t, entries, 18);
    for (size_t i = 0; i < entries; i++) {
        posix_fs_sys_t bad = *kf_sys();
        unsigned char raw[sizeof bad];
        memcpy(raw, &bad, sizeof raw);
        memset(raw + i * sizeof(void *), 0, sizeof(void *));
        memcpy(&bad, raw, sizeof raw);
        kf_init(&kf);
        CHECK_EQ_I64(t, posix_fs_open(&fs, &bad, &kf, "/fake", 0700u), PORTS_KFS_E_ARG);
        CHECK_EQ_STR(t, kf_log(&kf), "");
    }
}

static void t_port_of_null_fs_answers_arg(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    ports_kfs_t p = posix_fs_port(NULL);
    ports_kfs_dirent_t ent[1];
    uint32_t cnt = 99u;
    bool more = true;
    uint64_t fr = 99u;
    CHECK(t, p.ops != NULL);
    CHECK(t, p.ctx == NULL);
    reset_out();
    for (int w = 0; w < 4; w++) {
        CHECK_EQ_I64(t, call_named(p, w, NM("k")), PORTS_KFS_E_ARG);
    }
    CHECK_EQ_I64(t, p.ops->list(p.ctx, NM(""), ent, 1, &cnt, &more), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->free_bytes(p.ctx, &fr), PORTS_KFS_E_ARG);
    CHECK(t, g_n == 99u && cnt == 99u && more && fr == 99u);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "");
}

static void t_null_ctx_beats_a_bad_name(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    ports_kfs_t p = {g_rig.port.ops, NULL};
    reset_out();
    for (int w = 0; w < 4; w++) {
        CHECK_EQ_I64(t, call_named(p, w, NM(".bad")), PORTS_KFS_E_ARG);
    }
    check_untouched(t);
}

static void t_null_pointer_arguments(ctest_t *t) {
    ports_kfs_t p;
    ports_kfs_dirent_t ent[2];
    uint32_t cnt = 99u;
    bool more = true;
    uint64_t fr = 99u;
    kit_rig_open(t, &g_rig);
    p = g_rig.port;
    reset_out();
    CHECK_EQ_I64(t, p.ops->read_all(p.ctx, NM("k"), g_buf, 8, NULL), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->read_all(p.ctx, NM("k"), NULL, 8, &g_n), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->replace(p.ctx, NM("k"), NULL, 1, 0600u), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->append_sync(p.ctx, NM("k"), NULL, 1), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->list(p.ctx, NM(""), NULL, 2, &cnt, &more), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->list(p.ctx, NM(""), ent, 2, NULL, &more), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->list(p.ctx, NM(""), ent, 2, &cnt, NULL), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->list(p.ctx, NM(""), ent, 0, &cnt, &more), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->list(p.ctx, (core_str_t){NULL, 3}, ent, 2, &cnt, &more), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->free_bytes(p.ctx, NULL), PORTS_KFS_E_ARG);
    CHECK(t, cnt == 99u && more && fr == 99u);
    check_untouched(t);
}

static void t_cap_one_without_a_buffer_and_after_one_without_bytes(ctest_t *t) {
    ports_kfs_dirent_t ent[1];
    uint32_t cnt = 99u;
    bool more = true;
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "x", 1));
    kf_log_reset(&g_rig.kf);
    reset_out();
    CHECK_EQ_I64(t, g_rig.port.ops->read_all(g_rig.port.ctx, NM("k"), NULL, 1, &g_n), PORTS_KFS_E_ARG);
    CHECK_EQ_U64(t, g_n, 99u);
    CHECK_EQ_I64(t, g_rig.port.ops->list(g_rig.port.ctx, (core_str_t){NULL, 1}, ent, 1, &cnt, &more), PORTS_KFS_E_ARG);
    CHECK(t, cnt == 99u && more);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "");
}

static void t_null_pointers_with_zero_length_are_fine(ctest_t *t) {
    ports_kfs_t p;
    ports_kfs_dirent_t ent[2];
    uint32_t cnt = 99u;
    bool more = true;
    kit_rig_open(t, &g_rig);
    p = g_rig.port;
    CHECK_EQ_I64(t, p.ops->replace(p.ctx, NM("k"), NULL, 0, 0600u), PORTS_KFS_OK);
    CHECK_EQ_I64(t, p.ops->append_sync(p.ctx, NM("j"), NULL, 0), PORTS_KFS_OK);
    CHECK_EQ_I64(t, p.ops->read_all(p.ctx, NM("k"), NULL, 0, &g_n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_n, 0);
    CHECK_EQ_I64(t, p.ops->list(p.ctx, (core_str_t){NULL, 0}, ent, 2, &cnt, &more), PORTS_KFS_OK);
    CHECK_EQ_U64(t, cnt, 2);
}

static void t_null_pointer_arguments_beat_a_bad_name(ctest_t *t) {
    ports_kfs_t p;
    kit_rig_open(t, &g_rig);
    p = g_rig.port;
    reset_out();
    CHECK_EQ_I64(t, p.ops->read_all(p.ctx, NM(".bad"), g_buf, 8, NULL), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->replace(p.ctx, NM(".bad"), NULL, 1, 0600u), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->append_sync(p.ctx, NM("a/b"), NULL, 1), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->replace(p.ctx, NM(".bad"), "x", (size_t)POSIX_FS_MAX_SIZE + 1u, 0600u), PORTS_KFS_E_ARG);
    check_untouched(t);
}

static void t_oversize_is_arg(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    ports_kfs_t p = g_rig.port;
    CHECK_EQ_I64(t, p.ops->replace(p.ctx, NM("k"), "x", (size_t)POSIX_FS_MAX_SIZE + 1u, 0600u), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->append_sync(p.ctx, NM("k"), "x", (size_t)POSIX_FS_MAX_SIZE + 1u), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, p.ops->append_sync(p.ctx, NM("k"), "x", SIZE_MAX), PORTS_KFS_E_ARG);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "");
    CHECK_EQ_U64(t, kf_dent_count(&g_rig.kf), 0);
}

typedef struct bad_t {
    const char *p;
    size_t len;
} bad_t;

static const bad_t k_bad[] = {
    {"", 0},  {".", 1},  {"..", 2}, {".x", 2},   {".posix_fs.tmp", 13}, {"a/b", 3}, {"/", 1},   {"a/", 2},
    {"a\0b", 3}, {"..a", 3}, {"a\x01", 2}, {"\x1f", 1}, {"\x7f", 1}, {"a\tb", 3},  {"a\nb", 3}, {"a\x7f" "b", 3},
    {"0123456789012345678901234567890123456789012345678901234567890123x", 65},
};

static void t_invalid_names_are_e_name_everywhere(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    reset_out();
    for (size_t i = 0; i < sizeof k_bad / sizeof k_bad[0]; i++) {
        core_str_t s = {k_bad[i].p, k_bad[i].len};
        for (int w = 0; w < 4; w++) {
            CHECK_EQ_I64(t, call_named(g_rig.port, w, s), PORTS_KFS_E_NAME);
        }
        CHECK_EQ_I64(t, call_named(g_rig.port, 1, (core_str_t){NULL, 2}), PORTS_KFS_E_NAME);
    }
    check_untouched(t);
}

static const bad_t k_good[] = {
    {"a", 1}, {"A", 1}, {"a.b", 3}, {"a.", 2}, {"a..", 3}, {"a b", 3}, {" ", 1}, {"~", 1}, {"-x", 2}, {"\x80\xff", 2},
    {"0123456789012345678901234567890123456789012345678901234567890123", 64},
};

static void t_valid_names_are_accepted_and_case_sensitive(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    for (size_t i = 0; i < sizeof k_good / sizeof k_good[0]; i++) {
        core_str_t s = {k_good[i].p, k_good[i].len};
        char z[PORTS_KFS_NAME_MAX + 1u];
        memcpy(z, s.ptr, s.len);
        z[s.len] = '\0';
        CHECK_EQ_I64(t, call_named(g_rig.port, 1, s), PORTS_KFS_OK);
        CHECK(t, kf_is(&g_rig.kf, z, "x", 1));
        CHECK_EQ_I64(t, call_named(g_rig.port, 3, s), PORTS_KFS_OK);
    }
    CHECK_EQ_I64(t, g_rig.port.ops->replace(g_rig.port.ctx, NM("Ab"), "1", 1, 0600u), PORTS_KFS_OK);
    CHECK_EQ_I64(t, g_rig.port.ops->replace(g_rig.port.ctx, NM("ab"), "22", 2, 0600u), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "Ab", "1", 1) && kf_is(&g_rig.kf, "ab", "22", 2));
}

static void t_closed_object_is_e_io_without_seam_calls(ctest_t *t) {
    ports_kfs_dirent_t ent[1];
    uint32_t cnt = 99u;
    bool more = true;
    uint64_t fr = 99u;
    kit_rig_open(t, &g_rig);
    ports_kfs_t p = g_rig.port;
    posix_fs_close(&g_rig.fs);
    kf_log_reset(&g_rig.kf);
    reset_out();
    for (int w = 0; w < 4; w++) {
        CHECK_EQ_I64(t, call_named(p, w, NM("k")), PORTS_KFS_E_IO);
    }
    CHECK_EQ_I64(t, p.ops->list(p.ctx, NM(""), ent, 1, &cnt, &more), PORTS_KFS_E_IO);
    CHECK_EQ_I64(t, p.ops->free_bytes(p.ctx, &fr), PORTS_KFS_E_IO);
    CHECK(t, cnt == 99u && more && fr == 99u);
    check_untouched(t);
    CHECK_EQ_I64(t, call_named(p, 1, NM(".bad")), PORTS_KFS_E_NAME); /* a bad name is reported first */
    CHECK_EQ_I64(t, p.ops->free_bytes(p.ctx, NULL), PORTS_KFS_E_ARG);  /* so is a NULL argument */
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "");
}

static void t_failed_open_leaves_a_closed_object(ctest_t *t) {
    static kf_t kf;
    static posix_fs_t fs;
    kf_init(&kf);
    CHECK_EQ_I64(t, posix_fs_open(&fs, kf_sys(), &kf, "/x/y", 0700u), PORTS_KFS_E_IO);
    kf_log_reset(&kf);
    CHECK_EQ_I64(t, posix_fs_port(&fs).ops->replace(&fs, NM("k"), "x", 1, 0600u), PORTS_KFS_E_IO);
    CHECK_EQ_I64(t, posix_fs_open(&fs, kf_sys(), &kf, "/fake", 0700u), PORTS_KFS_OK); /* usable again */
    CHECK_EQ_I64(t, posix_fs_port(&fs).ops->replace(&fs, NM("k"), "x", 1, 0600u), PORTS_KFS_OK);
    posix_fs_close(&fs);
}

CTEST_SUITE("posix_fs_args",
    {"open_arguments", t_open_arguments},
    {"open_rejects_a_table_with_a_null_entry", t_open_rejects_a_table_with_a_null_entry},
    {"port_of_null_fs_answers_arg", t_port_of_null_fs_answers_arg},
    {"null_ctx_beats_a_bad_name", t_null_ctx_beats_a_bad_name},
    {"null_pointer_arguments", t_null_pointer_arguments},
    {"cap_one_without_a_buffer_and_after_one_without_bytes", t_cap_one_without_a_buffer_and_after_one_without_bytes},
    {"null_pointers_with_zero_length_are_fine", t_null_pointers_with_zero_length_are_fine},
    {"null_pointer_arguments_beat_a_bad_name", t_null_pointer_arguments_beat_a_bad_name},
    {"oversize_is_arg", t_oversize_is_arg},
    {"invalid_names_are_e_name_everywhere", t_invalid_names_are_e_name_everywhere},
    {"valid_names_are_accepted_and_case_sensitive", t_valid_names_are_accepted_and_case_sensitive},
    {"closed_object_is_e_io_without_seam_calls", t_closed_object_is_e_io_without_seam_calls},
    {"failed_open_leaves_a_closed_object", t_failed_open_leaves_a_closed_object})

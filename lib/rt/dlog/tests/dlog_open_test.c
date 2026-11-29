#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/dlog/dlog.h"
#include "lib/sim/simfs/simfs.h"
#include "ctest/ctest.h"

enum { STORE_BYTES = 1 << 17, FILES = 4, DATA_CAP = 32768, IO_RECORDS = 4, FILE_MAX = 4096 };

static _Alignas(16) unsigned char g_store[STORE_BYTES];
static simfs_t g_sim;
static ports_kfs_t g_fs;
static unsigned char g_io[DLOG_REC_BYTES * IO_RECORDS];
static unsigned char g_file[FILE_MAX];
static unsigned char g_again[FILE_MAX];
static const char LOG_NAME[] = "events.log";

static bool rig(void) {
    size_t need = simfs_storage_bytes(FILES, DATA_CAP);
    bool ok = need != 0 && need <= sizeof g_store && simfs_init(&g_sim, g_store, need, FILES, DATA_CAP);
    g_fs = simfs_port(&g_sim);
    return ok;
}

static core_str_t log_name(void) {
    return core_str_from_cstr(LOG_NAME);
}

static dlog_rc_t open_log(dlog_t *l, uint64_t first_seq, uint64_t *n, uint64_t *torn) {
    return dlog_open(l, g_fs, log_name(), first_seq, g_io, sizeof g_io, NULL, NULL, n, torn);
}

static size_t read_file(unsigned char *buf) {
    size_t n = 0;
    ports_kfs_err_t e = g_fs.ops->read_all(g_fs.ctx, log_name(), buf, FILE_MAX, &n);
    return e == PORTS_KFS_OK ? n : SIZE_MAX;
}

static bool write_file(const unsigned char *buf, size_t n) {
    return g_fs.ops->replace(g_fs.ctx, log_name(), buf, n, 0600) == PORTS_KFS_OK;
}

static uint32_t crc32c(const unsigned char *p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= (uint32_t)p[i];
        for (unsigned k = 0; k < 8u; k++) {
            c = (c >> 1) ^ (0x82F63B78u & (0u - (c & 1u)));
        }
    }
    return c ^ 0xFFFFFFFFu;
}

static void put_le(unsigned char *p, uint64_t v, unsigned bytes) {
    for (unsigned i = 0; i < bytes; i++) {
        p[i] = (unsigned char)(v >> (8u * i));
    }
}

static void expected_header(unsigned char *h, uint64_t first_seq) {
    memset(h, 0, DLOG_HDR_BYTES);
    memcpy(h, "DLOG1", 5);
    put_le(h + 8, 1, 4);
    put_le(h + 12, DLOG_REC_BYTES, 4);
    put_le(h + 16, first_seq, 8);
    put_le(h + 28, crc32c(h, 28), 4);
}

static bool is_closed(const dlog_t *l) {
    return dlog_next_seq(l) == 0 && dlog_bytes(l) == 0;
}

static void t_checksum_is_crc32c_castagnoli(ctest_t *t) {
    CHECK_EQ_U64(t, crc32c((const unsigned char *)"123456789", 9), 0xE3069283u);
}

static void t_magic_spells_dlog1_in_file_order(ctest_t *t) {
    unsigned char b[8];
    put_le(b, DLOG_MAGIC, 8);
    CHECK_EQ_MEM(t, b, 8, "DLOG1\0\0\0", 8);
}

static void t_new_log_is_exactly_the_documented_header(ctest_t *t) {
    dlog_t l;
    uint64_t n = 9, torn = 9;
    unsigned char h[DLOG_HDR_BYTES];
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_log(&l, 1, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, torn, 0);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 1);
    CHECK_EQ_U64(t, dlog_bytes(&l), DLOG_HDR_BYTES);
    expected_header(h, 1);
    CHECK_EQ_MEM(t, g_file, read_file(g_file), h, sizeof h);
    uint16_t mode = 0;
    CHECK(t, simfs_mode(&g_sim, log_name(), &mode));
    CHECK_EQ_U64(t, mode, 0600);
}

static void t_reopen_of_empty_log_changes_nothing(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_log(&l, 1, &n, &torn), DLOG_OK);
    size_t len = read_file(g_file);
    uint64_t steps = simfs_steps(&g_sim);
    CHECK_EQ_I64(t, open_log(&l, 1, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, simfs_steps(&g_sim), steps);
    CHECK_EQ_MEM(t, g_again, read_file(g_again), g_file, len);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, torn, 0);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 1);
}

static void t_first_seq_of_new_log_is_stored_and_wins_on_reopen(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    unsigned char h[DLOG_HDR_BYTES];
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_log(&l, 1000, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 1000);
    expected_header(h, 1000);
    CHECK_EQ_MEM(t, g_file, read_file(g_file), h, sizeof h);
    CHECK_EQ_I64(t, open_log(&l, 7, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 1000);
}

static void t_largest_first_seq_is_one_below_max(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_log(&l, UINT64_MAX, &n, &torn), DLOG_ARG);
    CHECK_EQ_I64(t, open_log(&l, 0, &n, &torn), DLOG_ARG);
    CHECK_EQ_U64(t, read_file(g_file), SIZE_MAX);
    CHECK_EQ_I64(t, open_log(&l, UINT64_MAX - 1, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, dlog_next_seq(&l), UINT64_MAX - 1);
}

static void t_every_damaged_header_byte_is_corrupt_and_untouched(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_log(&l, 5, &n, &torn), DLOG_OK);
    size_t len = read_file(g_file);
    for (size_t i = 0; i < DLOG_HDR_BYTES; i++) {
        memcpy(g_again, g_file, len);
        g_again[i] ^= 0x10u;
        CHECK(t, write_file(g_again, len));
        CHECK_EQ_I64(t, open_log(&l, 5, &n, &torn), DLOG_CORRUPT);
        CHECK(t, is_closed(&l));
        CHECK_EQ_U64(t, read_file(g_again), len);
        CHECK_EQ_U64(t, g_again[i], (unsigned char)(g_file[i] ^ 0x10u));
    }
}

static void t_header_with_valid_crc_but_bad_fields_is_corrupt(ctest_t *t) {
    static const uint64_t bad_first_seq[] = {0, UINT64_MAX};
    dlog_t l;
    uint64_t n = 0, torn = 0;
    unsigned char h[DLOG_HDR_BYTES];
    CHECK(t, rig());
    for (size_t i = 0; i < 2; i++) {
        expected_header(h, bad_first_seq[i]);
        CHECK(t, write_file(h, sizeof h));
        CHECK_EQ_I64(t, open_log(&l, 1, &n, &torn), DLOG_CORRUPT);
    }
    expected_header(h, 1);
    put_le(h + 24, 1, 4);
    put_le(h + 28, crc32c(h, 28), 4);
    CHECK(t, write_file(h, sizeof h));
    CHECK_EQ_I64(t, open_log(&l, 1, &n, &torn), DLOG_CORRUPT);
}

static void t_file_shorter_than_header_is_corrupt_and_untouched(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    unsigned char h[DLOG_HDR_BYTES];
    CHECK(t, rig());
    expected_header(h, 1);
    for (size_t len = 0; len < DLOG_HDR_BYTES; len++) {
        CHECK(t, write_file(h, len));
        CHECK_EQ_I64(t, open_log(&l, 1, &n, &torn), DLOG_CORRUPT);
        CHECK_EQ_U64(t, read_file(g_file), len);
    }
}

static void t_invalid_arguments_are_arg_and_leave_log_closed(ctest_t *t) {
    dlog_t l;
    uint64_t n = 3, torn = 3;
    CHECK(t, rig());
    CHECK_EQ_I64(t, dlog_open(NULL, g_fs, log_name(), 1, g_io, sizeof g_io, NULL, NULL, &n, &torn), DLOG_ARG);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, torn, 0);
    CHECK_EQ_I64(t, dlog_open(&l, g_fs, log_name(), 1, NULL, sizeof g_io, NULL, NULL, &n, &torn), DLOG_ARG);
    CHECK_EQ_I64(t, dlog_open(&l, g_fs, log_name(), 1, g_io, DLOG_REC_BYTES - 1, NULL, NULL, &n, &torn), DLOG_ARG);
    CHECK_EQ_I64(t, dlog_open(&l, g_fs, log_name(), 1, g_io, sizeof g_io, NULL, NULL, NULL, &torn), DLOG_ARG);
    CHECK_EQ_I64(t, dlog_open(&l, g_fs, log_name(), 1, g_io, sizeof g_io, NULL, NULL, &n, NULL), DLOG_ARG);
    ports_kfs_t no_ops = {NULL, g_fs.ctx};
    CHECK_EQ_I64(t, dlog_open(&l, no_ops, log_name(), 1, g_io, sizeof g_io, NULL, NULL, &n, &torn), DLOG_ARG);
    CHECK(t, is_closed(&l));
    CHECK_EQ_U64(t, read_file(g_file), SIZE_MAX);
    CHECK_EQ_U64(t, simfs_steps(&g_sim), 0);
}

static void t_io_of_exactly_one_record_is_enough(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK_EQ_I64(t, dlog_open(&l, g_fs, log_name(), 1, g_io, DLOG_REC_BYTES, NULL, NULL, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, dlog_bytes(&l), DLOG_HDR_BYTES);
}

static void t_invalid_name_is_arg(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK_EQ_I64(t, dlog_open(&l, g_fs, core_str_from_cstr("a/b"), 1, g_io, sizeof g_io, NULL, NULL, &n, &torn),
                 DLOG_ARG);
    CHECK_EQ_I64(t, dlog_open(&l, g_fs, core_str_from_cstr(""), 1, g_io, sizeof g_io, NULL, NULL, &n, &torn),
                 DLOG_ARG);
    CHECK(t, is_closed(&l));
}

static void t_null_or_closed_log_reports_zero(ctest_t *t) {
    dlog_t l = {0};
    CHECK_EQ_U64(t, dlog_next_seq(NULL), 0);
    CHECK_EQ_U64(t, dlog_bytes(NULL), 0);
    CHECK(t, is_closed(&l));
}

static void t_failed_open_closes_a_previously_open_log(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_log(&l, 1, &n, &torn), DLOG_OK);
    CHECK_EQ_I64(t, dlog_open(&l, g_fs, log_name(), 1, g_io, 1, NULL, NULL, &n, &torn), DLOG_ARG);
    CHECK(t, is_closed(&l));
    ev_t e = {0};
    e.h.seq = 1;
    CHECK_EQ_I64(t, dlog_append(&l, &e), DLOG_ARG);
}

CTEST_SUITE("dlog_open",
    {"checksum_is_crc32c_castagnoli", t_checksum_is_crc32c_castagnoli},
    {"magic_spells_dlog1_in_file_order", t_magic_spells_dlog1_in_file_order},
    {"new_log_is_exactly_the_documented_header", t_new_log_is_exactly_the_documented_header},
    {"reopen_of_empty_log_changes_nothing", t_reopen_of_empty_log_changes_nothing},
    {"first_seq_of_new_log_is_stored_and_wins_on_reopen", t_first_seq_of_new_log_is_stored_and_wins_on_reopen},
    {"largest_first_seq_is_one_below_max", t_largest_first_seq_is_one_below_max},
    {"every_damaged_header_byte_is_corrupt_and_untouched", t_every_damaged_header_byte_is_corrupt_and_untouched},
    {"header_with_valid_crc_but_bad_fields_is_corrupt", t_header_with_valid_crc_but_bad_fields_is_corrupt},
    {"file_shorter_than_header_is_corrupt_and_untouched", t_file_shorter_than_header_is_corrupt_and_untouched},
    {"invalid_arguments_are_arg_and_leave_log_closed", t_invalid_arguments_are_arg_and_leave_log_closed},
    {"io_of_exactly_one_record_is_enough", t_io_of_exactly_one_record_is_enough},
    {"invalid_name_is_arg", t_invalid_name_is_arg},
    {"null_or_closed_log_reports_zero", t_null_or_closed_log_reports_zero},
    {"failed_open_closes_a_previously_open_log", t_failed_open_closes_a_previously_open_log})

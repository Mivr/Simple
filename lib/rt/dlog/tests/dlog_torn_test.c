#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/dlog/dlog.h"
#include "lib/sim/simfs/simfs.h"
#include "ctest/ctest.h"

enum { STORE_BYTES = 1 << 16, FILES = 4, DATA_CAP = 16384, MAX_EVENTS = 64, IO_RECORDS = 3, BEFORE = 5 };

static _Alignas(16) unsigned char g_store[STORE_BYTES];
static simfs_t g_sim;
static ports_kfs_t g_fs;
static unsigned char g_io[DLOG_REC_BYTES * IO_RECORDS];
static ev_t g_sent[MAX_EVENTS];
static ev_t g_seen[MAX_EVENTS];
static uint64_t g_nseen;
static unsigned char g_file[DATA_CAP];
static unsigned char g_after[DATA_CAP];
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

static ev_t make_event(uint64_t seq) {
    ev_t e;
    unsigned char *b = (unsigned char *)&e;
    for (size_t i = 0; i < sizeof e; i++) {
        b[i] = (unsigned char)(seq * 37u + i * 11u);
    }
    e.h.seq = seq;
    return e;
}

static bool collect(void *ctx, const ev_t *e) {
    (void)ctx;
    if (g_nseen >= MAX_EVENTS) {
        return false;
    }
    g_seen[g_nseen++] = *e;
    return true;
}

static dlog_rc_t reopen(dlog_t *l, uint64_t *n, uint64_t *torn) {
    g_nseen = 0;
    return dlog_open(l, g_fs, log_name(), 1, g_io, sizeof g_io, collect, NULL, n, torn);
}

static bool log_with(dlog_t *l, size_t count) {
    uint64_t n = 0, torn = 0;
    bool ok = rig() && reopen(l, &n, &torn) == DLOG_OK;
    for (size_t i = 0; ok && i < count; i++) {
        g_sent[i] = make_event(1 + i);
        ok = dlog_append(l, &g_sent[i]) == DLOG_OK;
    }
    return ok;
}

static size_t read_into(unsigned char *buf) {
    size_t n = 0;
    ports_kfs_err_t e = g_fs.ops->read_all(g_fs.ctx, log_name(), buf, DATA_CAP, &n);
    return e == PORTS_KFS_OK ? n : SIZE_MAX;
}

static bool write_file(const unsigned char *buf, size_t n) {
    return g_fs.ops->replace(g_fs.ctx, log_name(), buf, n, 0600) == PORTS_KFS_OK;
}

static bool arm(simfs_fault_kind_t kind, uint64_t arg) {
    simfs_fault_t f = {kind, arg};
    return simfs_fault(&g_sim, &f);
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

static void put_le32(unsigned char *p, uint32_t v) {
    for (unsigned i = 0; i < 4u; i++) {
        p[i] = (unsigned char)(v >> (8u * i));
    }
}

static size_t framed_record(unsigned char *at, uint64_t seq) {
    ev_t e = make_event(seq);
    memcpy(at, &e, sizeof e);
    put_le32(at + 96, crc32c(at, 96));
    put_le32(at + 100, (uint32_t)seq);
    return DLOG_REC_BYTES;
}

static size_t record_at(size_t i) {
    return DLOG_HDR_BYTES + i * DLOG_REC_BYTES;
}

static void expect_events(ctest_t *t, uint64_t n, size_t count) {
    CHECK_EQ_U64(t, n, count);
    CHECK_EQ_MEM(t, g_seen, g_nseen * sizeof(ev_t), g_sent, count * sizeof(ev_t));
}

static void tear_last_append(ctest_t *t, dlog_t *l, size_t cut) {
    g_sent[BEFORE] = make_event(BEFORE + 1);
    CHECK(t, arm(SIMFS_FAULT_TORN_APPEND, cut));
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(t, dlog_append(l, &g_sent[BEFORE]), DLOG_IO);
    CHECK_EQ_U64(t, dlog_next_seq(l), 0);
    CHECK_EQ_U64(t, read_into(g_file), record_at(BEFORE) + cut);
}

static void reopen_after_cut(ctest_t *t, size_t cut) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, log_with(&l, BEFORE));
    tear_last_append(t, &l, cut);
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_OK);
    expect_events(t, n, BEFORE);
    CHECK_EQ_U64(t, torn, cut);
    CHECK_EQ_U64(t, dlog_bytes(&l), record_at(BEFORE));
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_OK);
    expect_events(t, n, BEFORE);
    CHECK_EQ_U64(t, torn, 0);
    CHECK_EQ_U64(t, read_into(g_file), record_at(BEFORE));
}

static void t_every_cut_of_last_record_reopens_to_earlier_events(ctest_t *t) {
    for (size_t cut = 0; cut < DLOG_REC_BYTES; cut++) {
        reopen_after_cut(t, cut);
    }
}

static void t_append_after_recovery_continues_the_seq(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, log_with(&l, BEFORE));
    tear_last_append(t, &l, 61);
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, dlog_next_seq(&l), BEFORE + 1);
    CHECK_EQ_I64(t, dlog_append(&l, &g_sent[BEFORE]), DLOG_OK);
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_OK);
    expect_events(t, n, BEFORE + 1);
    CHECK_EQ_U64(t, torn, 0);
}

static void flip_last_and_reopen(ctest_t *t, size_t count, size_t byte) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, log_with(&l, count));
    size_t len = read_into(g_file);
    g_file[record_at(count - 1) + byte] ^= 0x04u;
    CHECK(t, write_file(g_file, len));
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_OK);
    expect_events(t, n, count - 1);
    CHECK_EQ_U64(t, torn, DLOG_REC_BYTES);
    CHECK_EQ_U64(t, read_into(g_after), len - DLOG_REC_BYTES);
}

static void t_flipped_bit_in_last_record_is_cut_as_torn(ctest_t *t) {
    static const size_t bytes[] = {0, 8, 23, 60, 95, 96, 99, 100, 103};
    for (size_t i = 0; i < sizeof bytes / sizeof bytes[0]; i++) {
        flip_last_and_reopen(t, 4, bytes[i]);
        flip_last_and_reopen(t, 2 * IO_RECORDS, bytes[i]);
        flip_last_and_reopen(t, 1, bytes[i]);
    }
}

static void flip_middle_and_expect_corrupt(ctest_t *t, size_t count, size_t victim) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, log_with(&l, count));
    size_t len = read_into(g_file);
    g_file[record_at(victim) + 40] ^= 0x80u;
    CHECK(t, write_file(g_file, len));
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_CORRUPT);
    CHECK_EQ_U64(t, torn, 0);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 0);
    CHECK_EQ_MEM(t, g_after, read_into(g_after), g_file, len);
}

static void t_flipped_bit_in_middle_record_is_corrupt_and_untouched(ctest_t *t) {
    flip_middle_and_expect_corrupt(t, 5, 0);
    flip_middle_and_expect_corrupt(t, 5, 3);
    flip_middle_and_expect_corrupt(t, 2 * IO_RECORDS, IO_RECORDS - 1);
    flip_middle_and_expect_corrupt(t, 2 * IO_RECORDS, IO_RECORDS);
}

static void expect_corrupt_with_tail(ctest_t *t, size_t len) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, write_file(g_file, len));
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_CORRUPT);
    CHECK_EQ_U64(t, torn, 0);
    CHECK_EQ_MEM(t, g_after, read_into(g_after), g_file, len);
}

static void t_bad_record_followed_by_partial_bytes_is_corrupt(ctest_t *t) {
    dlog_t l;
    CHECK(t, log_with(&l, 3));
    size_t len = read_into(g_file);
    g_file[record_at(2) + 5] ^= 0x01u;
    memset(g_file + len, 0xAB, 30);
    expect_corrupt_with_tail(t, len + 30);
}

static void t_valid_record_with_seq_gap_is_corrupt_even_last(ctest_t *t) {
    dlog_t l;
    CHECK(t, log_with(&l, 3));
    size_t len = read_into(g_file);
    expect_corrupt_with_tail(t, len + framed_record(g_file + len, 5));
    expect_corrupt_with_tail(t, len + framed_record(g_file + len, 3));
    expect_corrupt_with_tail(t, len + framed_record(g_file + len, 0));
}

static void t_seq_gap_in_middle_is_corrupt(ctest_t *t) {
    dlog_t l;
    CHECK(t, log_with(&l, 4));
    CHECK_EQ_U64(t, read_into(g_file), record_at(4));
    CHECK_EQ_U64(t, framed_record(g_file + record_at(1), 9), DLOG_REC_BYTES);
    expect_corrupt_with_tail(t, record_at(4));
}

static void t_record_with_max_seq_is_corrupt(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK_EQ_I64(t, dlog_open(&l, g_fs, log_name(), UINT64_MAX - 1, g_io, sizeof g_io, NULL, NULL, &n, &torn),
                 DLOG_OK);
    size_t len = read_into(g_file);
    len += framed_record(g_file + len, UINT64_MAX - 1);
    CHECK(t, write_file(g_file, len));
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, dlog_next_seq(&l), UINT64_MAX);
    expect_corrupt_with_tail(t, len + framed_record(g_file + len, UINT64_MAX));
}

static void t_trailer_seq_low_mismatch_in_last_record_is_torn(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, log_with(&l, 3));
    size_t len = read_into(g_file);
    size_t at = record_at(2);
    put_le32(g_file + at + 100, 77);
    CHECK(t, write_file(g_file, len));
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_OK);
    expect_events(t, n, 2);
    CHECK_EQ_U64(t, torn, DLOG_REC_BYTES);
}

CTEST_SUITE("dlog_torn",
    {"every_cut_of_last_record_reopens_to_earlier_events", t_every_cut_of_last_record_reopens_to_earlier_events},
    {"append_after_recovery_continues_the_seq", t_append_after_recovery_continues_the_seq},
    {"flipped_bit_in_last_record_is_cut_as_torn", t_flipped_bit_in_last_record_is_cut_as_torn},
    {"flipped_bit_in_middle_record_is_corrupt_and_untouched", t_flipped_bit_in_middle_record_is_corrupt_and_untouched},
    {"bad_record_followed_by_partial_bytes_is_corrupt", t_bad_record_followed_by_partial_bytes_is_corrupt},
    {"valid_record_with_seq_gap_is_corrupt_even_last", t_valid_record_with_seq_gap_is_corrupt_even_last},
    {"seq_gap_in_middle_is_corrupt", t_seq_gap_in_middle_is_corrupt},
    {"record_with_max_seq_is_corrupt", t_record_with_max_seq_is_corrupt},
    {"trailer_seq_low_mismatch_in_last_record_is_torn", t_trailer_seq_low_mismatch_in_last_record_is_torn})

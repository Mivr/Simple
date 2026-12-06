#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/dlog/dlog.h"
#include "lib/sim/simfs/simfs.h"
#include "ctest/ctest.h"

enum { STORE_BYTES = 1 << 16, FILES = 4, DATA_CAP = 16384, MAX_EVENTS = 32, BEFORE = 3, BATCH = 4 };

typedef struct outcome_t {
    dlog_rc_t rc;
    uint64_t next_seq;
    uint64_t bytes;
    size_t file;
} outcome_t;

typedef dlog_rc_t (*write_fn)(dlog_t *l);

static _Alignas(16) unsigned char g_store[STORE_BYTES];
static simfs_t g_sim;
static ports_kfs_t g_fs;
static unsigned char g_io[DLOG_REC_BYTES * 3];
static unsigned char g_batch_io[DLOG_REC_BYTES * BATCH];
static ev_t g_sent[MAX_EVENTS];
static ev_t g_seen[MAX_EVENTS];
static uint64_t g_nseen;
static unsigned char g_file[DATA_CAP];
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
        b[i] = (unsigned char)(seq * 29u + i * 13u);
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

static size_t file_size(void) {
    size_t n = 0;
    ports_kfs_err_t e = g_fs.ops->read_all(g_fs.ctx, log_name(), g_file, sizeof g_file, &n);
    return e == PORTS_KFS_OK ? n : SIZE_MAX;
}

static bool arm(simfs_fault_kind_t kind, uint64_t arg) {
    simfs_fault_t f = {kind, arg};
    return simfs_fault(&g_sim, &f);
}

static size_t record_at(size_t i) {
    return DLOG_HDR_BYTES + i * DLOG_REC_BYTES;
}

static bool log_with(dlog_t *l, size_t count) {
    uint64_t n = 0, torn = 0;
    bool ok = rig() && reopen(l, &n, &torn) == DLOG_OK;
    for (size_t i = 0; i < MAX_EVENTS; i++) {
        g_sent[i] = make_event(1 + i);
    }
    for (size_t i = 0; ok && i < count; i++) {
        ok = dlog_append(l, &g_sent[i]) == DLOG_OK;
    }
    return ok;
}

static dlog_rc_t write_by_append(dlog_t *l) {
    return dlog_append(l, &g_sent[BEFORE]);
}

static dlog_rc_t write_by_batch(dlog_t *l) {
    return dlog_append_batch(l, &g_sent[BEFORE], BATCH, g_batch_io, sizeof g_batch_io);
}

static outcome_t write_under(write_fn write, const simfs_fault_t *faults, size_t nfaults, dlog_t *l) {
    outcome_t o = {.rc = DLOG_CORRUPT, .file = SIZE_MAX};
    bool ok = log_with(l, BEFORE);
    for (size_t i = 0; ok && i < nfaults; i++) {
        ok = simfs_fault(&g_sim, &faults[i]);
    }
    if (ok) {
        o.rc = write(l);
        ok = arm(SIMFS_FAULT_NONE, 0);
    }
    if (ok) {
        o = (outcome_t){o.rc, dlog_next_seq(l), dlog_bytes(l), file_size()};
    }
    return o;
}

static void expect_outcome(ctest_t *t, outcome_t got, outcome_t want) {
    CHECK_EQ_I64(t, got.rc, want.rc);
    CHECK_EQ_U64(t, got.next_seq, want.next_seq);
    CHECK_EQ_U64(t, got.bytes, want.bytes);
    CHECK_EQ_U64(t, got.file, want.file);
}

static void fails_like_append(ctest_t *t, const simfs_fault_t *faults, size_t nfaults, outcome_t want) {
    dlog_t l;
    expect_outcome(t, write_under(write_by_append, faults, nfaults, &l), want);
    expect_outcome(t, write_under(write_by_batch, faults, nfaults, &l), want);
}

static void undone_and_open(ctest_t *t, simfs_fault_kind_t kind, uint64_t arg) {
    simfs_fault_t f = {kind, arg};
    outcome_t open_as_before = {DLOG_IO, BEFORE + 1, record_at(BEFORE), record_at(BEFORE)};
    fails_like_append(t, &f, 1, open_as_before);
}

static void t_failed_batch_is_undone_and_log_stays_open_like_append(ctest_t *t) {
    undone_and_open(t, SIMFS_FAULT_FSYNC_IO, 1);
    undone_and_open(t, SIMFS_FAULT_NO_SPACE, record_at(BEFORE));
    undone_and_open(t, SIMFS_FAULT_CRASH, 1);
    undone_and_open(t, SIMFS_FAULT_CRASH, 2);
    undone_and_open(t, SIMFS_FAULT_TORN_APPEND, 0);
    undone_and_open(t, SIMFS_FAULT_TORN_APPEND, 70);
}

static void t_retry_after_undone_batch_writes_it_once(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    simfs_fault_t f = {SIMFS_FAULT_CRASH, 2};
    CHECK_EQ_I64(t, write_under(write_by_batch, &f, 1, &l).rc, DLOG_IO);
    CHECK_EQ_I64(t, write_by_batch(&l), DLOG_OK);
    CHECK_EQ_U64(t, dlog_next_seq(&l), BEFORE + BATCH + 1);
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, n, BEFORE + BATCH);
    CHECK_EQ_MEM(t, g_seen, g_nseen * sizeof(ev_t), g_sent, (BEFORE + BATCH) * sizeof(ev_t));
}

static void closed_after_failed_undo(ctest_t *t, simfs_fault_kind_t undo_kind, uint64_t undo_arg) {
    simfs_fault_t f[] = {{SIMFS_FAULT_TORN_APPEND, 50}, {undo_kind, undo_arg}};
    outcome_t closed = {DLOG_IO, 0, 0, record_at(BEFORE) + 50};
    fails_like_append(t, f, 2, closed);
}

static void t_failed_undo_of_batch_closes_the_log_like_append(ctest_t *t) {
    closed_after_failed_undo(t, SIMFS_FAULT_FSYNC_IO, 1);
    closed_after_failed_undo(t, SIMFS_FAULT_CRASH, 2);
}

static void tear_batch(ctest_t *t, dlog_t *l, size_t cut) {
    CHECK(t, log_with(l, BEFORE));
    CHECK(t, arm(SIMFS_FAULT_TORN_APPEND, cut));
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(t, write_by_batch(l), DLOG_IO);
    CHECK_EQ_U64(t, dlog_next_seq(l), 0);
    CHECK_EQ_I64(t, dlog_append_batch(l, &g_sent[BEFORE], 1, g_batch_io, sizeof g_batch_io), DLOG_ARG);
    CHECK_EQ_U64(t, file_size(), record_at(BEFORE) + cut);
}

static void expect_replayed(ctest_t *t, uint64_t n, size_t count) {
    CHECK_EQ_U64(t, n, count);
    CHECK_EQ_MEM(t, g_seen, g_nseen * sizeof(ev_t), g_sent, count * sizeof(ev_t));
}

static void reopen_after_cut(ctest_t *t, size_t cut) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    size_t whole = BEFORE + cut / DLOG_REC_BYTES;
    tear_batch(t, &l, cut);
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_OK);
    expect_replayed(t, n, whole);
    CHECK_EQ_U64(t, torn, cut % DLOG_REC_BYTES);
    CHECK_EQ_U64(t, dlog_next_seq(&l), whole + 1);
    CHECK_EQ_U64(t, dlog_bytes(&l), record_at(whole));
    CHECK_EQ_U64(t, file_size(), record_at(whole));
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_OK);
    expect_replayed(t, n, whole);
    CHECK_EQ_U64(t, torn, 0);
}

static void t_cut_at_a_record_boundary_keeps_the_whole_records(ctest_t *t) {
    for (size_t k = 0; k < BATCH; k++) {
        reopen_after_cut(t, k * DLOG_REC_BYTES);
    }
}

static void t_cut_inside_the_first_record_keeps_none_of_the_batch(ctest_t *t) {
    reopen_after_cut(t, 1);
    reopen_after_cut(t, 50);
    reopen_after_cut(t, DLOG_REC_BYTES - 1);
}

static void t_cut_inside_a_middle_record_keeps_the_records_before_it(ctest_t *t) {
    reopen_after_cut(t, DLOG_REC_BYTES + 37);
    reopen_after_cut(t, 2 * DLOG_REC_BYTES + 96);
    reopen_after_cut(t, 2 * DLOG_REC_BYTES + 100);
}

static void t_cut_inside_the_last_record_keeps_all_but_it(ctest_t *t) {
    reopen_after_cut(t, (BATCH - 1) * DLOG_REC_BYTES + 1);
    reopen_after_cut(t, (BATCH - 1) * DLOG_REC_BYTES + 61);
    reopen_after_cut(t, BATCH * DLOG_REC_BYTES - 1);
}

static void t_every_cut_of_a_batch_reopens_to_a_clean_prefix(ctest_t *t) {
    for (size_t cut = 0; cut < BATCH * DLOG_REC_BYTES; cut++) {
        reopen_after_cut(t, cut);
    }
}

static void t_torn_batch_of_one_reopens_like_a_torn_append(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, log_with(&l, BEFORE));
    CHECK(t, arm(SIMFS_FAULT_TORN_APPEND, 61));
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(t, dlog_append_batch(&l, &g_sent[BEFORE], 1, g_batch_io, DLOG_REC_BYTES), DLOG_IO);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 0);
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_OK);
    expect_replayed(t, n, BEFORE);
    CHECK_EQ_U64(t, torn, 61);
    CHECK_EQ_I64(t, write_by_batch(&l), DLOG_OK);
    CHECK_EQ_I64(t, reopen(&l, &n, &torn), DLOG_OK);
    expect_replayed(t, n, BEFORE + BATCH);
}

CTEST_SUITE("dlog_batch_fault",
    {"failed_batch_is_undone_and_log_stays_open_like_append", t_failed_batch_is_undone_and_log_stays_open_like_append},
    {"retry_after_undone_batch_writes_it_once", t_retry_after_undone_batch_writes_it_once},
    {"failed_undo_of_batch_closes_the_log_like_append", t_failed_undo_of_batch_closes_the_log_like_append},
    {"cut_at_a_record_boundary_keeps_the_whole_records", t_cut_at_a_record_boundary_keeps_the_whole_records},
    {"cut_inside_the_first_record_keeps_none_of_the_batch", t_cut_inside_the_first_record_keeps_none_of_the_batch},
    {"cut_inside_a_middle_record_keeps_the_records_before_it",
     t_cut_inside_a_middle_record_keeps_the_records_before_it},
    {"cut_inside_the_last_record_keeps_all_but_it", t_cut_inside_the_last_record_keeps_all_but_it},
    {"every_cut_of_a_batch_reopens_to_a_clean_prefix", t_every_cut_of_a_batch_reopens_to_a_clean_prefix},
    {"torn_batch_of_one_reopens_like_a_torn_append", t_torn_batch_of_one_reopens_like_a_torn_append})

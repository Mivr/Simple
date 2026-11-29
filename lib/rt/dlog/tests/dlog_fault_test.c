#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/dlog/dlog.h"
#include "lib/sim/simfs/simfs.h"
#include "ctest/ctest.h"

enum { STORE_BYTES = 1 << 16, FILES = 4, DATA_CAP = 16384, MAX_EVENTS = 16, BEFORE = 3, TAIL = 40 };

static _Alignas(16) unsigned char g_store[STORE_BYTES];
static simfs_t g_sim;
static ports_kfs_t g_fs;
static unsigned char g_io[DLOG_REC_BYTES * 2];
static ev_t g_sent[MAX_EVENTS];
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
    memset(&e, (int)(seq & 0x7Fu), sizeof e);
    e.h.seq = seq;
    return e;
}

static dlog_rc_t open_log(dlog_t *l, uint64_t first_seq, uint64_t *n, uint64_t *torn) {
    return dlog_open(l, g_fs, log_name(), first_seq, g_io, sizeof g_io, NULL, NULL, n, torn);
}

static bool arm(simfs_fault_kind_t kind, uint64_t arg) {
    simfs_fault_t f = {kind, arg};
    return simfs_fault(&g_sim, &f);
}

static size_t file_size(void) {
    size_t n = 0;
    ports_kfs_err_t e = g_fs.ops->read_all(g_fs.ctx, log_name(), g_file, sizeof g_file, &n);
    return e == PORTS_KFS_OK ? n : SIZE_MAX;
}

static bool log_with(dlog_t *l, size_t count) {
    uint64_t n = 0, torn = 0;
    bool ok = rig() && open_log(l, 1, &n, &torn) == DLOG_OK;
    for (size_t i = 0; ok && i < count; i++) {
        g_sent[i] = make_event(1 + i);
        ok = dlog_append(l, &g_sent[i]) == DLOG_OK;
    }
    return ok;
}

static size_t record_at(size_t i) {
    return DLOG_HDR_BYTES + i * DLOG_REC_BYTES;
}

static void create_fails_and_leaves_no_file(ctest_t *t, simfs_fault_kind_t kind, uint64_t arg) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK(t, arm(kind, arg));
    CHECK_EQ_I64(t, open_log(&l, 50, &n, &torn), DLOG_IO);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 0);
    CHECK_EQ_U64(t, file_size(), SIZE_MAX);
    CHECK(t, arm(SIMFS_FAULT_NONE, 0));
    CHECK_EQ_I64(t, open_log(&l, 50, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 50);
}

static void t_failed_create_leaves_no_file_and_reopen_creates(ctest_t *t) {
    create_fails_and_leaves_no_file(t, SIMFS_FAULT_FSYNC_IO, 1);
    create_fails_and_leaves_no_file(t, SIMFS_FAULT_FSYNC_IO, 2);
    create_fails_and_leaves_no_file(t, SIMFS_FAULT_RENAME_IO, 1);
    create_fails_and_leaves_no_file(t, SIMFS_FAULT_NO_SPACE, DLOG_HDR_BYTES - 1);
    for (uint64_t k = 1; k <= 3; k++) {
        create_fails_and_leaves_no_file(t, SIMFS_FAULT_CRASH, k);
    }
}

static void t_crash_after_create_is_durable_leaves_an_empty_log(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK(t, arm(SIMFS_FAULT_CRASH, 4));
    CHECK_EQ_I64(t, open_log(&l, 50, &n, &torn), DLOG_IO);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 0);
    CHECK_EQ_U64(t, file_size(), DLOG_HDR_BYTES);
    CHECK_EQ_I64(t, open_log(&l, 1, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 50);
    CHECK_EQ_U64(t, n, 0);
}

static void append_fails_and_log_stays_open(ctest_t *t, simfs_fault_kind_t kind, uint64_t arg) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, log_with(&l, BEFORE));
    g_sent[BEFORE] = make_event(BEFORE + 1);
    CHECK(t, arm(kind, arg));
    CHECK_EQ_I64(t, dlog_append(&l, &g_sent[BEFORE]), DLOG_IO);
    CHECK(t, arm(SIMFS_FAULT_NONE, 0));
    CHECK_EQ_U64(t, dlog_next_seq(&l), BEFORE + 1);
    CHECK_EQ_U64(t, dlog_bytes(&l), record_at(BEFORE));
    CHECK_EQ_U64(t, file_size(), record_at(BEFORE));
    CHECK_EQ_I64(t, dlog_append(&l, &g_sent[BEFORE]), DLOG_OK);
    CHECK_EQ_I64(t, open_log(&l, 1, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, n, BEFORE + 1);
    CHECK_EQ_U64(t, torn, 0);
}

static void t_failed_append_is_undone_and_log_stays_open(ctest_t *t) {
    append_fails_and_log_stays_open(t, SIMFS_FAULT_FSYNC_IO, 1);
    append_fails_and_log_stays_open(t, SIMFS_FAULT_NO_SPACE, record_at(BEFORE));
    append_fails_and_log_stays_open(t, SIMFS_FAULT_CRASH, 1);
    append_fails_and_log_stays_open(t, SIMFS_FAULT_TORN_APPEND, 0);
    append_fails_and_log_stays_open(t, SIMFS_FAULT_TORN_APPEND, 70);
}

static void t_append_reported_failed_after_durable_write_is_removed(ctest_t *t) {
    append_fails_and_log_stays_open(t, SIMFS_FAULT_CRASH, 2);
}

static void append_fails_and_log_closes(ctest_t *t, simfs_fault_kind_t undo_kind, uint64_t undo_arg) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, log_with(&l, BEFORE));
    g_sent[BEFORE] = make_event(BEFORE + 1);
    CHECK(t, arm(SIMFS_FAULT_TORN_APPEND, 50));
    CHECK(t, arm(undo_kind, undo_arg));
    CHECK_EQ_I64(t, dlog_append(&l, &g_sent[BEFORE]), DLOG_IO);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 0);
    CHECK_EQ_U64(t, dlog_bytes(&l), 0);
    CHECK_EQ_I64(t, dlog_append(&l, &g_sent[BEFORE]), DLOG_ARG);
    CHECK_EQ_U64(t, file_size(), record_at(BEFORE) + 50);
    CHECK_EQ_I64(t, open_log(&l, 1, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, n, BEFORE);
    CHECK_EQ_U64(t, torn, 50);
    CHECK_EQ_U64(t, dlog_next_seq(&l), BEFORE + 1);
}

static void t_failed_undo_of_append_closes_the_log(ctest_t *t) {
    append_fails_and_log_closes(t, SIMFS_FAULT_FSYNC_IO, 1);
    append_fails_and_log_closes(t, SIMFS_FAULT_CRASH, 2);
}

static bool torn_file(dlog_t *l) {
    bool ok = log_with(l, BEFORE) && file_size() == record_at(BEFORE);
    memset(g_file + record_at(BEFORE), 0x5A, TAIL);
    return ok && g_fs.ops->replace(g_fs.ctx, log_name(), g_file, record_at(BEFORE) + TAIL, 0600) == PORTS_KFS_OK;
}

static void cut_fails(ctest_t *t, simfs_fault_kind_t kind, uint64_t arg, size_t size_after) {
    dlog_t l;
    uint64_t n = 0, torn = 9;
    CHECK(t, torn_file(&l));
    CHECK(t, arm(kind, arg));
    CHECK_EQ_I64(t, open_log(&l, 1, &n, &torn), DLOG_IO);
    CHECK_EQ_U64(t, n, BEFORE);
    CHECK_EQ_U64(t, torn, 0);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 0);
    CHECK_EQ_U64(t, file_size(), size_after);
    CHECK_EQ_I64(t, open_log(&l, 1, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, n, BEFORE);
    CHECK_EQ_U64(t, torn, size_after - record_at(BEFORE));
    CHECK_EQ_U64(t, file_size(), record_at(BEFORE));
}

static void t_failed_cut_of_torn_tail_is_io_and_reopen_cuts(ctest_t *t) {
    cut_fails(t, SIMFS_FAULT_FSYNC_IO, 1, record_at(BEFORE) + TAIL);
    cut_fails(t, SIMFS_FAULT_CRASH, 1, record_at(BEFORE) + TAIL);
}

static void t_crash_after_durable_cut_reopens_clean(ctest_t *t) {
    cut_fails(t, SIMFS_FAULT_CRASH, 2, record_at(BEFORE));
}

static void t_open_without_torn_tail_runs_no_step(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, log_with(&l, BEFORE));
    CHECK(t, arm(SIMFS_FAULT_CRASH, 1));
    CHECK_EQ_I64(t, open_log(&l, 1, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, n, BEFORE);
}

CTEST_SUITE("dlog_fault",
    {"failed_create_leaves_no_file_and_reopen_creates", t_failed_create_leaves_no_file_and_reopen_creates},
    {"crash_after_create_is_durable_leaves_an_empty_log", t_crash_after_create_is_durable_leaves_an_empty_log},
    {"failed_append_is_undone_and_log_stays_open", t_failed_append_is_undone_and_log_stays_open},
    {"append_reported_failed_after_durable_write_is_removed", t_append_reported_failed_after_durable_write_is_removed},
    {"failed_undo_of_append_closes_the_log", t_failed_undo_of_append_closes_the_log},
    {"failed_cut_of_torn_tail_is_io_and_reopen_cuts", t_failed_cut_of_torn_tail_is_io_and_reopen_cuts},
    {"crash_after_durable_cut_reopens_clean", t_crash_after_durable_cut_reopens_clean},
    {"open_without_torn_tail_runs_no_step", t_open_without_torn_tail_runs_no_step})

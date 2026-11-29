#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/dlog/dlog.h"
#include "lib/sim/simfs/simfs.h"
#include "ctest/ctest.h"

enum { STORE_BYTES = 1 << 16, FILES = 4, DATA_CAP = 16384, MAX_EVENTS = 32, BATCH_MAX = 8, BEFORE = 3 };

static _Alignas(16) unsigned char g_store[STORE_BYTES];
static simfs_t g_sim;
static ports_kfs_t g_fs;
static unsigned char g_io[DLOG_REC_BYTES * 2];
static unsigned char g_batch_io[DLOG_REC_BYTES * BATCH_MAX];
static ev_t g_sent[MAX_EVENTS];
static ev_t g_seen[MAX_EVENTS];
static uint64_t g_nseen;
static unsigned char g_file[DATA_CAP];
static unsigned char g_other[DATA_CAP];
static const char LOG_NAME[] = "events.log";
static const char TWIN_NAME[] = "twin.log";

static bool rig(void) {
    size_t need = simfs_storage_bytes(FILES, DATA_CAP);
    bool ok = need != 0 && need <= sizeof g_store && simfs_init(&g_sim, g_store, need, FILES, DATA_CAP);
    g_fs = simfs_port(&g_sim);
    return ok;
}

static ev_t make_event(uint64_t seq) {
    ev_t e;
    unsigned char *b = (unsigned char *)&e;
    for (size_t i = 0; i < sizeof e; i++) {
        b[i] = (unsigned char)(seq * 53u + i * 7u);
    }
    e.h.seq = seq;
    return e;
}

static void make_events(uint64_t first_seq, size_t count) {
    for (size_t i = 0; i < count; i++) {
        g_sent[i] = make_event(first_seq + i);
    }
}

static bool collect(void *ctx, const ev_t *e) {
    (void)ctx;
    if (g_nseen >= MAX_EVENTS) {
        return false;
    }
    g_seen[g_nseen++] = *e;
    return true;
}

static dlog_rc_t open_named(dlog_t *l, const char *name, uint64_t first_seq, uint64_t *n) {
    uint64_t torn = 0;
    g_nseen = 0;
    return dlog_open(l, g_fs, core_str_from_cstr(name), first_seq, g_io, sizeof g_io, collect, NULL, n, &torn);
}

static size_t read_named(const char *name, unsigned char *buf) {
    size_t n = 0;
    ports_kfs_err_t e = g_fs.ops->read_all(g_fs.ctx, core_str_from_cstr(name), buf, DATA_CAP, &n);
    return e == PORTS_KFS_OK ? n : SIZE_MAX;
}

static size_t record_at(size_t i) {
    return DLOG_HDR_BYTES + i * DLOG_REC_BYTES;
}

static bool log_with(dlog_t *l, size_t count) {
    uint64_t n = 0;
    bool ok = rig() && open_named(l, LOG_NAME, 1, &n) == DLOG_OK;
    make_events(1, MAX_EVENTS);
    for (size_t i = 0; ok && i < count; i++) {
        ok = dlog_append(l, &g_sent[i]) == DLOG_OK;
    }
    return ok;
}

static dlog_rc_t batch(dlog_t *l, size_t first, size_t n) {
    return dlog_append_batch(l, &g_sent[first], n, g_batch_io, n * DLOG_REC_BYTES);
}

static void expect_replay(ctest_t *t, size_t count) {
    dlog_t l;
    uint64_t n = 0;
    CHECK_EQ_I64(t, open_named(&l, LOG_NAME, 1, &n), DLOG_OK);
    CHECK_EQ_U64(t, n, count);
    CHECK_EQ_MEM(t, g_seen, g_nseen * sizeof(ev_t), g_sent, count * sizeof(ev_t));
    CHECK_EQ_U64(t, dlog_next_seq(&l), count + 1);
}

static void t_batch_is_one_sync_and_advances_by_n(ctest_t *t) {
    dlog_t l;
    CHECK(t, log_with(&l, BEFORE));
    uint64_t steps = simfs_steps(&g_sim), fsyncs = simfs_fsyncs(&g_sim);
    CHECK_EQ_I64(t, batch(&l, BEFORE, 5), DLOG_OK);
    CHECK_EQ_U64(t, simfs_steps(&g_sim) - steps, 2);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_sim) - fsyncs, 1);
    CHECK_EQ_U64(t, dlog_next_seq(&l), BEFORE + 5 + 1);
    CHECK_EQ_U64(t, dlog_bytes(&l), record_at(BEFORE + 5));
    CHECK_EQ_U64(t, read_named(LOG_NAME, g_file), record_at(BEFORE + 5));
    expect_replay(t, BEFORE + 5);
}

static void t_batch_then_append_continues_the_seq(ctest_t *t) {
    dlog_t l;
    CHECK(t, log_with(&l, 0));
    CHECK_EQ_I64(t, batch(&l, 0, 4), DLOG_OK);
    CHECK_EQ_I64(t, dlog_append(&l, &g_sent[4]), DLOG_OK);
    CHECK_EQ_I64(t, batch(&l, 5, 1), DLOG_OK);
    CHECK_EQ_I64(t, batch(&l, 6, BATCH_MAX), DLOG_OK);
    expect_replay(t, 6 + BATCH_MAX);
}

static void t_batch_of_one_writes_the_bytes_of_append(ctest_t *t) {
    dlog_t a, b;
    uint64_t n = 0;
    CHECK(t, rig());
    make_events(7, MAX_EVENTS);
    CHECK_EQ_I64(t, open_named(&a, LOG_NAME, 7, &n), DLOG_OK);
    CHECK_EQ_I64(t, open_named(&b, TWIN_NAME, 7, &n), DLOG_OK);
    for (size_t i = 0; i < 6; i++) {
        CHECK_EQ_I64(t, dlog_append(&a, &g_sent[i]), DLOG_OK);
        CHECK_EQ_I64(t, dlog_append_batch(&b, &g_sent[i], 1, g_batch_io, sizeof g_batch_io), DLOG_OK);
    }
    CHECK_EQ_U64(t, dlog_bytes(&a), dlog_bytes(&b));
    CHECK_EQ_U64(t, dlog_next_seq(&a), dlog_next_seq(&b));
    size_t len = read_named(LOG_NAME, g_file);
    CHECK_EQ_U64(t, len, record_at(6));
    CHECK_EQ_MEM(t, g_other, read_named(TWIN_NAME, g_other), g_file, len);
}

static void t_batch_of_n_writes_the_bytes_of_n_appends(ctest_t *t) {
    dlog_t a, b;
    uint64_t n = 0;
    CHECK(t, rig());
    make_events(1, MAX_EVENTS);
    CHECK_EQ_I64(t, open_named(&a, LOG_NAME, 1, &n), DLOG_OK);
    CHECK_EQ_I64(t, open_named(&b, TWIN_NAME, 1, &n), DLOG_OK);
    for (size_t i = 0; i < BATCH_MAX; i++) {
        CHECK_EQ_I64(t, dlog_append(&a, &g_sent[i]), DLOG_OK);
    }
    CHECK_EQ_I64(t, batch(&b, 0, BATCH_MAX), DLOG_OK);
    size_t len = read_named(LOG_NAME, g_file);
    CHECK_EQ_U64(t, len, record_at(BATCH_MAX));
    CHECK_EQ_MEM(t, g_other, read_named(TWIN_NAME, g_other), g_file, len);
}

static void expect_untouched(ctest_t *t, const dlog_t *l, uint64_t steps, size_t count) {
    CHECK_EQ_U64(t, simfs_steps(&g_sim), steps);
    CHECK_EQ_U64(t, dlog_next_seq(l), count + 1);
    CHECK_EQ_U64(t, dlog_bytes(l), record_at(count));
    CHECK_EQ_U64(t, read_named(LOG_NAME, g_file), record_at(count));
}

static void t_empty_batch_is_ok_and_writes_nothing(ctest_t *t) {
    dlog_t l;
    CHECK(t, log_with(&l, BEFORE));
    uint64_t steps = simfs_steps(&g_sim);
    CHECK_EQ_I64(t, dlog_append_batch(&l, NULL, 0, NULL, 0), DLOG_OK);
    CHECK_EQ_I64(t, dlog_append_batch(&l, &g_sent[0], 0, g_batch_io, sizeof g_batch_io), DLOG_OK);
    expect_untouched(t, &l, steps, BEFORE);
}

static void t_bad_arguments_are_arg_and_write_nothing(ctest_t *t) {
    dlog_t l;
    CHECK(t, log_with(&l, BEFORE));
    uint64_t steps = simfs_steps(&g_sim);
    ev_t *e = &g_sent[BEFORE];
    CHECK_EQ_I64(t, dlog_append_batch(NULL, e, 1, g_batch_io, sizeof g_batch_io), DLOG_ARG);
    CHECK_EQ_I64(t, dlog_append_batch(&l, NULL, 1, g_batch_io, sizeof g_batch_io), DLOG_ARG);
    CHECK_EQ_I64(t, dlog_append_batch(&l, e, 1, NULL, sizeof g_batch_io), DLOG_ARG);
    CHECK_EQ_I64(t, dlog_append_batch(&l, e, 3, g_batch_io, 3 * DLOG_REC_BYTES - 1), DLOG_ARG);
    CHECK_EQ_I64(t, dlog_append_batch(&l, e, 1, g_batch_io, 0), DLOG_ARG);
    CHECK_EQ_I64(t, dlog_append_batch(&l, e, SIZE_MAX, g_batch_io, sizeof g_batch_io), DLOG_ARG);
    expect_untouched(t, &l, steps, BEFORE);
}

static void t_batch_on_closed_log_is_arg(ctest_t *t) {
    dlog_t l = {0};
    CHECK(t, rig());
    make_events(1, MAX_EVENTS);
    CHECK_EQ_I64(t, batch(&l, 0, 2), DLOG_ARG);
    CHECK_EQ_I64(t, dlog_append_batch(&l, NULL, 0, NULL, 0), DLOG_ARG);
    CHECK_EQ_I64(t, dlog_append_batch(NULL, NULL, 0, NULL, 0), DLOG_ARG);
    CHECK_EQ_U64(t, simfs_steps(&g_sim), 0);
    CHECK_EQ_U64(t, read_named(LOG_NAME, g_file), SIZE_MAX);
}

static void refused_as_seq(ctest_t *t, size_t victim, uint64_t seq) {
    dlog_t l;
    CHECK(t, log_with(&l, BEFORE));
    uint64_t steps = simfs_steps(&g_sim);
    g_sent[BEFORE + victim].h.seq = seq;
    CHECK_EQ_I64(t, batch(&l, BEFORE, 4), DLOG_SEQ);
    expect_untouched(t, &l, steps, BEFORE);
}

static void t_batch_with_a_seq_out_of_order_is_seq_and_writes_nothing(ctest_t *t) {
    refused_as_seq(t, 0, BEFORE);
    refused_as_seq(t, 0, BEFORE + 2);
    refused_as_seq(t, 1, BEFORE + 1);
    refused_as_seq(t, 1, BEFORE + 3);
    refused_as_seq(t, 2, BEFORE + 4);
    refused_as_seq(t, 3, BEFORE + 3);
    refused_as_seq(t, 3, BEFORE + 5);
    refused_as_seq(t, 3, 0);
}

static bool log_near_the_end(dlog_t *l) {
    uint64_t n = 0;
    bool ok = rig() && open_named(l, LOG_NAME, UINT64_MAX - 3, &n) == DLOG_OK;
    make_events(UINT64_MAX - 3, 4);
    return ok;
}

static void t_batch_past_the_last_storable_seq_is_refused_like_append(ctest_t *t) {
    dlog_t l;
    CHECK(t, log_near_the_end(&l));
    uint64_t steps = simfs_steps(&g_sim);
    CHECK_EQ_I64(t, batch(&l, 0, 4), DLOG_SEQ);
    CHECK_EQ_U64(t, simfs_steps(&g_sim), steps);
    CHECK_EQ_U64(t, dlog_next_seq(&l), UINT64_MAX - 3);
    CHECK_EQ_I64(t, batch(&l, 0, 3), DLOG_OK);
    CHECK_EQ_U64(t, dlog_next_seq(&l), UINT64_MAX);
    steps = simfs_steps(&g_sim);
    CHECK_EQ_I64(t, batch(&l, 3, 1), DLOG_SEQ);
    CHECK_EQ_I64(t, dlog_append(&l, &g_sent[3]), DLOG_SEQ);
    CHECK_EQ_U64(t, simfs_steps(&g_sim), steps);
    CHECK_EQ_U64(t, dlog_bytes(&l), record_at(3));
}

static void t_scratch_of_exactly_n_records_is_enough(ctest_t *t) {
    dlog_t l;
    CHECK(t, log_with(&l, 0));
    CHECK_EQ_I64(t, dlog_append_batch(&l, &g_sent[0], BATCH_MAX, g_batch_io, sizeof g_batch_io), DLOG_OK);
    CHECK_EQ_I64(t, dlog_append_batch(&l, &g_sent[BATCH_MAX], 1, g_batch_io, DLOG_REC_BYTES), DLOG_OK);
    expect_replay(t, BATCH_MAX + 1);
}

CTEST_SUITE("dlog_batch",
    {"batch_is_one_sync_and_advances_by_n", t_batch_is_one_sync_and_advances_by_n},
    {"batch_then_append_continues_the_seq", t_batch_then_append_continues_the_seq},
    {"batch_of_one_writes_the_bytes_of_append", t_batch_of_one_writes_the_bytes_of_append},
    {"batch_of_n_writes_the_bytes_of_n_appends", t_batch_of_n_writes_the_bytes_of_n_appends},
    {"empty_batch_is_ok_and_writes_nothing", t_empty_batch_is_ok_and_writes_nothing},
    {"bad_arguments_are_arg_and_write_nothing", t_bad_arguments_are_arg_and_write_nothing},
    {"batch_on_closed_log_is_arg", t_batch_on_closed_log_is_arg},
    {"batch_with_a_seq_out_of_order_is_seq_and_writes_nothing",
     t_batch_with_a_seq_out_of_order_is_seq_and_writes_nothing},
    {"batch_past_the_last_storable_seq_is_refused_like_append",
     t_batch_past_the_last_storable_seq_is_refused_like_append},
    {"scratch_of_exactly_n_records_is_enough", t_scratch_of_exactly_n_records_is_enough})

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/dlog/dlog.h"
#include "lib/sim/simfs/simfs.h"
#include "ctest/ctest.h"

enum { STORE_BYTES = 1 << 17, FILES = 4, DATA_CAP = 65536, MAX_EVENTS = 300, IO_RECORDS = 3 };

static _Alignas(16) unsigned char g_store[STORE_BYTES];
static simfs_t g_sim;
static ports_kfs_t g_fs;
static unsigned char g_io[DLOG_REC_BYTES * IO_RECORDS + 50];
static ev_t g_sent[MAX_EVENTS];
static ev_t g_seen[MAX_EVENTS];
static uint64_t g_nseen;
static uint64_t g_stop_after = UINT64_MAX;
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

static uint64_t mix(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

static ev_t make_event(uint64_t seq) {
    ev_t e;
    unsigned char *b = (unsigned char *)&e;
    for (size_t i = 0; i < sizeof e; i++) {
        b[i] = (unsigned char)mix(seq * 131u + i);
    }
    e.h.seq = seq;
    return e;
}

static bool collect(void *ctx, const ev_t *e) {
    (void)ctx;
    if (g_nseen >= MAX_EVENTS || g_nseen == g_stop_after) {
        return false;
    }
    g_seen[g_nseen++] = *e;
    return true;
}

static dlog_rc_t open_with(dlog_t *l, uint64_t first_seq, size_t io_cap, uint64_t *n, uint64_t *torn) {
    g_nseen = 0;
    return dlog_open(l, g_fs, log_name(), first_seq, g_io, io_cap, collect, NULL, n, torn);
}

static bool append_events(dlog_t *l, uint64_t first_seq, size_t count) {
    for (size_t i = 0; i < count; i++) {
        g_sent[i] = make_event(first_seq + i);
        if (dlog_append(l, &g_sent[i]) != DLOG_OK) {
            return false;
        }
    }
    return true;
}

static size_t read_file(void) {
    size_t n = 0;
    ports_kfs_err_t e = g_fs.ops->read_all(g_fs.ctx, log_name(), g_file, sizeof g_file, &n);
    return e == PORTS_KFS_OK ? n : SIZE_MAX;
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

static uint32_t le32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void round_trip(ctest_t *t, size_t count, size_t io_cap) {
    dlog_t l;
    uint64_t n = 99, torn = 99;
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_with(&l, 1, io_cap, &n, &torn), DLOG_OK);
    CHECK(t, append_events(&l, 1, count));
    CHECK_EQ_U64(t, dlog_bytes(&l), DLOG_HDR_BYTES + count * DLOG_REC_BYTES);
    CHECK_EQ_I64(t, open_with(&l, 1, io_cap, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, n, count);
    CHECK_EQ_U64(t, torn, 0);
    CHECK_EQ_U64(t, g_nseen, count);
    CHECK_EQ_MEM(t, g_seen, g_nseen * sizeof(ev_t), g_sent, count * sizeof(ev_t));
    CHECK_EQ_U64(t, dlog_next_seq(&l), 1 + count);
    CHECK_EQ_U64(t, dlog_bytes(&l), read_file());
}

static void t_round_trip_of_zero_events(ctest_t *t) {
    round_trip(t, 0, sizeof g_io);
}

static void t_round_trip_of_one_event(ctest_t *t) {
    round_trip(t, 1, sizeof g_io);
}

static void t_round_trip_of_a_full_first_chunk(ctest_t *t) {
    round_trip(t, IO_RECORDS, DLOG_REC_BYTES * IO_RECORDS);
}

static void t_round_trip_spanning_many_chunks(ctest_t *t) {
    round_trip(t, 250, sizeof g_io);
}

static void t_round_trip_with_one_record_of_io(ctest_t *t) {
    round_trip(t, 17, DLOG_REC_BYTES);
}

static void t_round_trip_with_chunk_boundary_at_end(ctest_t *t) {
    round_trip(t, IO_RECORDS * 5, DLOG_REC_BYTES * IO_RECORDS);
}

static void t_record_is_event_bytes_then_crc_then_seq_low(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    uint64_t first = 0x1234567890ull;
    CHECK_EQ_I64(t, open_with(&l, first, sizeof g_io, &n, &torn), DLOG_OK);
    CHECK(t, append_events(&l, first, 2));
    CHECK_EQ_U64(t, read_file(), DLOG_HDR_BYTES + 2 * DLOG_REC_BYTES);
    for (size_t i = 0; i < 2; i++) {
        const unsigned char *r = g_file + DLOG_HDR_BYTES + i * DLOG_REC_BYTES;
        CHECK_EQ_MEM(t, r, sizeof(ev_t), &g_sent[i], sizeof(ev_t));
        CHECK_EQ_U64(t, le32(r + 96), crc32c(r, 96));
        CHECK_EQ_U64(t, le32(r + 100), (uint32_t)(first + i));
    }
}

static void t_first_seq_other_than_one_round_trips(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_with(&l, 5000, sizeof g_io, &n, &torn), DLOG_OK);
    CHECK(t, append_events(&l, 5000, 9));
    CHECK_EQ_I64(t, open_with(&l, 1, sizeof g_io, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, n, 9);
    CHECK_EQ_MEM(t, g_seen, g_nseen * sizeof(ev_t), g_sent, 9 * sizeof(ev_t));
    CHECK_EQ_U64(t, dlog_next_seq(&l), 5009);
}

static void t_append_with_wrong_seq_is_seq_and_writes_nothing(ctest_t *t) {
    static const uint64_t wrong[] = {0, 1, 2, 4, UINT64_MAX};
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_with(&l, 1, sizeof g_io, &n, &torn), DLOG_OK);
    CHECK(t, append_events(&l, 1, 2));
    uint64_t steps = simfs_steps(&g_sim);
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        ev_t e = make_event(wrong[i]);
        CHECK_EQ_I64(t, dlog_append(&l, &e), DLOG_SEQ);
    }
    CHECK_EQ_U64(t, simfs_steps(&g_sim), steps);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 3);
    CHECK_EQ_U64(t, dlog_bytes(&l), read_file());
    ev_t ok = make_event(3);
    CHECK_EQ_I64(t, dlog_append(&l, &ok), DLOG_OK);
}

static void t_append_needs_an_open_log_and_an_event(ctest_t *t) {
    dlog_t l = {0};
    uint64_t n = 0, torn = 0;
    ev_t e = make_event(1);
    CHECK_EQ_I64(t, dlog_append(NULL, &e), DLOG_ARG);
    CHECK_EQ_I64(t, dlog_append(&l, &e), DLOG_ARG);
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_with(&l, 1, sizeof g_io, &n, &torn), DLOG_OK);
    CHECK_EQ_I64(t, dlog_append(&l, NULL), DLOG_ARG);
    CHECK_EQ_U64(t, simfs_steps(&g_sim), 4);
}

static void t_append_is_one_append_sync_of_one_record(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_with(&l, 1, sizeof g_io, &n, &torn), DLOG_OK);
    uint64_t steps = simfs_steps(&g_sim);
    uint64_t fsyncs = simfs_fsyncs(&g_sim);
    CHECK(t, append_events(&l, 1, 1));
    CHECK_EQ_U64(t, simfs_steps(&g_sim) - steps, 2);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_sim) - fsyncs, 1);
    CHECK_EQ_U64(t, read_file(), DLOG_HDR_BYTES + DLOG_REC_BYTES);
}

static void t_log_is_full_when_next_seq_reaches_max(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_with(&l, UINT64_MAX - 2, sizeof g_io, &n, &torn), DLOG_OK);
    CHECK(t, append_events(&l, UINT64_MAX - 2, 2));
    CHECK_EQ_U64(t, dlog_next_seq(&l), UINT64_MAX);
    ev_t e = make_event(UINT64_MAX);
    CHECK_EQ_I64(t, dlog_append(&l, &e), DLOG_SEQ);
    CHECK_EQ_I64(t, open_with(&l, 1, sizeof g_io, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, dlog_next_seq(&l), UINT64_MAX);
}

static void t_visitor_false_stops_replay_with_arg(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_with(&l, 1, sizeof g_io, &n, &torn), DLOG_OK);
    CHECK(t, append_events(&l, 1, 10));
    size_t len = read_file();
    g_stop_after = 4;
    CHECK_EQ_I64(t, open_with(&l, 1, sizeof g_io, &n, &torn), DLOG_ARG);
    g_stop_after = UINT64_MAX;
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_U64(t, g_nseen, 4);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 0);
    CHECK_EQ_U64(t, dlog_bytes(&l), 0);
    CHECK_EQ_I64(t, dlog_append(&l, &g_sent[0]), DLOG_ARG);
    CHECK_EQ_U64(t, read_file(), len);
    CHECK_EQ_I64(t, open_with(&l, 1, sizeof g_io, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, n, 10);
}

static void t_null_visitor_counts_without_calls(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_with(&l, 1, sizeof g_io, &n, &torn), DLOG_OK);
    CHECK(t, append_events(&l, 1, 6));
    g_nseen = 0;
    CHECK_EQ_I64(t, dlog_open(&l, g_fs, log_name(), 1, g_io, sizeof g_io, NULL, NULL, &n, &torn), DLOG_OK);
    CHECK_EQ_U64(t, n, 6);
    CHECK_EQ_U64(t, g_nseen, 0);
    CHECK_EQ_U64(t, dlog_next_seq(&l), 7);
}

static bool count_into_ctx(void *ctx, const ev_t *e) {
    uint64_t *seqs = ctx;
    seqs[0]++;
    seqs[1] = e->h.seq;
    return true;
}

static void t_visitor_gets_its_ctx(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0, seqs[2] = {0, 0};
    CHECK(t, rig());
    CHECK_EQ_I64(t, open_with(&l, 1, sizeof g_io, &n, &torn), DLOG_OK);
    CHECK(t, append_events(&l, 1, 3));
    CHECK_EQ_I64(t, dlog_open(&l, g_fs, log_name(), 1, g_io, sizeof g_io, count_into_ctx, seqs, &n, &torn),
                 DLOG_OK);
    CHECK_EQ_U64(t, seqs[0], 3);
    CHECK_EQ_U64(t, seqs[1], 3);
}

CTEST_SUITE("dlog_replay",
    {"round_trip_of_zero_events", t_round_trip_of_zero_events},
    {"round_trip_of_one_event", t_round_trip_of_one_event},
    {"round_trip_of_a_full_first_chunk", t_round_trip_of_a_full_first_chunk},
    {"round_trip_spanning_many_chunks", t_round_trip_spanning_many_chunks},
    {"round_trip_with_one_record_of_io", t_round_trip_with_one_record_of_io},
    {"round_trip_with_chunk_boundary_at_end", t_round_trip_with_chunk_boundary_at_end},
    {"record_is_event_bytes_then_crc_then_seq_low", t_record_is_event_bytes_then_crc_then_seq_low},
    {"first_seq_other_than_one_round_trips", t_first_seq_other_than_one_round_trips},
    {"append_with_wrong_seq_is_seq_and_writes_nothing", t_append_with_wrong_seq_is_seq_and_writes_nothing},
    {"append_needs_an_open_log_and_an_event", t_append_needs_an_open_log_and_an_event},
    {"append_is_one_append_sync_of_one_record", t_append_is_one_append_sync_of_one_record},
    {"log_is_full_when_next_seq_reaches_max", t_log_is_full_when_next_seq_reaches_max},
    {"visitor_false_stops_replay_with_arg", t_visitor_false_stops_replay_with_arg},
    {"null_visitor_counts_without_calls", t_null_visitor_counts_without_calls},
    {"visitor_gets_its_ctx", t_visitor_gets_its_ctx})

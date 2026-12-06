#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"
#include "lib/rt/rawfile/tests/rawfile_side.h"

enum {
    OLD_END = 64 + 2 * (FIXTURE_EVENT_BYTES + 40),
    TORN = FIXTURE_EVENT_BYTES + 20,
    SIDE_LIMIT = RAWFILE_CUT_LIMIT_GROUPS * (FIXTURE_GROUP_MAX + RAWFILE_CUT_HEAD_BYTES + RAWFILE_COMMIT_BYTES),
    BIG_CAP = 5 * 1024 * 1024,
    BIG_STORE = BIG_CAP + 65536,
    BIG_FILES = 4
};

typedef enum refuse_at { REFUSE_NONE = 0, REFUSE_PROBE, REFUSE_HEAD, REFUSE_BYTES } refuse_at;

typedef struct refusing {
    refuse_at where;
    ports_kfs_err_t err;
    uint32_t appends;
    ports_kfs_t inner;
} refusing;

static rawfile g_file;
static refusing g_refuse;
static _Alignas(8) unsigned char g_tail[256];
static _Alignas(16) unsigned char g_big_store[BIG_STORE];
static unsigned char g_zeros[SIDE_LIMIT];
static simfs_t g_big;

static core_str_t side_name(void) {
    return core_str_from_cstr("events.cut");
}

static bool is_side(core_str_t name) {
    return name.len == 10 && memcmp(name.ptr, "events.cut", 10) == 0;
}

static ports_kfs_err_t refuse_append(void *ctx, core_str_t name, const void *bytes, size_t count) {
    if (is_side(name)) g_refuse.appends++;
    if (is_side(name) && g_refuse.where == REFUSE_HEAD && g_refuse.appends == 1) return g_refuse.err;
    if (is_side(name) && g_refuse.where == REFUSE_BYTES && g_refuse.appends == 2) return g_refuse.err;
    return g_refuse.inner.ops->append_sync(ctx, name, bytes, count);
}

static ports_kfs_t refusing_port(refuse_at where, ports_kfs_err_t err) {
    static ports_kfs_ops_t ops;
    ports_kfs_t port;
    g_refuse.inner = fixture_port();
    ops = *g_refuse.inner.ops;
    ops.append_sync = refuse_append;
    g_refuse.where = where;
    g_refuse.err = err;
    g_refuse.appends = 0;
    port.ops = &ops;
    port.ctx = g_refuse.inner.ctx;
    return port;
}

static bool make_torn_file(void) {
    if (!fixture_start() || !fixture_make_file(&g_file, 2, 1)) return false;
    if (fixture_put_events(g_tail, sizeof g_tail, 3, 2) == 0) return false;
    return fixture_append_raw(g_tail, TORN) && side_snapshot(fixture_port(), fixture_name());
}

static bool unchanged_after(rawfile_rc result, const rawfile_guard *guard, const rawfile_opened *opened) {
    if (result != RAWFILE_UNSAVED || guard->poisoned || rawfile_is_open(&g_file)) return false;
    if (opened->saved || opened->torn_bytes != TORN || opened->end != OLD_END) return false;
    if (fixture_exists(core_str_from_cstr("events.poisoned")) || fixture_size() != OLD_END + TORN) return false;
    return side_keeps_every_byte(fixture_port(), fixture_name(), side_name());
}

static bool later_open_saves(void) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    if (fixture_fault(SIMFS_FAULT_NONE, 0) == false) return false;
    if (fixture_open(&g_file, &guard, NULL, &opened) != RAWFILE_OK || !opened.saved) return false;
    return fixture_size() == OLD_END && side_keeps_every_byte(fixture_port(), fixture_name(), side_name());
}

static bool fails_closed(ports_kfs_t files) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, NULL);
    args.files = files;
    if (!unchanged_after(rawfile_open(&g_file, &args, &opened), &guard, &opened)) return false;
    return later_open_saves();
}

static bool fault_fails_closed(simfs_fault_kind_t kind, uint64_t arg) {
    if (!make_torn_file()) return false;
    if (kind == SIMFS_FAULT_NO_SPACE) arg += OLD_END + TORN;
    return fixture_fault(kind, arg) && fails_closed(fixture_port());
}

static ports_kfs_t probe_refusing_port(ports_kfs_err_t err) {
    static tear_state tear;
    simfs_fault_t none = {SIMFS_FAULT_NONE, 0};
    ports_kfs_t port = tear_port(&tear, 0, none, none);
    tear.refused = side_name();
    tear.refusal = err;
    return port;
}

static bool port_fails_closed(refuse_at where, ports_kfs_err_t err) {
    if (!make_torn_file()) return false;
    return fails_closed(where == REFUSE_PROBE ? probe_refusing_port(err) : refusing_port(where, err));
}

static bool room_for_exactly_one_record_saves(void) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    if (!make_torn_file() || !fixture_fault(SIMFS_FAULT_NO_SPACE, OLD_END + TORN + SIDE_HEAD_BYTES + TORN)) return false;
    if (fixture_open(&g_file, &guard, NULL, &opened) != RAWFILE_OK || !opened.saved) return false;
    return fixture_size() == OLD_END && side_keeps_every_byte(fixture_port(), fixture_name(), side_name());
}

static void t_side_file_that_cannot_be_written_fails_closed(ctest_t *test) {
    static const ports_kfs_err_t errors[] = {PORTS_KFS_E_IO, PORTS_KFS_E_NO_SPACE, PORTS_KFS_E_NAME, PORTS_KFS_E_ARG};
    uint32_t closed = 0;
    for (uint32_t fsync = 1; fsync <= 3; fsync++) closed += fault_fails_closed(SIMFS_FAULT_FSYNC_IO, fsync);
    closed += fault_fails_closed(SIMFS_FAULT_NO_SPACE, 0);
    closed += fault_fails_closed(SIMFS_FAULT_NO_SPACE, SIDE_HEAD_BYTES - 1);
    closed += fault_fails_closed(SIMFS_FAULT_NO_SPACE, SIDE_HEAD_BYTES + TORN - 1);
    for (uint32_t index = 0; index < sizeof errors / sizeof errors[0]; index++) {
        closed += port_fails_closed(REFUSE_PROBE, errors[index]);
        closed += port_fails_closed(REFUSE_HEAD, errors[index]);
        closed += port_fails_closed(REFUSE_BYTES, errors[index]);
    }
    CHECK_EQ_U64(test, closed, 3 + 3 + 3 * 4);
    CHECK_EQ_U64(test, room_for_exactly_one_record_saves(), true);
}

static ports_kfs_t big_port(void) {
    return simfs_port(&g_big);
}

static rawfile_rc open_big(rawfile_opened *opened) {
    static rawfile_guard guard;
    rawfile_open_args args = fixture_args(&guard, NULL);
    guard.poisoned = false;
    args.files = big_port();
    return rawfile_open(&g_file, &args, opened);
}

static bool big_torn_file_with_side(uint64_t side_bytes) {
    ports_kfs_t port = big_port();
    rawfile_opened opened;
    if (!simfs_init(&g_big, g_big_store, sizeof g_big_store, BIG_FILES, BIG_CAP)) return false;
    if (open_big(&opened) != RAWFILE_OK || fixture_commit(&g_file, 1, 1) != RAWFILE_OK) return false;
    if (fixture_commit(&g_file, 2, 1) != RAWFILE_OK || fixture_put_events(g_tail, sizeof g_tail, 3, 2) == 0) return false;
    if (port.ops->append_sync(port.ctx, fixture_name(), g_tail, TORN) != PORTS_KFS_OK) return false;
    return port.ops->replace(port.ctx, side_name(), g_zeros, side_bytes, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

static uint64_t big_size(core_str_t name) {
    ports_kfs_t port = big_port();
    size_t size = 0;
    ports_kfs_err_t err = port.ops->read_all(port.ctx, name, NULL, 0, &size);
    return err == PORTS_KFS_OK || err == PORTS_KFS_E_TOO_BIG ? size : UINT64_MAX;
}

static void t_side_file_at_its_limit_fails_closed(ctest_t *test) {
    uint64_t room = SIDE_LIMIT - SIDE_HEAD_BYTES - TORN;
    rawfile_opened opened;
    CHECK_EQ_U64(test, SIDE_LIMIT, 4201984);
    CHECK(test, big_torn_file_with_side(room + 1));
    CHECK_EQ_U64(test, open_big(&opened), RAWFILE_UNSAVED);
    CHECK(test, !opened.saved && opened.torn_bytes == TORN);
    CHECK_EQ_U64(test, big_size(fixture_name()), OLD_END + TORN);
    CHECK_EQ_U64(test, big_size(side_name()), room + 1);
    CHECK(test, big_torn_file_with_side(room));
    CHECK_EQ_U64(test, open_big(&opened), RAWFILE_OK);
    CHECK(test, opened.saved);
    CHECK_EQ_U64(test, opened.saved_at, room);
    CHECK_EQ_U64(test, big_size(fixture_name()), OLD_END);
    CHECK_EQ_U64(test, big_size(side_name()), SIDE_LIMIT);
}

CTEST_SUITE("rawfile_cut_fail",
            {"side_file_that_cannot_be_written_fails_closed", t_side_file_that_cannot_be_written_fails_closed},
            {"side_file_at_its_limit_fails_closed", t_side_file_at_its_limit_fails_closed})

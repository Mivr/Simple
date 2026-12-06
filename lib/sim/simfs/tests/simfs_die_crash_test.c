#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/sim/simfs/simfs.h"

enum { STORE_BYTES = 65536, FILE_SLOTS = 8, DATA_CAP = 4096, SNAP_BYTES = 8192, SEED_STEPS = 8 };

typedef enum operation_t {
    OP_REPLACE_EXISTING,
    OP_REPLACE_NEW,
    OP_APPEND_EXISTING,
    OP_APPEND_CREATING,
    OP_TRUNCATE,
    OP_REMOVE
} operation_t;

typedef struct disk_t {
    _Alignas(16) unsigned char store[STORE_BYTES];
    simfs_t simfs;
    ports_kfs_t port;
} disk_t;

typedef struct snap_t {
    unsigned char bytes[SNAP_BYTES];
    size_t used;
    bool broken;
} snap_t;

static disk_t g_crashed;
static disk_t g_died;
static snap_t g_seed_snap;
static snap_t g_crashed_snap;
static snap_t g_died_snap;
static unsigned char g_content[DATA_CAP];
static ports_kfs_dirent_t g_entries[FILE_SLOTS];

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static ports_kfs_err_t put(disk_t *disk, const char *name, const char *text, uint16_t mode) {
    return disk->port.ops->replace(disk->port.ctx, text_of(name), text, strlen(text), mode);
}

static ports_kfs_err_t add(disk_t *disk, const char *name, const char *text) {
    return disk->port.ops->append_sync(disk->port.ctx, text_of(name), text, strlen(text));
}

static bool arm(disk_t *disk, simfs_fault_kind_t kind, uint64_t arg) {
    simfs_fault_t fault = {kind, arg};
    return simfs_fault(&disk->simfs, &fault);
}

static bool seed(disk_t *disk) {
    if (simfs_storage_bytes(FILE_SLOTS, DATA_CAP) > STORE_BYTES) {
        return false;
    }
    if (!simfs_init(&disk->simfs, disk->store, sizeof disk->store, FILE_SLOTS, DATA_CAP)) {
        return false;
    }
    disk->port = simfs_port(&disk->simfs);
    return put(disk, "keep", "steady-bytes", 0640) == PORTS_KFS_OK && put(disk, "data", "old-bytes", 0644) == PORTS_KFS_OK;
}

static ports_kfs_err_t act(disk_t *disk, operation_t operation) {
    switch (operation) {
    case OP_REPLACE_EXISTING:
        return put(disk, "data", "new-content", 0600);
    case OP_REPLACE_NEW:
        return put(disk, "fresh", "brand-new", 0604);
    case OP_APPEND_EXISTING:
        return add(disk, "data", "+tail");
    case OP_APPEND_CREATING:
        return add(disk, "journal", "first-line");
    case OP_TRUNCATE:
        return disk->port.ops->truncate(disk->port.ctx, text_of("data"), 3);
    default:
        return disk->port.ops->remove(disk->port.ctx, text_of("data"));
    }
}

static void snap_put(snap_t *snap, const void *bytes, size_t count) {
    if (snap->broken || count > SNAP_BYTES - snap->used) {
        snap->broken = true;
        return;
    }
    memcpy(snap->bytes + snap->used, bytes, count);
    snap->used += count;
}

static void snap_file(disk_t *disk, const ports_kfs_dirent_t *entry, snap_t *snap) {
    size_t size = 0;
    uint16_t mode = 0;
    core_str_t name = {entry->name, entry->name_len};
    if (disk->port.ops->read_all(disk->port.ctx, name, g_content, sizeof g_content, &size) != PORTS_KFS_OK ||
        !simfs_mode(&disk->simfs, name, &mode)) {
        snap->broken = true;
        return;
    }
    snap_put(snap, entry->name, (size_t)entry->name_len + 1u);
    snap_put(snap, &mode, sizeof mode);
    snap_put(snap, &size, sizeof size);
    snap_put(snap, g_content, size);
}

static void take_snap(disk_t *disk, snap_t *snap) {
    uint32_t count = 0;
    bool more = true;
    memset(snap, 0, sizeof *snap);
    if (disk->port.ops->list(disk->port.ctx, text_of(""), g_entries, FILE_SLOTS, &count, &more) != PORTS_KFS_OK ||
        more) {
        snap->broken = true;
        return;
    }
    for (uint32_t index = 0; index < count; index++) {
        snap_file(disk, &g_entries[index], snap);
    }
}

static bool same_snap(const snap_t *left, const snap_t *right) {
    return !left->broken && !right->broken && left->used == right->used &&
           memcmp(left->bytes, right->bytes, left->used) == 0;
}

static void check_one_step(ctest_t *test, operation_t operation, uint64_t step) {
    CHECK(test, seed(&g_crashed) && arm(&g_crashed, SIMFS_FAULT_CRASH, step));
    CHECK(test, seed(&g_died) && arm(&g_died, SIMFS_FAULT_DIE, step));
    take_snap(&g_died, &g_seed_snap);
    CHECK_EQ_I64(test, act(&g_crashed, operation), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, act(&g_died, operation), PORTS_KFS_E_IO);
    CHECK_EQ_U64(test, simfs_steps(&g_died.simfs), SEED_STEPS + step);
    CHECK_EQ_U64(test, simfs_steps(&g_died.simfs), simfs_steps(&g_crashed.simfs));
    CHECK_EQ_U64(test, simfs_fsyncs(&g_died.simfs), simfs_fsyncs(&g_crashed.simfs));
    CHECK(test, simfs_revive(&g_died.simfs));
    take_snap(&g_crashed, &g_crashed_snap);
    take_snap(&g_died, &g_died_snap);
    CHECK(test, same_snap(&g_died_snap, &g_crashed_snap));
}

static void check_every_step(ctest_t *test, operation_t operation, uint64_t steps) {
    for (uint64_t step = 1; step <= steps; step++) {
        check_one_step(test, operation, step);
        if (step == 1) {
            CHECK(test, same_snap(&g_died_snap, &g_seed_snap));
        }
    }
    CHECK(test, !same_snap(&g_died_snap, &g_seed_snap));
}

static void t_die_at_each_replace_step_of_existing_name_leaves_crash_state(ctest_t *test) {
    check_every_step(test, OP_REPLACE_EXISTING, 4);
}

static void t_die_at_each_replace_step_of_new_name_leaves_crash_state(ctest_t *test) {
    check_every_step(test, OP_REPLACE_NEW, 4);
}

static void t_die_at_each_append_step_of_existing_file_leaves_crash_state(ctest_t *test) {
    check_every_step(test, OP_APPEND_EXISTING, 2);
}

static void t_die_at_each_append_step_creating_file_leaves_crash_state(ctest_t *test) {
    check_every_step(test, OP_APPEND_CREATING, 3);
}

static void t_die_at_each_truncate_step_leaves_crash_state(ctest_t *test) {
    check_every_step(test, OP_TRUNCATE, 2);
}

static void t_die_at_each_remove_step_leaves_crash_state(ctest_t *test) {
    check_every_step(test, OP_REMOVE, 2);
}

static void t_die_at_last_step_keeps_the_new_content(ctest_t *test) {
    size_t size = 0;
    check_one_step(test, OP_REPLACE_EXISTING, 4);
    CHECK_EQ_I64(test, g_died.port.ops->read_all(g_died.port.ctx, text_of("data"), g_content, sizeof g_content, &size),
                 PORTS_KFS_OK);
    CHECK_EQ_MEM(test, g_content, size, "new-content", strlen("new-content"));
}

static void t_die_before_last_step_keeps_the_old_content(ctest_t *test) {
    size_t size = 0;
    check_one_step(test, OP_REPLACE_EXISTING, 3);
    CHECK_EQ_I64(test, g_died.port.ops->read_all(g_died.port.ctx, text_of("data"), g_content, sizeof g_content, &size),
                 PORTS_KFS_OK);
    CHECK_EQ_MEM(test, g_content, size, "old-bytes", strlen("old-bytes"));
}

CTEST_SUITE("simfs_die_crash",
            {"die_at_each_replace_step_of_existing_name_leaves_crash_state",
             t_die_at_each_replace_step_of_existing_name_leaves_crash_state},
            {"die_at_each_replace_step_of_new_name_leaves_crash_state",
             t_die_at_each_replace_step_of_new_name_leaves_crash_state},
            {"die_at_each_append_step_of_existing_file_leaves_crash_state",
             t_die_at_each_append_step_of_existing_file_leaves_crash_state},
            {"die_at_each_append_step_creating_file_leaves_crash_state",
             t_die_at_each_append_step_creating_file_leaves_crash_state},
            {"die_at_each_truncate_step_leaves_crash_state", t_die_at_each_truncate_step_leaves_crash_state},
            {"die_at_each_remove_step_leaves_crash_state", t_die_at_each_remove_step_leaves_crash_state},
            {"die_at_last_step_keeps_the_new_content", t_die_at_last_step_keeps_the_new_content},
            {"die_before_last_step_keeps_the_old_content", t_die_before_last_step_keeps_the_old_content})
